#pragma once

#include "storage/boot_storage_coordinator.h"
#include "storage/face_install_coordinator.h"
#include "storage/face_package_stager.h"
#include "storage/littlefs_boot_storage_backend.h"
#include "storage/nvs_metadata_session.h"
#include "storage/wfs1_boot_face_validator.h"
#include "wfs_transfer_session.h"

namespace watch::transport {

// Concrete bridge from the WFS transfer session to the existing A/B + NVS
// install transaction. The mount path and boot selection are supplied by app
// startup; this class does not mount, format, or erase storage.
class WfsFaceInstallStorage final : public WfsTransferStoragePort {
public:
    WfsFaceInstallStorage(
        storage::NvsMetadataSession* metadata_session,
        const storage::BootFaceSelection& boot_selection,
        const char* mount_path);

    bool is_configured() const;
    uint32_t available_staging_bytes() const;

    WfsTransferStorageResult begin(
        const WfsTransferBeginRequest& request) override;
    WfsTransferStorageResult write_chunk(
        uint64_t offset, const uint8_t* bytes, size_t length) override;
    WfsTransferStorageResult verify(
        const char* design_id, size_t design_id_length,
        const uint8_t payload_sha256[kWfsTransferDigestBytes]) override;
    WfsTransferStorageResult apply() override;
    void abort() override;

    const storage::BootFaceSelection& active_selection() const;

private:
    storage::NvsMetadataSession* metadata_session_ = nullptr;
    storage::BootFaceSelection boot_selection_{};
    storage::FaceSlotPaths slot_paths_{};
    storage::FacePackageStager stager_{};
    storage::FaceInstallCoordinator coordinator_{};
    char mount_path_[storage::kBootStorageMountPathCapacity]{};
    char expected_design_id_[storage::kWfsTransferDesignIdCapacity + 1U]{};
    uint8_t expected_payload_sha256_[kWfsTransferDigestBytes]{};
    size_t expected_design_id_length_ = 0U;
    bool configured_ = false;
    bool transaction_active_ = false;

    static bool verify_callback(
        const wfs::v1::PackageSource& source,
        storage::ActiveFaceMetadata* output,
        void* context);
};

}  // namespace watch::transport
