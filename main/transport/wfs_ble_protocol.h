#pragma once

#include <cstddef>
#include <cstdint>

namespace watch::transport {

constexpr char kWfsDeviceNamePrefix[] = "ESP32_Watch";
constexpr char kWfsServiceUuid[] = "f2c6b100-2f3a-4c1b-9d70-8e4a5c6b7100";
constexpr char kWfsControlRxUuid[] = "f2c6b101-2f3a-4c1b-9d70-8e4a5c6b7100";
constexpr char kWfsControlTxUuid[] = "f2c6b102-2f3a-4c1b-9d70-8e4a5c6b7100";
constexpr char kWfsDataRxUuid[] = "f2c6b103-2f3a-4c1b-9d70-8e4a5c6b7100";
constexpr char kWfsDataTxUuid[] = "f2c6b104-2f3a-4c1b-9d70-8e4a5c6b7100";
constexpr char kLegacyServiceUuid[] = "4fafc201-1fb5-459e-8fcc-c5c9c331914b";
constexpr char kLegacyCharacteristicUuid[] = "beb5483e-36e1-4688-b7f5-ea07361b26a8";

constexpr size_t kWfsFrameHeaderBytes = 16U;
constexpr size_t kWfsControlPayloadMaximum = 220U;
constexpr size_t kWfsDataPayloadMaximum = 224U;
constexpr size_t kWfsDataChunkHeaderBytes = 8U;
constexpr size_t kWfsPackageChunkMaximum = 216U;
constexpr size_t kWfsDataAckPayloadBytes = 14U;
// A 240-byte WFS data frame needs ATT_MTU >= frame bytes + 3-byte ATT header.
// The Web client currently uses a fixed 216-byte package chunk. Smaller MTUs
// must be rejected before BEGIN reserves staging storage.
constexpr uint16_t kWfsMinimumTransferAttMtu =
    static_cast<uint16_t>(kWfsFrameHeaderBytes + kWfsDataPayloadMaximum + 3U);
constexpr bool wfs_att_mtu_supports_transfer(uint16_t att_mtu) {
    return att_mtu >= kWfsMinimumTransferAttMtu;
}

enum class WfsMessageType : uint8_t {
    kHello = 0x01,
    kHelloAck = 0x02,
    kGetCapabilities = 0x03,
    kCapabilities = 0x04,
    kGetStatus = 0x05,
    kStatus = 0x06,
    kGetFaceStatus = 0x07,
    kFaceStatus = 0x08,
    kBegin = 0x20,
    kBeginAck = 0x21,
    kData = 0x22,
    kDataAck = 0x23,
    kVerify = 0x24,
    kVerifyAck = 0x25,
    kApply = 0x26,
    kApplyAck = 0x27,
    kAbort = 0x28,
    kError = 0x7F,
};

enum class WfsFrameError : uint8_t {
    kOk,
    kNullArgument,
    kFrameTooShort,
    kBadMagic,
    kUnsupportedVersion,
    kInvalidFlags,
    kInvalidReserved,
    kPayloadTooLarge,
    kLengthMismatch,
    kHeaderCrcMismatch,
    kOutputTooSmall,
};

struct WfsFrameView {
    uint8_t type = 0;
    uint16_t sequence = 0;
    uint32_t session_id = 0;
    const uint8_t* payload = nullptr;
    uint16_t payload_length = 0;
};

uint16_t wfs_crc16_ccitt(const uint8_t* bytes, size_t length);

WfsFrameError decode_wfs_frame(
    const uint8_t* bytes,
    size_t length,
    size_t payload_limit,
    WfsFrameView* output);

WfsFrameError encode_wfs_frame(
    uint8_t type,
    uint16_t sequence,
    uint32_t session_id,
    const uint8_t* payload,
    size_t payload_length,
    size_t payload_limit,
    uint8_t* output,
    size_t output_capacity,
    size_t* output_length);


enum class WfsRequestSequenceError : uint8_t {
    kOk,
    kDuplicateData,
    kNullArgument,
    kSessionMismatch,
    kUnexpectedSequence,
    kConflictingDuplicate,
};

// Validates the one shared client->device sequence used by control and data
// characteristics. Only an exact retransmission of the most recently accepted
// DATA frame may reuse its sequence number (the web client retries lost ACKs).
// The caller invokes begin() after accepting HELLO sequence 0.
class WfsRequestSequenceGuard {
public:
    WfsRequestSequenceGuard() = default;
    WfsRequestSequenceGuard(const WfsRequestSequenceGuard&) = delete;
    WfsRequestSequenceGuard& operator=(const WfsRequestSequenceGuard&) = delete;

