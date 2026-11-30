#pragma once

#include "face_install_commit.h"
#include "face_package_stager.h"

namespace watch::storage {

using FacePackageMetadataVerifyCallback = bool (*)(
    const wfs::v1::PackageSource& source,
    ActiveFaceMetadata* verified_metadata,
    void* context);

enum class FaceInstallCoordinatorError : uint8_t {
    kOk,
    kNullArgument,
    kAlreadyActive,
    kNotReceiving,
    kNotVerified,
    kSessionNotReady,
    kPlanRejected,
    kTargetSlotMismatch,
    kStagerFailed,
    kMetadataCommitFailed,
};

struct FaceInstallCoordinatorResult {
    FaceInstallCoordinatorError error = FaceInstallCoordinatorError::kNullArgument;
    FaceInstallPlanError plan_error = FaceInstallPlanError::kOk;
    FacePackageStagerError stager_error = FacePackageStagerError::kOk;
    FaceInstallCommitResult commit{};
    bool package_verified = false;
    bool package_published = false;
};

// Coordinates one non-resumable installation:
// receive -> verify -> publish inactive slot -> commit dual-copy NVS metadata.
// It never deletes a published package. If metadata commit is uncertain, boot
// selection remains the authority for deciding which package is active.
class FaceInstallCoordinator {
public:
    FaceInstallCoordinator() = default;
    FaceInstallCoordinator(const FaceInstallCoordinator&) = delete;
    FaceInstallCoordinator& operator=(const FaceInstallCoordinator&) = delete;

    FaceInstallCoordinatorResult begin(
        FacePackageInstallPort* stager,
        NvsMetadataSession* session,
        const FaceSlotPaths& paths,
        uint64_t expected_length,
        const BootFaceSelection& boot_selection,
        const MetadataCandidateSet& candidates);

    FaceInstallCoordinatorResult write_chunk(
        uint64_t offset, const uint8_t* data, size_t length);

    // VERIFY validates the .part package and captures its identity without
    // publishing it. APPLY publishes the verified package and commits metadata.
    FaceInstallCoordinatorResult verify(
        FacePackageMetadataVerifyCallback verify,
        void* verify_context);
    FaceInstallCoordinatorResult apply();

    // Convenience operation for non-protocol callers: VERIFY followed by APPLY.
    FaceInstallCoordinatorResult finish(
        FacePackageMetadataVerifyCallback verify,
        void* verify_context);

    void abort();
    bool is_receiving() const;
    bool is_verified() const;

private:
    enum class State : uint8_t { kIdle, kReceiving, kVerified };
    State state_ = State::kIdle;
    FacePackageInstallPort* stager_ = nullptr;
    NvsMetadataSession* session_ = nullptr;
    BootFaceSelection boot_selection_{};
    FaceInstallPlan plan_{};
    ActiveFaceMetadata verified_metadata_{};

    static bool verify_and_capture(
        const wfs::v1::PackageSource& source, void* context);
    void reset();
};

const char* face_install_coordinator_error_name(
    FaceInstallCoordinatorError error);

}  // namespace watch::storage
