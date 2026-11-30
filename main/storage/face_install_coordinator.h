#pragma once

#include "face_install_commit.h"
#include "face_package_stager.h"

namespace watch::storage {

using FacePackageMetadataVerifyCallback = bool (*)(
    const wfs::v1::PackageSource& source,
    ActiveFaceMetadata* verified_metadata,
    void* context);

// Narrow port makes the install transaction testable without LittleFS hardware.
class FacePackageInstallPort {
public:
    virtual ~FacePackageInstallPort() = default;
    virtual FacePackageStagerError begin(
        const FaceSlotPaths& paths, uint64_t expected_length) = 0;
    virtual FacePackageStagerError write_chunk(
        uint64_t offset, const uint8_t* data, size_t length) = 0;
    virtual FacePackageStagerError verify_and_publish(
        FacePackageVerifyCallback verify, void* verify_context) = 0;
    virtual void abort() = 0;
    virtual bool is_receiving() const = 0;
};

enum class FaceInstallCoordinatorError : uint8_t {
    kOk,
    kNullArgument,
    kAlreadyActive,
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

    FaceInstallCoordinatorResult finish(
        FacePackageMetadataVerifyCallback verify,
        void* verify_context);

    void abort();
    bool is_receiving() const;

private:
    enum class State : uint8_t { kIdle, kReceiving };
    State state_ = State::kIdle;
    FacePackageInstallPort* stager_ = nullptr;
    NvsMetadataSession* session_ = nullptr;
    BootFaceSelection boot_selection_{};
    FaceInstallPlan plan_{};

    static bool verify_and_capture(
        const wfs::v1::PackageSource& source, void* context);
    void reset();
};

const char* face_install_coordinator_error_name(
    FaceInstallCoordinatorError error);

}  // namespace watch::storage
