#include "transport/wfs_ble_protocol.h"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {
using namespace watch::transport;

struct WriterState {
    std::array<uint8_t, 32> bytes{};
    size_t size = 0U;
    size_t calls = 0U;
    bool fail = false;
    uint64_t last_offset = 0U;
};

bool fake_write(uint64_t offset, const uint8_t* bytes, size_t length,
                void* context) {
    auto* state = static_cast<WriterState*>(context);
    if (state == nullptr || bytes == nullptr || state->fail ||
        offset != state->size || length > state->bytes.size() - state->size) {
        return false;
    }
    std::memcpy(state->bytes.data() + state->size, bytes, length);
    state->size += length;
    state->calls++;
    state->last_offset = offset;
    return true;
}

void test_att_mtu_transfer_requirement() {
    assert(!wfs_att_mtu_supports_transfer(23U));
    assert(!wfs_att_mtu_supports_transfer(242U));
    assert(wfs_att_mtu_supports_transfer(243U));
    assert(wfs_att_mtu_supports_transfer(244U));
    assert(wfs_att_mtu_supports_transfer(247U));
    assert(wfs_att_mtu_supports_transfer(517U));
    constexpr size_t kMaximumDataFrameBytes =
        kWfsFrameHeaderBytes + kWfsDataPayloadMaximum;
    assert(kMaximumDataFrameBytes == 240U);
    assert(243U - 3U >= kMaximumDataFrameBytes);
    assert(242U - 3U < kMaximumDataFrameBytes);
    assert(kMaximumDataFrameBytes ==
           kWfsFrameHeaderBytes + kWfsDataChunkHeaderBytes +
               kWfsPackageChunkMaximum);
}

void test_crc_and_frame_codec() {
    static constexpr uint8_t kCheck[] = {
        '1','2','3','4','5','6','7','8','9'
    };
    assert(wfs_crc16_ccitt(kCheck, sizeof(kCheck)) == 0x29B1U);

    const uint8_t payload[] = {0x10U, 0x20U, 0x30U, 0x40U};
    std::array<uint8_t, kWfsFrameHeaderBytes + sizeof(payload)> frame{};
    size_t frame_length = 0U;
    assert(encode_wfs_frame(
        static_cast<uint8_t>(WfsMessageType::kBegin), 0x1234U, 0x89ABCDEFU,
        payload, sizeof(payload), kWfsControlPayloadMaximum,
        frame.data(), frame.size(), &frame_length) == WfsFrameError::kOk);
    assert(frame_length == frame.size());

    WfsFrameView decoded{};
    assert(decode_wfs_frame(
        frame.data(), frame_length, kWfsControlPayloadMaximum, &decoded) ==
        WfsFrameError::kOk);
    assert(decoded.type == static_cast<uint8_t>(WfsMessageType::kBegin));
    assert(decoded.sequence == 0x1234U);
    assert(decoded.session_id == 0x89ABCDEFU);
    assert(decoded.payload_length == sizeof(payload));
    assert(std::memcmp(decoded.payload, payload, sizeof(payload)) == 0);

    auto malformed = frame;
    malformed[0] = 0U;
    assert(decode_wfs_frame(malformed.data(), malformed.size(), 220U, &decoded) ==
           WfsFrameError::kBadMagic);

    malformed = frame;
    malformed[2] = 2U;
    assert(decode_wfs_frame(malformed.data(), malformed.size(), 220U, &decoded) ==
           WfsFrameError::kUnsupportedVersion);

    malformed = frame;
    malformed[3] = 1U;
    assert(decode_wfs_frame(malformed.data(), malformed.size(), 220U, &decoded) ==
           WfsFrameError::kInvalidFlags);

    malformed = frame;
    malformed[5] = 1U;
    assert(decode_wfs_frame(malformed.data(), malformed.size(), 220U, &decoded) ==
           WfsFrameError::kInvalidReserved);

    malformed = frame;
    malformed[14] ^= 1U;
    assert(decode_wfs_frame(malformed.data(), malformed.size(), 220U, &decoded) ==
           WfsFrameError::kHeaderCrcMismatch);

    assert(decode_wfs_frame(frame.data(), frame.size() - 1U, 220U, &decoded) ==
           WfsFrameError::kLengthMismatch);
    assert(decode_wfs_frame(frame.data(), frame.size(), 2U, &decoded) ==
           WfsFrameError::kPayloadTooLarge);
}

