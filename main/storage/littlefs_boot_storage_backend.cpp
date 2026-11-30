#include "littlefs_boot_storage_backend.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>

namespace watch::storage {
namespace {

bool copy_bounded(char* output, size_t capacity, const char* input) {
    if (output == nullptr || capacity < 2U || input == nullptr ||
        input[0] == '\0') {
        return false;
    }
    const size_t length = std::strlen(input);
    if (length >= capacity) return false;
    std::memcpy(output, input, length + 1U);
    return true;
}

}  // namespace

LittleFsBootStorageBackend::LittleFsBootStorageBackend(
    NvsMetadataSession* metadata_session,
    const char* partition_label,
    const char* mount_path,
    BootFaceFileValidator validator,
    void* validator_context)
    : metadata_session_(metadata_session),
      validator_(validator),
      validator_context_(validator_context) {
    configured_ =
        metadata_session_ != nullptr &&
        validator_ != nullptr &&
        copy_bounded(partition_label_, sizeof(partition_label_), partition_label) &&
        copy_bounded(mount_path_, sizeof(mount_path_), mount_path) &&
        mount_path_[0] == '/' &&
        mount_path_[1] != '\0';
    if (!configured_) {
        partition_label_[0] = '\0';
        mount_path_[0] = '\0';
    }
}

bool LittleFsBootStorageBackend::is_configured() const {
    return configured_;
}

bool LittleFsBootStorageBackend::mount_filesystem_without_format() {
    if (!configured_) return false;
    // mount_littlefs_volume() explicitly sets format_if_mount_failed=false.
    return mount_littlefs_volume(partition_label_, mount_path_) == ESP_OK;
}

BootMetadataStatus LittleFsBootStorageBackend::load_active_metadata_candidates(
    BootMetadataCandidates* output) {
    if (output == nullptr) return BootMetadataStatus::kInvalid;
    *output = {};
    if (!configured_ || metadata_session_ == nullptr ||
        !metadata_session_->is_open()) {
        return BootMetadataStatus::kUnavailable;
    }

    MetadataCandidateSet candidates{};
    MetadataStoreError store_error = MetadataStoreError::kOk;
    const NvsMetadataSessionError result =
        metadata_session_->load_candidates(&candidates, &store_error);
    if (result != NvsMetadataSessionError::kOk) {
        if (store_error == MetadataStoreError::kBackendReadFailed) {
            return BootMetadataStatus::kUnavailable;
        }
        return BootMetadataStatus::kInvalid;
    }

    if (candidates.state == MetadataLoadState::kEmpty) {
        return BootMetadataStatus::kEmpty;
    }
    if (candidates.count == 0U || candidates.count > 2U) {
        return BootMetadataStatus::kInvalid;
    }

    output->count = candidates.count;
    for (uint8_t i = 0; i < candidates.count; ++i) {
        output->records[i] = candidates.records[i];
    }
    return BootMetadataStatus::kFound;
}

BootFaceFileStatus LittleFsBootStorageBackend::validate_face_file(
    const ActiveFaceMetadata& metadata) {
    if (!configured_ || validator_ == nullptr ||
        metadata.active_slot > 1U ||
        metadata.design_id_length > kMetadataDesignIdCapacity ||
        metadata.design_id[metadata.design_id_length] != '\0') {
        return BootFaceFileStatus::kInvalid;
    }

    char path[kBootStorageMountPathCapacity + 8U]{};
    const char* leaf = metadata.active_slot == 0U ? "A.wfs" : "B.wfs";
    const int count = std::snprintf(
        path, sizeof(path), "%s/%s", mount_path_, leaf);
    if (count <= 0 || static_cast<size_t>(count) >= sizeof(path)) {
        return BootFaceFileStatus::kInvalid;
    }

    struct stat info{};
    if (stat(path, &info) != 0) {
        return errno == ENOENT
            ? BootFaceFileStatus::kMissing
            : BootFaceFileStatus::kIoError;
    }
    if (!S_ISREG(info.st_mode) || info.st_size <= 0) {
        return BootFaceFileStatus::kInvalid;
    }

    return validator_(path, metadata, validator_context_)
        ? BootFaceFileStatus::kValid
        : BootFaceFileStatus::kInvalid;
}

}  // namespace watch::storage