    void begin(uint32_t session_id, uint16_t next_sequence = 1U);
    WfsRequestSequenceError accept(
        const WfsFrameView& frame,
        const uint8_t* encoded_frame,
        size_t encoded_length);
    void reset();

    bool is_active() const;
    uint32_t session_id() const;
    uint16_t next_sequence() const;

private:
    bool active_ = false;
    uint32_t session_id_ = 0U;
    uint16_t next_sequence_ = 0U;
    bool has_last_frame_ = false;
    uint16_t last_sequence_ = 0U;
    uint8_t last_type_ = 0U;
    size_t last_length_ = 0U;
    uint8_t last_frame_[kWfsFrameHeaderBytes + kWfsDataPayloadMaximum]{};
};

struct WfsDataChunkView {
    uint32_t transfer_id = 0;
    uint32_t chunk_index = 0;
    const uint8_t* bytes = nullptr;
    size_t length = 0;
};

enum class WfsDataChunkError : uint8_t {
    kOk,
    kNullArgument,
    kPayloadTooShort,
    kPayloadTooLarge,
};

WfsDataChunkError decode_wfs_data_chunk(
    const uint8_t* payload,
    size_t payload_length,
    WfsDataChunkView* output);

enum class WfsChunkAcceptError : uint8_t {
    kOk,
    kDuplicate,
    kNotReceiving,
    kWrongTransfer,
    kUnexpectedIndex,
    kChunkTooLarge,
    kPackageOverflow,
    kConflictingDuplicate,
    kWriteFailed,
};

using WfsChunkWriteCallback = bool (*)(
    uint64_t offset,
    const uint8_t* bytes,
    size_t length,
    void* context);

struct WfsDataAck {
    uint32_t transfer_id = 0;
    uint32_t chunk_index = 0;
    uint32_t received_bytes = 0;
    uint8_t status = 0;
};

bool encode_wfs_data_ack(
    const WfsDataAck& ack,
    uint8_t* output,
    size_t output_capacity);

// Single-outstanding-chunk receiver. It accepts only the next sequential
// chunk, caches the last accepted chunk for idempotent retransmission, and
// invokes the writer before advancing the cumulative byte count.
class WfsStopAndWaitReceiver {
public:
    WfsStopAndWaitReceiver() = default;
    WfsStopAndWaitReceiver(const WfsStopAndWaitReceiver&) = delete;
    WfsStopAndWaitReceiver& operator=(const WfsStopAndWaitReceiver&) = delete;

    bool begin(uint32_t transfer_id, uint32_t package_length,
               uint16_t negotiated_chunk_size);

    WfsChunkAcceptError accept(
        const WfsDataChunkView& chunk,
        WfsChunkWriteCallback write,
        void* context,
        uint32_t* cumulative_received_bytes);

    void reset();
    bool is_receiving() const;
    uint32_t transfer_id() const;
    uint32_t package_length() const;
    uint32_t received_bytes() const;
    uint32_t next_chunk_index() const;
    uint16_t chunk_size() const;

private:
    bool receiving_ = false;
    uint32_t transfer_id_ = 0;
    uint32_t package_length_ = 0;
    uint32_t received_bytes_ = 0;
    uint32_t next_chunk_index_ = 0;
    uint16_t chunk_size_ = 0;
    bool has_last_chunk_ = false;
    uint32_t last_chunk_index_ = 0;
    uint16_t last_chunk_length_ = 0;
    uint8_t last_chunk_bytes_[kWfsPackageChunkMaximum]{};
};

}  // namespace watch::transport
