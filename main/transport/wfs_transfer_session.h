#pragma once

#include "wfs_ble_protocol.h"

#include <cstddef>
#include <cstdint>

namespace watch::transport {

constexpr size_t kWfsTransferDesignIdCapacity = 256U;
constexpr size_t kWfsTransferDigestBytes = 32U;

struct WfsTransferBeginRequest {
    uint32_t transfer_id = 0U;
    uint32_t package_length = 0U;
    uint16_t chunk_size = 0U;
    const char* design_id = nullptr;
    size_t design_id_length = 0U;
    uint8_t payload_sha256[kWfsTransferDigestBytes]{};
};

enum class WfsTransferStorageResult : uint8_t {
    kOk,
    kFailure,
};

// Narrow adapter implemented by firmware storage glue. It intentionally
// exposes only the operations needed by the WFS upload transaction.
class WfsTransferStoragePort {
public:
    virtual ~WfsTransferStoragePort() = default;
    virtual WfsTransferStorageResult begin(
        const WfsTransferBeginRequest& request) = 0;
    virtual WfsTransferStorageResult write_chunk(
        uint64_t offset, const uint8_t* bytes, size_t length) = 0;
    virtual WfsTransferStorageResult verify(
        const char* design_id, size_t design_id_length,
        const uint8_t payload_sha256[kWfsTransferDigestBytes]) = 0;
    virtual WfsTransferStorageResult apply() = 0;
    virtual void abort() = 0;
};

enum class WfsTransferState : uint8_t {
    kIdle,
    kReceiving,
    kVerified,
    kComplete,
    kFailed,
};

enum class WfsTransferSessionError : uint8_t {
    kOk,
    kInvalidArgument,
    kAlreadyActive,
    kStorageUnavailable,
    kStorageFailure,
    kWrongState,
    kWrongTransfer,
    kMalformedData,
    kChunkRejected,
    kIncompletePackage,
    kVerificationFailed,
    kApplyFailed,
};

// Coordinates protocol-level stop-and-wait DATA with the storage VERIFY/APPLY
// boundary. It owns no package bytes and uses only bounded metadata buffers.
class WfsTransferSession {
public:
    WfsTransferSession() = default;
    WfsTransferSession(const WfsTransferSession&) = delete;
    WfsTransferSession& operator=(const WfsTransferSession&) = delete;

    WfsTransferSessionError begin(
        WfsTransferStoragePort* storage,
        const WfsTransferBeginRequest& request,
        uint32_t staging_capacity);

    WfsTransferSessionError accept_data(
        const uint8_t* payload, size_t payload_length, WfsDataAck* ack);

    WfsTransferSessionError verify();
    WfsTransferSessionError apply();
    void abort();

    WfsTransferState state() const;
    uint32_t transfer_id() const;
    uint32_t package_length() const;
    uint32_t received_bytes() const;
    const char* design_id() const;
    size_t design_id_length() const;

private:
    WfsTransferState state_ = WfsTransferState::kIdle;
    WfsTransferStoragePort* storage_ = nullptr;
    WfsStopAndWaitReceiver receiver_{};
    uint32_t transfer_id_ = 0U;
    uint32_t package_length_ = 0U;
    size_t design_id_length_ = 0U;
    char design_id_[kWfsTransferDesignIdCapacity + 1U]{};
    uint8_t payload_sha256_[kWfsTransferDigestBytes]{};

    static bool write_callback(
        uint64_t offset, const uint8_t* bytes, size_t length, void* context);
    void reset(bool clear_completed_identity);
};

const char* wfs_transfer_session_error_name(WfsTransferSessionError error);

}  // namespace watch::transport
