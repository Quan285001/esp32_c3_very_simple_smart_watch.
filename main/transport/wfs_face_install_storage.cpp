#include "wfs_face_install_storage.h"

#include "storage/littlefs_volume.h"

#include <cstring>

namespace watch::transport {
namespace {
constexpr size_t kLittleFsStagingReserveBytes = 4096U;
}

WfsFaceInstallStorage::WfsFaceInstallStorage(
    storage::NvsMetadataSession* metadata_session,
    const storage::BootFaceSelection& boot_selection,
    const char* mount_path)
    : metadata_session_(metadata_session),
      boot_selection_(boot_selection) {
    if (metadata_session_ == nullptr || mount_path == nullptr ||
        mount_path[0] != '/' || mount_path[1] == '\0') {
        return;
    }
    const size_t length = std::strlen(mount_path);
    if (length >= sizeof(mount_path_) || !boot_selection_.filesystem_ready) {
        return;
    }
    std::memcpy(mount_path_, mount_path, length + 1U);
    configured_ = metadata_session_->is_open();
}

bool WfsFaceInstallStorage::is_configured() const {
    return configured_;
}

uint32_t WfsFaceInstallStorage::available_staging_bytes() const {
    if (!configured_) return 0U;
    size_t total_bytes = 0U;
    size_t used_bytes = 0U;
    if (storage::get_littlefs_volume_info(&total_bytes, &used_bytes) != ESP_OK ||
        used_bytes > total_bytes) {
        return 0U;
    }
    const size_t free_bytes = total_bytes - used_bytes;
    if (free_bytes <= kLittleFsStagingReserveBytes) return 0U;
    const size_t available = free_bytes - kLittleFsStagingReserveBytes;
    return available > UINT32_MAX ? UINT32_MAX : static_cast<uint32_t>(available);
}

WfsTransferStorageResult WfsFaceInstallStorage::begin(
    const WfsTransferBeginRequest& request) {
    if (!configured_ || transaction_active_ ||
        request.design_id == nullptr || request.design_id_length == 0U ||
        request.design_id_length > storage::kMetadataDesignIdCapacity) {
        return WfsTransferStorageResult::kFailure;
    }

    if (request.package_length > available_staging_bytes()) {
        return WfsTransferStorageResult::kFailure;
    }

    storage::MetadataCandidateSet candidates{};
    storage::MetadataStoreError store_error = storage::MetadataStoreError::kOk;
    if (metadata_session_->load_candidates(&candidates, &store_error) !=
        storage::NvsMetadataSessionError::kOk) {
        return WfsTransferStorageResult::kFailure;
    }

    const bool has_active_face =
        boot_selection_.source == storage::BootFaceSource::kCustomSlotA ||
        boot_selection_.source == storage::BootFaceSource::kCustomSlotB;
    if (storage::resolve_face_slot_paths(
            mount_path_, has_active_face, boot_selection_.active_slot,
            &slot_paths_) != storage::FaceSlotPathError::kOk) {
        return WfsTransferStorageResult::kFailure;
    }

    const storage::FaceInstallCoordinatorResult result = coordinator_.begin(
        &stager_, metadata_session_, slot_paths_, request.package_length,
        boot_selection_, candidates);
    if (result.error != storage::FaceInstallCoordinatorError::kOk) {
        return WfsTransferStorageResult::kFailure;
    }

    std::memcpy(expected_design_id_, request.design_id,
                request.design_id_length);
    expected_design_id_[request.design_id_length] = '\0';
    expected_design_id_length_ = request.design_id_length;
    std::memcpy(expected_payload_sha256_, request.payload_sha256,
                sizeof(expected_payload_sha256_));
    transaction_active_ = true;
    return WfsTransferStorageResult::kOk;
}

WfsTransferStorageResult WfsFaceInstallStorage::write_chunk(
    uint64_t offset, const uint8_t* bytes, size_t length) {
    if (!transaction_active_ || bytes == nullptr || length == 0U) {
        return WfsTransferStorageResult::kFailure;
    }
    const storage::FaceInstallCoordinatorResult result =
        coordinator_.write_chunk(offset, bytes, length);
    if (result.error != storage::FaceInstallCoordinatorError::kOk) {
        transaction_active_ = false;
        return WfsTransferStorageResult::kFailure;
    }
    return WfsTransferStorageResult::kOk;
}

bool WfsFaceInstallStorage::verify_callback(
    const wfs::v1::PackageSource& source,
    storage::ActiveFaceMetadata* output,
    void* context) {
    auto* self = static_cast<WfsFaceInstallStorage*>(context);
    if (self == nullptr) return false;
    storage::WfsStagedPackageExpectedIdentity expected{
        self->expected_design_id_,
        self->expected_design_id_length_,
        self->expected_payload_sha256_,
    };
    return storage::verify_staged_wfs_package(source, output,
                                               &expected);
}

WfsTransferStorageResult WfsFaceInstallStorage::verify(
    const char* design_id, size_t design_id_length,
    const uint8_t payload_sha256[kWfsTransferDigestBytes]) {
    if (!transaction_active_ || design_id == nullptr ||
        payload_sha256 == nullptr ||
        design_id_length != expected_design_id_length_ ||
        std::memcmp(design_id, expected_design_id_, design_id_length) != 0 ||
        std::memcmp(payload_sha256, expected_payload_sha256_,
                    sizeof(expected_payload_sha256_)) != 0) {
        return WfsTransferStorageResult::kFailure;
    }
    const storage::FaceInstallCoordinatorResult result =
        coordinator_.verify(verify_callback, this);
    if (result.error != storage::FaceInstallCoordinatorError::kOk) {
        transaction_active_ = false;
        return WfsTransferStorageResult::kFailure;
    }
    return WfsTransferStorageResult::kOk;
}

WfsTransferStorageResult WfsFaceInstallStorage::apply() {
    if (!transaction_active_) return WfsTransferStorageResult::kFailure;
    const storage::FaceInstallCoordinatorResult result = coordinator_.apply();
    transaction_active_ = false;
    if (result.error != storage::FaceInstallCoordinatorError::kOk) {
        return WfsTransferStorageResult::kFailure;
    }

    const storage::ActiveFaceMetadata& committed =
        result.commit.committed_metadata;
    boot_selection_.source = committed.active_slot == 0U
        ? storage::BootFaceSource::kCustomSlotA
        : storage::BootFaceSource::kCustomSlotB;
    boot_selection_.reason = storage::BootSelectionReason::kCustomFaceReady;
    boot_selection_.filesystem_ready = true;
    boot_selection_.generation = committed.generation;
    boot_selection_.active_slot = committed.active_slot;
    boot_selection_.design_id_length = committed.design_id_length;
    std::memcpy(boot_selection_.design_id, committed.design_id,
                committed.design_id_length + 1U);
    std::memcpy(boot_selection_.package_sha256, committed.package_sha256,
                sizeof(boot_selection_.package_sha256));

    expected_design_id_[0] = '\0';
    expected_design_id_length_ = 0U;
    std::memset(expected_payload_sha256_, 0, sizeof(expected_payload_sha256_));
    return WfsTransferStorageResult::kOk;
}

void WfsFaceInstallStorage::abort() {
    if (transaction_active_) coordinator_.abort();
    transaction_active_ = false;
    expected_design_id_[0] = '\0';
    expected_design_id_length_ = 0U;
    std::memset(expected_payload_sha256_, 0, sizeof(expected_payload_sha256_));
}

const storage::BootFaceSelection&
WfsFaceInstallStorage::active_selection() const {
    return boot_selection_;
}

}  // namespace watch::transport
