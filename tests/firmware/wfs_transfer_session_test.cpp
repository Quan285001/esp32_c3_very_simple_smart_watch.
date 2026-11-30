#include "transport/wfs_transfer_session.h"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace {
using namespace watch::transport;

class FakeStorage final : public WfsTransferStoragePort {
public:
    WfsTransferStorageResult begin(const WfsTransferBeginRequest& request) override {
        begins++;
        written = 0U;
        expected_length = request.package_length;
        return fail_begin ? WfsTransferStorageResult::kFailure :
            WfsTransferStorageResult::kOk;
    }
    WfsTransferStorageResult write_chunk(
        uint64_t offset, const uint8_t* bytes, size_t length) override {
        writes++;
        if (fail_write || bytes == nullptr || offset != written ||
            length > data.size() - written) return WfsTransferStorageResult::kFailure;
        std::memcpy(data.data() + written, bytes, length);
        written += length;
        return WfsTransferStorageResult::kOk;
    }
    WfsTransferStorageResult verify(
        const char* design_id, size_t design_id_length,
        const uint8_t digest[kWfsTransferDigestBytes]) override {
        verifies++;
        if (fail_verify || design_id == nullptr || design_id_length == 0U ||
            digest == nullptr || written != expected_length) {
            return WfsTransferStorageResult::kFailure;
        }
        verified_design_id.assign(design_id, design_id_length);
        return WfsTransferStorageResult::kOk;
    }
    WfsTransferStorageResult apply() override {
        applies++;
        return fail_apply ? WfsTransferStorageResult::kFailure :
            WfsTransferStorageResult::kOk;
    }
    void abort() override { aborts++; }

    std::array<uint8_t, 64> data{};
    size_t written = 0U;
    size_t expected_length = 0U;
    size_t begins = 0U;
    size_t writes = 0U;
    size_t verifies = 0U;
    size_t applies = 0U;
    size_t aborts = 0U;
    bool fail_begin = false;
    bool fail_write = false;
    bool fail_verify = false;
    bool fail_apply = false;
    std::string verified_design_id;
};

WfsTransferBeginRequest make_request() {
    static constexpr char kDesignId[] = "test-face-01";
    WfsTransferBeginRequest request{};
    request.transfer_id = 0xAABBCCDDU;
    request.package_length = 7U;
    request.chunk_size = 4U;
    request.design_id = kDesignId;
    request.design_id_length = sizeof(kDesignId) - 1U;
    for (size_t i = 0; i < sizeof(request.payload_sha256); ++i) {
        request.payload_sha256[i] = static_cast<uint8_t>(i);
    }
    return request;
}

void make_data_payload(uint32_t transfer_id, uint32_t index,
                       const uint8_t* bytes, size_t length,
                       std::array<uint8_t, 224>& payload, size_t* output_length) {
    payload[0] = static_cast<uint8_t>(transfer_id);
    payload[1] = static_cast<uint8_t>(transfer_id >> 8U);
    payload[2] = static_cast<uint8_t>(transfer_id >> 16U);
    payload[3] = static_cast<uint8_t>(transfer_id >> 24U);
    payload[4] = static_cast<uint8_t>(index);
    payload[5] = static_cast<uint8_t>(index >> 8U);
    payload[6] = static_cast<uint8_t>(index >> 16U);
    payload[7] = static_cast<uint8_t>(index >> 24U);
    std::memcpy(payload.data() + 8U, bytes, length);
    *output_length = 8U + length;
}

void test_transfer_success_and_idempotence() {
    FakeStorage storage;
    WfsTransferSession session;
    const auto request = make_request();
    assert(session.begin(&storage, request, 64U) == WfsTransferSessionError::kOk);
    assert(session.state() == WfsTransferState::kReceiving);
    assert(session.transfer_id() == request.transfer_id);
    assert(session.begin(&storage, request, 64U) ==
           WfsTransferSessionError::kAlreadyActive);

    assert(session.verify() == WfsTransferSessionError::kIncompletePackage);
    const uint8_t first[] = {1U,2U,3U,4U};
    const uint8_t last[] = {5U,6U,7U};
    std::array<uint8_t, 224> payload{};
    size_t length = 0U;
    WfsDataAck ack{};
    make_data_payload(request.transfer_id, 0U, first, sizeof(first), payload, &length);
    assert(session.accept_data(payload.data(), length, &ack) ==
           WfsTransferSessionError::kOk);
    assert(ack.status == 0U && ack.received_bytes == 4U);
    assert(storage.writes == 1U);

    // A repeated DATA payload must ACK the same cumulative count without a second write.
    assert(session.accept_data(payload.data(), length, &ack) ==
           WfsTransferSessionError::kOk);
    assert(ack.status == 0U && ack.received_bytes == 4U);
    assert(storage.writes == 1U);

    make_data_payload(request.transfer_id, 1U, last, sizeof(last), payload, &length);
    assert(session.accept_data(payload.data(), length, &ack) ==
           WfsTransferSessionError::kOk);
    assert(ack.status == 0U && ack.received_bytes == 7U);
    assert(session.verify() == WfsTransferSessionError::kOk);
    assert(session.state() == WfsTransferState::kVerified);
    assert(storage.verifies == 1U);
    assert(storage.applies == 0U);
    assert(storage.verified_design_id == "test-face-01");

    assert(session.verify() == WfsTransferSessionError::kOk);
    assert(session.apply() == WfsTransferSessionError::kOk);
    assert(session.state() == WfsTransferState::kComplete);
    assert(storage.applies == 1U);
    assert(session.apply() == WfsTransferSessionError::kOk);
    assert(storage.applies == 1U);
    assert(std::strcmp(session.design_id(), "test-face-01") == 0);
}