void test_data_chunk_and_ack() {
    const uint8_t payload[] = {
        0x78U,0x56U,0x34U,0x12U, 0x02U,0x00U,0x00U,0x00U,
        0xAAU,0xBBU,0xCCU
    };
    WfsDataChunkView chunk{};
    assert(decode_wfs_data_chunk(payload, sizeof(payload), &chunk) ==
           WfsDataChunkError::kOk);
    assert(chunk.transfer_id == 0x12345678U);
    assert(chunk.chunk_index == 2U);
    assert(chunk.length == 3U);
    assert(chunk.bytes[0] == 0xAAU && chunk.bytes[2] == 0xCCU);

    assert(decode_wfs_data_chunk(payload, 8U, &chunk) ==
           WfsDataChunkError::kPayloadTooShort);

    WfsDataAck ack{};
    ack.transfer_id = 0x12345678U;
    ack.chunk_index = 2U;
    ack.received_bytes = 519U;
    ack.status = 0U;
    std::array<uint8_t, kWfsDataAckPayloadBytes> encoded{};
    assert(encode_wfs_data_ack(ack, encoded.data(), encoded.size()));
    assert(encoded[0] == 0x78U && encoded[3] == 0x12U);
    assert(encoded[4] == 2U && encoded[7] == 0U);
    assert(encoded[8] == 0x07U && encoded[9] == 0x02U);
    assert(encoded[12] == 0U && encoded[13] == 0U);
}

void test_stop_and_wait_receiver() {
    WfsStopAndWaitReceiver receiver;
    assert(receiver.begin(0xAABBCCDDU, 7U, 4U));
    assert(!receiver.begin(1U, 10U, 4U));

    WriterState writer{};
    const uint8_t first_bytes[] = {1U,2U,3U,4U};
    WfsDataChunkView first{0xAABBCCDDU, 0U, first_bytes, sizeof(first_bytes)};
    uint32_t received = 0U;
    assert(receiver.accept(first, fake_write, &writer, &received) ==
           WfsChunkAcceptError::kOk);
    assert(received == 4U && writer.calls == 1U && writer.last_offset == 0U);

    // Lost ACK retry: identical last chunk is acknowledged without a second write.
    assert(receiver.accept(first, fake_write, &writer, &received) ==
           WfsChunkAcceptError::kDuplicate);
    assert(received == 4U && writer.calls == 1U);

    const uint8_t changed_bytes[] = {1U,2U,3U,5U};
    WfsDataChunkView conflicting{
        0xAABBCCDDU, 0U, changed_bytes, sizeof(changed_bytes)};
    assert(receiver.accept(conflicting, fake_write, &writer, &received) ==
           WfsChunkAcceptError::kConflictingDuplicate);
    assert(writer.calls == 1U);

    WfsDataChunkView out_of_order{
        0xAABBCCDDU, 2U, first_bytes, sizeof(first_bytes)};
    assert(receiver.accept(out_of_order, fake_write, &writer, &received) ==
           WfsChunkAcceptError::kUnexpectedIndex);

    WfsDataChunkView wrong_transfer{
        0x01020304U, 1U, first_bytes, sizeof(first_bytes)};
    assert(receiver.accept(wrong_transfer, fake_write, &writer, &received) ==
           WfsChunkAcceptError::kWrongTransfer);

    const uint8_t last_bytes[] = {5U,6U,7U};
    WfsDataChunkView last{
        0xAABBCCDDU, 1U, last_bytes, sizeof(last_bytes)};
    assert(receiver.accept(last, fake_write, &writer, &received) ==
           WfsChunkAcceptError::kOk);
    assert(received == 7U && writer.calls == 2U);
    assert(writer.bytes[0] == 1U && writer.bytes[6] == 7U);

    receiver.reset();
    assert(!receiver.is_receiving());
    assert(receiver.received_bytes() == 0U);
}

void test_write_failure_and_package_bounds() {
    WfsStopAndWaitReceiver receiver;
    assert(receiver.begin(9U, 5U, 4U));
    WriterState writer{};
    writer.fail = true;
    const uint8_t first_bytes[] = {1U,2U,3U,4U};
    WfsDataChunkView first{9U, 0U, first_bytes, sizeof(first_bytes)};
    uint32_t received = 99U;
    assert(receiver.accept(first, fake_write, &writer, &received) ==
           WfsChunkAcceptError::kWriteFailed);
    assert(received == 0U && receiver.next_chunk_index() == 0U);

    writer.fail = false;
    assert(receiver.accept(first, fake_write, &writer, &received) ==
           WfsChunkAcceptError::kOk);
    assert(received == 4U);

    const uint8_t overflow_bytes[] = {5U,6U};
    WfsDataChunkView overflow{9U, 1U, overflow_bytes, sizeof(overflow_bytes)};
    assert(receiver.accept(overflow, fake_write, &writer, &received) ==
           WfsChunkAcceptError::kPackageOverflow);
    assert(received == 4U && writer.calls == 1U);
}


