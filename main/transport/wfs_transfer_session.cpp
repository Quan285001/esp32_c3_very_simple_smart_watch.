#include "wfs_transfer_session.h"

#include <cstring>

namespace watch::transport {

WfsTransferSessionError WfsTransferSession::begin(
    WfsTransferStoragePort* storage,
    const WfsTransferBeginRequest& request,
    uint32_t staging_capacity) {
    if (state_ == WfsTransferState::kReceiving ||
        state_ == WfsTransferState::kVerified) {
        return WfsTransferSessionError::kAlreadyActive;
    }
    if (storage == nullptr) return WfsTransferSessionError::kStorageUnavailable;
    if (request.transfer_id == 0U || request.package_length == 0U ||
        request.package_length > staging_capacity ||
        request.chunk_size == 0U ||
        request.chunk_size > kWfsPackageChunkMaximum ||
        request.design_id == nullptr || request.design_id_length == 0U ||
        request.design_id_length > kWfsTransferDesignIdCapacity) {
        return WfsTransferSessionError::kInvalidArgument;
    }

    if (storage->begin(request) != WfsTransferStorageResult::kOk) {
        return WfsTransferSessionError::kStorageFailure;
    }
    if (!receiver_.begin(request.transfer_id, request.package_length,
                         request.chunk_size)) {
        storage->abort();
        return WfsTransferSessionError::kInvalidArgument;
    }

    storage_ = storage;
    transfer_id_ = request.transfer_id;
    package_length_ = request.package_length;
    design_id_length_ = request.design_id_length;
    std::memcpy(design_id_, request.design_id, design_id_length_);
    design_id_[design_id_length_] = '\0';
    std::memcpy(payload_sha256_, request.payload_sha256,
                sizeof(payload_sha256_));
    state_ = WfsTransferState::kReceiving;
    return WfsTransferSessionError::kOk;
}

bool WfsTransferSession::write_callback(
    uint64_t offset, const uint8_t* bytes, size_t length, void* context) {
    auto* self = static_cast<WfsTransferSession*>(context);
    return self != nullptr && self->storage_ != nullptr &&
        self->storage_->write_chunk(offset, bytes, length) ==
            WfsTransferStorageResult::kOk;
}

WfsTransferSessionError WfsTransferSession::accept_data(
    const uint8_t* payload, size_t payload_length, WfsDataAck* ack) {
    if (ack == nullptr) return WfsTransferSessionError::kInvalidArgument;
    *ack = {};
    if (state_ != WfsTransferState::kReceiving || storage_ == nullptr) {
        return WfsTransferSessionError::kWrongState;
    }

    WfsDataChunkView chunk{};
    if (decode_wfs_data_chunk(payload, payload_length, &chunk) !=
        WfsDataChunkError::kOk) {
        return WfsTransferSessionError::kMalformedData;
    }

    uint32_t cumulative = receiver_.received_bytes();
    const WfsChunkAcceptError result = receiver_.accept(
        chunk, write_callback, this, &cumulative);
    ack->transfer_id = chunk.transfer_id;
    ack->chunk_index = chunk.chunk_index;
    ack->received_bytes = cumulative;
    ack->status = result == WfsChunkAcceptError::kOk ||
        result == WfsChunkAcceptError::kDuplicate ? 0U :
        static_cast<uint8_t>(result);

    if (result == WfsChunkAcceptError::kOk ||
        result == WfsChunkAcceptError::kDuplicate) {
        return WfsTransferSessionError::kOk;
    }
    if (result == WfsChunkAcceptError::kWriteFailed) {
        storage_->abort();
        state_ = WfsTransferState::kFailed;
        receiver_.reset();
        return WfsTransferSessionError::kStorageFailure;
    }
    if (result == WfsChunkAcceptError::kWrongTransfer) {
        return WfsTransferSessionError::kWrongTransfer;
    }
    return WfsTransferSessionError::kChunkRejected;
}

WfsTransferSessionError WfsTransferSession::verify() {
    if (state_ == WfsTransferState::kVerified ||
        state_ == WfsTransferState::kComplete) {
        return WfsTransferSessionError::kOk;
    }
    if (state_ != WfsTransferState::kReceiving || storage_ == nullptr) {
        return WfsTransferSessionError::kWrongState;
    }
    if (receiver_.received_bytes() != package_length_) {
        return WfsTransferSessionError::kIncompletePackage;
    }
    if (storage_->verify(design_id_, design_id_length_, payload_sha256_) !=
        WfsTransferStorageResult::kOk) {
        storage_->abort();
        state_ = WfsTransferState::kFailed;
        receiver_.reset();
        return WfsTransferSessionError::kVerificationFailed;
    }
    receiver_.reset();
    state_ = WfsTransferState::kVerified;
    return WfsTransferSessionError::kOk;
}

WfsTransferSessionError WfsTransferSession::apply() {
    if (state_ == WfsTransferState::kComplete) {
        return WfsTransferSessionError::kOk;
    }
    if (state_ != WfsTransferState::kVerified || storage_ == nullptr) {
        return WfsTransferSessionError::kWrongState;
    }
    if (storage_->apply() != WfsTransferStorageResult::kOk) {
        state_ = WfsTransferState::kFailed;
        storage_ = nullptr;
        return WfsTransferSessionError::kApplyFailed;
    }
    state_ = WfsTransferState::kComplete;
    storage_ = nullptr;
    return WfsTransferSessionError::kOk;
}

void WfsTransferSession::abort() {
    if ((state_ == WfsTransferState::kReceiving ||
         state_ == WfsTransferState::kVerified) && storage_ != nullptr) {
        storage_->abort();
    }
    reset(true);
}

void WfsTransferSession::reset(bool clear_completed_identity) {
    receiver_.reset();
    storage_ = nullptr;
    if (clear_completed_identity) {
        state_ = WfsTransferState::kIdle;
        transfer_id_ = 0U;
        package_length_ = 0U;
        design_id_length_ = 0U;
        design_id_[0] = '\0';
        std::memset(payload_sha256_, 0, sizeof(payload_sha256_));
    }
}

WfsTransferState WfsTransferSession::state() const { return state_; }
uint32_t WfsTransferSession::transfer_id() const { return transfer_id_; }
uint32_t WfsTransferSession::package_length() const { return package_length_; }
uint32_t WfsTransferSession::received_bytes() const {
    return receiver_.received_bytes();
}
const char* WfsTransferSession::design_id() const { return design_id_; }
size_t WfsTransferSession::design_id_length() const { return design_id_length_; }

const char* wfs_transfer_session_error_name(WfsTransferSessionError error) {
    switch (error) {
        case WfsTransferSessionError::kOk: return "ok";
        case WfsTransferSessionError::kInvalidArgument: return "invalid_argument";
        case WfsTransferSessionError::kAlreadyActive: return "already_active";
        case WfsTransferSessionError::kStorageUnavailable: return "storage_unavailable";
        case WfsTransferSessionError::kStorageFailure: return "storage_failure";
        case WfsTransferSessionError::kWrongState: return "wrong_state";
        case WfsTransferSessionError::kWrongTransfer: return "wrong_transfer";
        case WfsTransferSessionError::kMalformedData: return "malformed_data";
        case WfsTransferSessionError::kChunkRejected: return "chunk_rejected";
        case WfsTransferSessionError::kIncompletePackage: return "incomplete_package";
        case WfsTransferSessionError::kVerificationFailed: return "verification_failed";
        case WfsTransferSessionError::kApplyFailed: return "apply_failed";
    }
    return "unknown";
}

}  // namespace watch::transport