void test_transfer_validation_and_abort() {
    FakeStorage storage;
    WfsTransferSession session;
    auto request = make_request();
    assert(session.begin(&storage, request, 6U) ==
           WfsTransferSessionError::kInvalidArgument);
    assert(storage.begins == 0U);

    request.chunk_size = 217U;
    assert(session.begin(&storage, request, 64U) ==
           WfsTransferSessionError::kInvalidArgument);
    request.chunk_size = 4U;

    storage.fail_begin = true;
    assert(session.begin(&storage, request, 64U) ==
           WfsTransferSessionError::kStorageFailure);
    storage.fail_begin = false;

    assert(session.begin(&storage, request, 64U) == WfsTransferSessionError::kOk);
    std::array<uint8_t, 224> payload{};
    size_t length = 0U;
    const uint8_t bytes[] = {1U,2U,3U,4U};
    WfsDataAck ack{};
    make_data_payload(request.transfer_id + 1U, 0U, bytes, sizeof(bytes),
                      payload, &length);
    assert(session.accept_data(payload.data(), length, &ack) ==
           WfsTransferSessionError::kWrongTransfer);
    assert(ack.status != 0U);

    make_data_payload(request.transfer_id, 0U, bytes, sizeof(bytes),
                      payload, &length);
    storage.fail_write = true;
    assert(session.accept_data(payload.data(), length, &ack) ==
           WfsTransferSessionError::kStorageFailure);
    assert(session.state() == WfsTransferState::kFailed);
    assert(storage.aborts == 1U);
    storage.fail_write = false;

    assert(session.begin(&storage, request, 64U) == WfsTransferSessionError::kOk);
    session.abort();
    assert(session.state() == WfsTransferState::kIdle);
    assert(storage.aborts == 2U);
}

void test_verify_and_apply_failures() {
    FakeStorage storage;
    WfsTransferSession session;
    auto request = make_request();
    assert(session.begin(&storage, request, 64U) == WfsTransferSessionError::kOk);

    const uint8_t first[] = {1U,2U,3U,4U};
    const uint8_t last[] = {5U,6U,7U};
    std::array<uint8_t, 224> payload{};
    size_t length = 0U;
    WfsDataAck ack{};
    make_data_payload(request.transfer_id, 0U, first, sizeof(first), payload, &length);
    assert(session.accept_data(payload.data(), length, &ack) == WfsTransferSessionError::kOk);
    make_data_payload(request.transfer_id, 1U, last, sizeof(last), payload, &length);
    assert(session.accept_data(payload.data(), length, &ack) == WfsTransferSessionError::kOk);

    storage.fail_verify = true;
    assert(session.verify() == WfsTransferSessionError::kVerificationFailed);
    assert(session.state() == WfsTransferState::kFailed);
    assert(storage.aborts == 1U);

    storage.fail_verify = false;
    assert(session.begin(&storage, request, 64U) == WfsTransferSessionError::kOk);
    make_data_payload(request.transfer_id, 0U, first, sizeof(first), payload, &length);
    assert(session.accept_data(payload.data(), length, &ack) == WfsTransferSessionError::kOk);
    make_data_payload(request.transfer_id, 1U, last, sizeof(last), payload, &length);
    assert(session.accept_data(payload.data(), length, &ack) == WfsTransferSessionError::kOk);
    assert(session.verify() == WfsTransferSessionError::kOk);
    storage.fail_apply = true;
    assert(session.apply() == WfsTransferSessionError::kApplyFailed);
    assert(session.state() == WfsTransferState::kFailed);
    // APPLY failure may happen after publication; do not abort/delete a published slot.
    assert(storage.aborts == 1U);
}

}  // namespace

int main() {
    test_transfer_success_and_idempotence();
    test_transfer_validation_and_abort();
    test_verify_and_apply_failures();
    std::puts("wfs_transfer_session_test: PASS");
    return 0;
}
