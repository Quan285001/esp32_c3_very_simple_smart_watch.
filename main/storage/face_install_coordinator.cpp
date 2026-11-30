#include "face_install_coordinator.h"

#include "active_face_metadata.h"

namespace watch::storage {
namespace {

struct VerifyContext {
    FacePackageMetadataVerifyCallback callback = nullptr;
    void* user_context = nullptr;
    ActiveFaceMetadata metadata{};
    bool callback_invoked = false;
};

}  // namespace

FaceInstallCoordinatorResult FaceInstallCoordinator::begin(
    FacePackageInstallPort* stager,
    NvsMetadataSession* session,
    const FaceSlotPaths& paths,
    uint64_t expected_length,
    const BootFaceSelection& boot_selection,
    const MetadataCandidateSet& candidates) {
    FaceInstallCoordinatorResult result{};
    if (state_ != State::kIdle) {
        result.error = FaceInstallCoordinatorError::kAlreadyActive;
        return result;
    }
    if (stager == nullptr || session == nullptr) {
        result.error = FaceInstallCoordinatorError::kNullArgument;
        return result;
    }
    if (!session->is_open()) {
        result.error = FaceInstallCoordinatorError::kSessionNotReady;
        return result;
    }

    FaceInstallPlan plan{};
    result.plan_error = make_face_install_plan(
        boot_selection, candidates, &plan);
    if (result.plan_error != FaceInstallPlanError::kOk) {
        result.error = FaceInstallCoordinatorError::kPlanRejected;
        return result;
    }
    if (paths.target_slot != plan.target_slot) {
        result.error = FaceInstallCoordinatorError::kTargetSlotMismatch;
        return result;
    }

    result.stager_error = stager->begin(paths, expected_length);
    if (result.stager_error != FacePackageStagerError::kOk) {
        result.error = FaceInstallCoordinatorError::kStagerFailed;
        return result;
    }

    stager_ = stager;
    session_ = session;
    boot_selection_ = boot_selection;
    plan_ = plan;
    state_ = State::kReceiving;
    result.error = FaceInstallCoordinatorError::kOk;
    return result;
}

FaceInstallCoordinatorResult FaceInstallCoordinator::write_chunk(
    uint64_t offset, const uint8_t* data, size_t length) {
    FaceInstallCoordinatorResult result{};
    if (state_ != State::kReceiving || stager_ == nullptr) {
        result.error = FaceInstallCoordinatorError::kNotReceiving;
        return result;
    }
    result.stager_error = stager_->write_chunk(offset, data, length);
    if (result.stager_error != FacePackageStagerError::kOk) {
        stager_->abort();
        reset();
        result.error = FaceInstallCoordinatorError::kStagerFailed;
        return result;
    }
    result.error = FaceInstallCoordinatorError::kOk;
    return result;
}

bool FaceInstallCoordinator::verify_and_capture(
    const wfs::v1::PackageSource& source, void* context) {
    auto* verify_context = static_cast<VerifyContext*>(context);
    if (verify_context == nullptr || verify_context->callback == nullptr ||
        verify_context->callback_invoked) {
        return false;
    }
    verify_context->callback_invoked = true;
    verify_context->metadata = {};
    if (!verify_context->callback(
            source, &verify_context->metadata, verify_context->user_context)) {
        return false;
    }

    uint8_t encoded[kMetadataRecordEncodedSize]{};
    return encode_active_face_metadata(
        &verify_context->metadata, encoded, sizeof(encoded)) ==
            MetadataCodecError::kOk;
}

FaceInstallCoordinatorResult FaceInstallCoordinator::verify(
    FacePackageMetadataVerifyCallback verify_callback,
    void* verify_context) {
    FaceInstallCoordinatorResult result{};
    if (state_ != State::kReceiving || stager_ == nullptr ||
        session_ == nullptr || verify_callback == nullptr) {
        result.error = FaceInstallCoordinatorError::kNotReceiving;
        return result;
    }

    VerifyContext capture{};
    capture.callback = verify_callback;
    capture.user_context = verify_context;
    result.stager_error = stager_->verify_staged(
        verify_and_capture, &capture);
    if (result.stager_error != FacePackageStagerError::kOk ||
        !capture.callback_invoked) {
        result.error = FaceInstallCoordinatorError::kStagerFailed;
        reset();
        return result;
    }

    verified_metadata_ = capture.metadata;
    state_ = State::kVerified;
    result.package_verified = true;
    result.error = FaceInstallCoordinatorError::kOk;
    return result;
}

FaceInstallCoordinatorResult FaceInstallCoordinator::apply() {
    FaceInstallCoordinatorResult result{};
    if (state_ != State::kVerified || stager_ == nullptr ||
        session_ == nullptr) {
        result.error = state_ == State::kReceiving
            ? FaceInstallCoordinatorError::kNotVerified
            : FaceInstallCoordinatorError::kNotReceiving;
        return result;
    }

    result.package_verified = true;
    result.stager_error = stager_->publish_verified();
    if (result.stager_error != FacePackageStagerError::kOk) {
        result.error = FaceInstallCoordinatorError::kStagerFailed;
        reset();
        return result;
    }

    result.package_published = true;
    result.commit.error = commit_published_face_metadata(
        session_, boot_selection_, plan_, verified_metadata_, &result.commit);
    if (result.commit.error != FaceInstallCommitError::kOk) {
        result.error = FaceInstallCoordinatorError::kMetadataCommitFailed;
        reset();
        return result;
    }

    result.error = FaceInstallCoordinatorError::kOk;
    reset();
    return result;
}

FaceInstallCoordinatorResult FaceInstallCoordinator::finish(
    FacePackageMetadataVerifyCallback verify_callback,
    void* verify_context) {
    FaceInstallCoordinatorResult verified = verify(
        verify_callback, verify_context);
    if (verified.error != FaceInstallCoordinatorError::kOk) return verified;
    return apply();
}

void FaceInstallCoordinator::abort() {
    if (state_ != State::kIdle && stager_ != nullptr) {
        stager_->abort();
    }
    reset();
}

bool FaceInstallCoordinator::is_receiving() const {
    return state_ == State::kReceiving;
}

bool FaceInstallCoordinator::is_verified() const {
    return state_ == State::kVerified;
}

void FaceInstallCoordinator::reset() {
    state_ = State::kIdle;
    stager_ = nullptr;
    session_ = nullptr;
    boot_selection_ = {};
    plan_ = {};
    verified_metadata_ = {};
}

const char* face_install_coordinator_error_name(
    FaceInstallCoordinatorError error) {
    switch (error) {
        case FaceInstallCoordinatorError::kOk: return "ok";
        case FaceInstallCoordinatorError::kNullArgument: return "null_argument";
        case FaceInstallCoordinatorError::kAlreadyActive: return "already_active";
        case FaceInstallCoordinatorError::kNotReceiving: return "not_receiving";
        case FaceInstallCoordinatorError::kNotVerified: return "not_verified";
        case FaceInstallCoordinatorError::kSessionNotReady: return "session_not_ready";
        case FaceInstallCoordinatorError::kPlanRejected: return "plan_rejected";
        case FaceInstallCoordinatorError::kTargetSlotMismatch: return "target_slot_mismatch";
        case FaceInstallCoordinatorError::kStagerFailed: return "stager_failed";
        case FaceInstallCoordinatorError::kMetadataCommitFailed: return "metadata_commit_failed";
    }
    return "unknown";
}

}  // namespace watch::storage
