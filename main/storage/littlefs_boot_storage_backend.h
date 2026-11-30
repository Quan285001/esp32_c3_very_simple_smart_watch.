#pragma once

#include "boot_storage_coordinator.h"
#include "littlefs_volume.h"
#include "nvs_metadata_session.h"

#include <cstddef>

namespace watch::storage {

constexpr size_t kBootStoragePartitionLabelCapacity = 16;
constexpr size_t kBootStorageMountPathCapacity = 32;

// The application supplies the WFS package verifier. It must open the file
// read-only, run the complete WFS1 verification pipeline, compare the verified
// package identity/digest with metadata, and close the file before returning.
// It must not retain path, metadata, descriptors, or verifier views.
using BootFaceFileValidator = bool (*)(
    const char* path,
    const ActiveFaceMetadata& metadata,
    void* context);

// Concrete read-only bridge from the boot policy to LittleFS and NVS.
// The partition label and mount path are injected deliberately: this module
// does not assume a flash size, partition table, or filesystem label.
class LittleFsBootStorageBackend final : public BootStorageBackend {
public:
    LittleFsBootStorageBackend(
        NvsMetadataSession* metadata_session,
        const char* partition_label,
        const char* mount_path,
        BootFaceFileValidator validator,
        void* validator_context);

    bool is_configured() const;
    bool mount_filesystem_without_format() override;
    BootMetadataStatus load_active_metadata_candidates(
        BootMetadataCandidates* output) override;
    BootFaceFileStatus validate_face_file(
        const ActiveFaceMetadata& metadata) override;

private:
    NvsMetadataSession* metadata_session_;
    BootFaceFileValidator validator_;
    void* validator_context_;
    char partition_label_[kBootStoragePartitionLabelCapacity]{};
    char mount_path_[kBootStorageMountPathCapacity]{};
    bool configured_ = false;
};

}  // namespace watch::storage
