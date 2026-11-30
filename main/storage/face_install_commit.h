#pragma once

#include "active_face_metadata_store.h"
#include "boot_storage_coordinator.h"
#include "nvs_metadata_session.h"

namespace watch::storage {

enum class FaceInstallPlanError : uint8_t {
    kOk,
    kNullOutput,
    kFilesystemNotReady,
    kMetadataInvalid,
    kBootStateUncertain,
    kSelectionMismatch,
};

struct FaceInstallPlan {
    uint32_t next_generation = 0;
    uint8_t target_slot = 0;
};

// Derives the inactive slot from the face actually selected at boot, not
// blindly from the newest metadata record. This preserves a valid older
// rollback face when the newest package failed verification.
FaceInstallPlanError make_face_install_plan(
    const BootFaceSelection& boot_selection,
    const MetadataCandidateSet& candidates,
    FaceInstallPlan* output);

enum class FaceInstallCommitError : uint8_t {
    kOk,
    kNullArgument,
    kPlanInvalid,
    kPackageMetadataInvalid,
    kMetadataSessionFailed,
};

// A failure after package publication is deliberately reported without
// deleting the published slot: NVS commit/readback may have persisted despite
// an error. The next boot must resolve the authoritative state from NVS.
struct FaceInstallCommitResult {
    FaceInstallCommitError error = FaceInstallCommitError::kNullArgument;
    NvsMetadataSessionError session_error = NvsMetadataSessionError::kOk;
    MetadataStoreError store_error = MetadataStoreError::kOk;
    ActiveFaceMetadata committed_metadata{};
};

FaceInstallCommitError commit_published_face_metadata(
    NvsMetadataSession* session,
    const BootFaceSelection& boot_selection,
    const FaceInstallPlan& plan,
    const ActiveFaceMetadata& verified_package,
    FaceInstallCommitResult* output);

}  // namespace watch::storage
