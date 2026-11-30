#include "wfs_ble_protocol.h"

#include <cstring>

namespace watch::transport {
namespace {

uint16_t read_u16_le(const uint8_t* bytes) {
    return static_cast<uint16_t>(bytes[0]) |
        static_cast<uint16_t>(static_cast<uint16_t>(bytes[1]) << 8U);
}

uint32_t read_u32_le(const uint8_t* bytes) {
    return static_cast<uint32_t>(bytes[0]) |
        (static_cast<uint32_t>(bytes[1]) << 8U) |
        (static_cast<uint32_t>(bytes[2]) << 16U) |
        (static_cast<uint32_t>(bytes[3]) << 24U);
}

void write_u16_le(uint8_t* bytes, uint16_t value) {
    bytes[0] = static_cast<uint8_t>(value);
    bytes[1] = static_cast<uint8_t>(value >> 8U);
}

void write_u32_le(uint8_t* bytes, uint32_t value) {
    bytes[0] = static_cast<uint8_t>(value);
    bytes[1] = static_cast<uint8_t>(value >> 8U);
    bytes[2] = static_cast<uint8_t>(value >> 16U);
    bytes[3] = static_cast<uint8_t>(value >> 24U);
}

}  // namespace

uint16_t wfs_crc16_ccitt(const uint8_t* bytes, size_t length) {
    if (bytes == nullptr && length != 0U) return 0U;
    uint16_t crc = 0xFFFFU;
    for (size_t i = 0U; i < length; ++i) {
        crc ^= static_cast<uint16_t>(bytes[i]) << 8U;
        for (uint8_t bit = 0U; bit < 8U; ++bit) {
            crc = (crc & 0x8000U) != 0U
                ? static_cast<uint16_t>((crc << 1U) ^ 0x1021U)
                : static_cast<uint16_t>(crc << 1U);
        }
    }
    return crc;
}

WfsFrameError decode_wfs_frame(
    const uint8_t* bytes,
    size_t length,
    size_t payload_limit,
    WfsFrameView* output) {
    if (output == nullptr) return WfsFrameError::kNullArgument;
    *output = {};
    if (bytes == nullptr) return WfsFrameError::kNullArgument;
    if (length < kWfsFrameHeaderBytes) return WfsFrameError::kFrameTooShort;
    if (bytes[0] != 0x57U || bytes[1] != 0x46U) {
        return WfsFrameError::kBadMagic;
    }
    if (bytes[2] != 1U) return WfsFrameError::kUnsupportedVersion;
    if (bytes[3] != 0U) return WfsFrameError::kInvalidFlags;
    if (bytes[5] != 0U) return WfsFrameError::kInvalidReserved;

    const uint16_t payload_length = read_u16_le(bytes + 12U);
    if (payload_length > payload_limit) return WfsFrameError::kPayloadTooLarge;
    if (length != kWfsFrameHeaderBytes + payload_length) {
        return WfsFrameError::kLengthMismatch;
    }
    if (read_u16_le(bytes + 14U) != wfs_crc16_ccitt(bytes, 14U)) {
        return WfsFrameError::kHeaderCrcMismatch;
    }

    output->type = bytes[4];
    output->sequence = read_u16_le(bytes + 6U);
    output->session_id = read_u32_le(bytes + 8U);
    output->payload = bytes + kWfsFrameHeaderBytes;
    output->payload_length = payload_length;
    return WfsFrameError::kOk;
}

WfsFrameError encode_wfs_frame(
    uint8_t type,
    uint16_t sequence,
    uint32_t session_id,
    const uint8_t* payload,
    size_t payload_length,
    size_t payload_limit,
    uint8_t* output,
    size_t output_capacity,
    size_t* output_length) {
    if (output_length == nullptr) return WfsFrameError::kNullArgument;
    *output_length = 0U;
    if (output == nullptr || (payload == nullptr && payload_length != 0U)) {
        return WfsFrameError::kNullArgument;
    }
    if (payload_length > payload_limit ||
        payload_length > static_cast<size_t>(UINT16_MAX)) {
        return WfsFrameError::kPayloadTooLarge;
    }
    const size_t required = kWfsFrameHeaderBytes + payload_length;
    if (output_capacity < required) return WfsFrameError::kOutputTooSmall;

    output[0] = 0x57U;
    output[1] = 0x46U;
    output[2] = 1U;
    output[3] = 0U;
    output[4] = type;
    output[5] = 0U;
    write_u16_le(output + 6U, sequence);
    write_u32_le(output + 8U, session_id);
    write_u16_le(output + 12U, static_cast<uint16_t>(payload_length));
    write_u16_le(output + 14U, wfs_crc16_ccitt(output, 14U));
    if (payload_length != 0U) {
        std::memcpy(output + kWfsFrameHeaderBytes, payload, payload_length);
    }
    *output_length = required;
    return WfsFrameError::kOk;
}


void WfsRequestSequenceGuard::begin(uint32_t session_id, uint16_t next_sequence) {
    reset();
    if (session_id == 0U) return;
    active_ = true;
    session_id_ = session_id;
    next_sequence_ = next_sequence;
}

WfsRequestSequenceError WfsRequestSequenceGuard::accept(
    const WfsFrameView& frame,
    const uint8_t* encoded_frame,
    size_t encoded_length) {
    if (!active_ || encoded_frame == nullptr) {
        return WfsRequestSequenceError::kNullArgument;
    }
    if (frame.session_id != session_id_) {
        return WfsRequestSequenceError::kSessionMismatch;
    }
    if (encoded_length < kWfsFrameHeaderBytes ||
        encoded_length > sizeof(last_frame_)) {
        return WfsRequestSequenceError::kNullArgument;
    }

    if (has_last_frame_ && frame.sequence == last_sequence_) {
        if (frame.type == static_cast<uint8_t>(WfsMessageType::kData) &&
            last_type_ == static_cast<uint8_t>(WfsMessageType::kData) &&
            encoded_length == last_length_ &&
            std::memcmp(encoded_frame, last_frame_, encoded_length) == 0) {
            return WfsRequestSequenceError::kDuplicateData;
        }
        return WfsRequestSequenceError::kConflictingDuplicate;
    }
    if (frame.sequence != next_sequence_) {
        return WfsRequestSequenceError::kUnexpectedSequence;
    }

    std::memcpy(last_frame_, encoded_frame, encoded_length);
    last_length_ = encoded_length;
    last_sequence_ = frame.sequence;
    last_type_ = frame.type;
    has_last_frame_ = true;
    next_sequence_ = static_cast<uint16_t>(next_sequence_ + 1U);
    return WfsRequestSequenceError::kOk;
}

void WfsRequestSequenceGuard::reset() {
    active_ = false;
    session_id_ = 0U;
    next_sequence_ = 0U;
    has_last_frame_ = false;
    last_sequence_ = 0U;
    last_type_ = 0U;
    last_length_ = 0U;
}

bool WfsRequestSequenceGuard::is_active() const { return active_; }
uint32_t WfsRequestSequenceGuard::session_id() const { return session_id_; }
uint16_t WfsRequestSequenceGuard::next_sequence() const { return next_sequence_; }

WfsDataChunkError decode_wfs_data_chunk(
    const uint8_t* payload,
    size_t payload_length,
    WfsDataChunkView* output) {
    if (output == nullptr) return WfsDataChunkError::kNullArgument;
    *output = {};
    if (payload == nullptr) return WfsDataChunkError::kNullArgument;
    if (payload_length <= kWfsDataChunkHeaderBytes) {
        return WfsDataChunkError::kPayloadTooShort;
    }
    if (payload_length > kWfsDataPayloadMaximum) {
        return WfsDataChunkError::kPayloadTooLarge;
    }
    output->transfer_id = read_u32_le(payload);
    output->chunk_index = read_u32_le(payload + 4U);
    output->bytes = payload + kWfsDataChunkHeaderBytes;
    output->length = payload_length - kWfsDataChunkHeaderBytes;
    if (output->length > kWfsPackageChunkMaximum) {
        *output = {};
        return WfsDataChunkError::kPayloadTooLarge;
    }
    return WfsDataChunkError::kOk;
}

bool encode_wfs_data_ack(
    const WfsDataAck& ack,
    uint8_t* output,
    size_t output_capacity) {
    if (output == nullptr || output_capacity < kWfsDataAckPayloadBytes) {
        return false;
    }
    write_u32_le(output, ack.transfer_id);
    write_u32_le(output + 4U, ack.chunk_index);
    write_u32_le(output + 8U, ack.received_bytes);
    output[12] = ack.status;
    output[13] = 0U;
    return true;
}

bool WfsStopAndWaitReceiver::begin(
    uint32_t transfer_id,
    uint32_t package_length,
    uint16_t negotiated_chunk_size) {
    if (receiving_ || package_length == 0U ||
        negotiated_chunk_size == 0U ||
        negotiated_chunk_size > kWfsPackageChunkMaximum) {
        return false;
    }
    reset();
    receiving_ = true;
    transfer_id_ = transfer_id;
    package_length_ = package_length;
    chunk_size_ = negotiated_chunk_size;
    return true;
}

WfsChunkAcceptError WfsStopAndWaitReceiver::accept(
    const WfsDataChunkView& chunk,
    WfsChunkWriteCallback write,
    void* context,
    uint32_t* cumulative_received_bytes) {
    if (cumulative_received_bytes != nullptr) {
        *cumulative_received_bytes = received_bytes_;
    }
    if (!receiving_) return WfsChunkAcceptError::kNotReceiving;
    if (chunk.transfer_id != transfer_id_) return WfsChunkAcceptError::kWrongTransfer;
    if (chunk.bytes == nullptr || chunk.length == 0U || write == nullptr) {
        return WfsChunkAcceptError::kWriteFailed;
    }
    if (chunk.length > chunk_size_ ||
        chunk.length > kWfsPackageChunkMaximum) {
        return WfsChunkAcceptError::kChunkTooLarge;
    }

    if (has_last_chunk_ && chunk.chunk_index == last_chunk_index_) {
        if (chunk.length != last_chunk_length_ ||
            std::memcmp(chunk.bytes, last_chunk_bytes_, chunk.length) != 0) {
            return WfsChunkAcceptError::kConflictingDuplicate;
        }
        if (cumulative_received_bytes != nullptr) {
            *cumulative_received_bytes = received_bytes_;
        }
        return WfsChunkAcceptError::kDuplicate;
    }
    if (chunk.chunk_index != next_chunk_index_) {
        return WfsChunkAcceptError::kUnexpectedIndex;
    }
    if (received_bytes_ > package_length_ ||
        chunk.length > static_cast<size_t>(package_length_ - received_bytes_)) {
        return WfsChunkAcceptError::kPackageOverflow;
    }
    if (!write(received_bytes_, chunk.bytes, chunk.length, context)) {
        return WfsChunkAcceptError::kWriteFailed;
    }

    std::memcpy(last_chunk_bytes_, chunk.bytes, chunk.length);
    last_chunk_length_ = static_cast<uint16_t>(chunk.length);
    last_chunk_index_ = chunk.chunk_index;
    has_last_chunk_ = true;
    received_bytes_ += static_cast<uint32_t>(chunk.length);
    ++next_chunk_index_;
    if (cumulative_received_bytes != nullptr) {
        *cumulative_received_bytes = received_bytes_;
    }
    return WfsChunkAcceptError::kOk;
}

void WfsStopAndWaitReceiver::reset() {
    receiving_ = false;
    transfer_id_ = 0U;
    package_length_ = 0U;
    received_bytes_ = 0U;
    next_chunk_index_ = 0U;
    chunk_size_ = 0U;
    has_last_chunk_ = false;
    last_chunk_index_ = 0U;
    last_chunk_length_ = 0U;
}

bool WfsStopAndWaitReceiver::is_receiving() const { return receiving_; }
uint32_t WfsStopAndWaitReceiver::transfer_id() const { return transfer_id_; }
uint32_t WfsStopAndWaitReceiver::package_length() const { return package_length_; }
uint32_t WfsStopAndWaitReceiver::received_bytes() const { return received_bytes_; }
uint32_t WfsStopAndWaitReceiver::next_chunk_index() const { return next_chunk_index_; }
uint16_t WfsStopAndWaitReceiver::chunk_size() const { return chunk_size_; }

}  // namespace watch::transport