void test_shared_request_sequence_guard() {
    WfsRequestSequenceGuard guard;
    guard.begin(0x11223344U, 1U);
    assert(guard.is_active());
    assert(guard.session_id() == 0x11223344U);
    assert(guard.next_sequence() == 1U);

    const uint8_t control_frame[] = {
        0x57U,0x46U,1U,0U,0x03U,0U,1U,0U,
        0x44U,0x33U,0x22U,0x11U,0U,0U,0U,0U
    };
    WfsFrameView control{};
    control.type = static_cast<uint8_t>(WfsMessageType::kGetCapabilities);
    control.sequence = 1U;
    control.session_id = 0x11223344U;
    assert(guard.accept(control, control_frame, sizeof(control_frame)) ==
           WfsRequestSequenceError::kOk);
    assert(guard.next_sequence() == 2U);

    const uint8_t data_frame[] = {
        0x57U,0x46U,1U,0U,0x22U,0U,2U,0U,
        0x44U,0x33U,0x22U,0x11U,9U,0U,0U,0U,
        1U,2U,3U,4U,5U,6U,7U,8U,0xAAU
    };
    WfsFrameView data{};
    data.type = static_cast<uint8_t>(WfsMessageType::kData);
    data.sequence = 2U;
    data.session_id = 0x11223344U;
    data.payload_length = 9U;
    assert(guard.accept(data, data_frame, sizeof(data_frame)) ==
           WfsRequestSequenceError::kOk);
    assert(guard.next_sequence() == 3U);

    // The web client retries the exact same encoded DATA frame after a lost ACK.
    assert(guard.accept(data, data_frame, sizeof(data_frame)) ==
           WfsRequestSequenceError::kDuplicateData);

    std::array<uint8_t, sizeof(data_frame)> conflicting{};
    std::memcpy(conflicting.data(), data_frame, sizeof(data_frame));
    conflicting[24] ^= 0x01U;
    assert(guard.accept(data, conflicting.data(), conflicting.size()) ==
           WfsRequestSequenceError::kConflictingDuplicate);

    // A control request cannot replay a sequence even if its bytes are identical.
    control.sequence = 2U;
    assert(guard.accept(control, control_frame, sizeof(control_frame)) ==
           WfsRequestSequenceError::kConflictingDuplicate);

    data.sequence = 3U;
    data.session_id = 0x55667788U;
    assert(guard.accept(data, data_frame, sizeof(data_frame)) ==
           WfsRequestSequenceError::kSessionMismatch);

    data.session_id = 0x11223344U;
    data.sequence = 4U;
    assert(guard.accept(data, data_frame, sizeof(data_frame)) ==
           WfsRequestSequenceError::kUnexpectedSequence);

    // Sequence arithmetic wraps naturally at uint16_t.
    guard.begin(7U, 0xFFFFU);
    WfsFrameView wrap{};
    wrap.type = static_cast<uint8_t>(WfsMessageType::kGetStatus);
    wrap.sequence = 0xFFFFU;
    wrap.session_id = 7U;
    const uint8_t wrap_frame[kWfsFrameHeaderBytes] = {
        0x57U,0x46U,1U,0U,0x05U,0U,0xFFU,0xFFU,
        7U,0U,0U,0U,0U,0U,0U,0U
    };
    assert(guard.accept(wrap, wrap_frame, sizeof(wrap_frame)) ==
           WfsRequestSequenceError::kOk);
    assert(guard.next_sequence() == 0U);
    guard.reset();
    assert(!guard.is_active());
}

}  // namespace

int main() {
    test_att_mtu_transfer_requirement();
    test_crc_and_frame_codec();
    test_shared_request_sequence_guard();
    test_data_chunk_and_ack();
    test_stop_and_wait_receiver();
    test_write_failure_and_package_bounds();
    std::puts("wfs_ble_protocol_test: PASS");
    return 0;
}
