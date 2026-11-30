#include "face_install_commit.h"

#include "active_face_metadata.h"

#include <cstring>

namespace watch::storage {
namespace {

bool same_selected_record(const ActiveFaceMetadata& candidate,
                          const BootFaceSelection& selection) {
    return candidate.generation == selection.generation &&
        candidate.active_slot == selection.active_slot &&
        candidate.design_id_length == selection.design_id_length &&
        candidate.design_id_length <= kMetadataDesignIdCapacity &&
        std::memcmp(candidate.design_id, selection.design_id,
                    candidate.design_id_length) == 0 &&
        std::memcmp(candidate.package_sha256, selection.package_sha256,
                    kMetadataDigestSize) == 0;
}

}  // namespace

FaceInstallPlanError make_face_install_plan(
    const BootFaceSelection& boot_selection,
    const MetadataCandidateSet& candidates,
    FaceInstallPlan* output) {
    if (output == nullptr) return FaceInstallPlanError::kNullOutput;
    *output = {};

    if (!boot_selection.filesystem_ready) {
        return FaceInstallPlanError::kFilesystemNotReady;
    }

    if (candidates.state == MetadataLoadState::kEmpty) {
        if (candidates.count != 0U ||
            boot_selection.source != BootFaceSource::kBuiltInFallback ||
            boot_selection.reason != BootSelectionReason::kMetadataEmpty) {
            return FaceInstallPlanError::kMetadataInvalid;
        }
        output->next_generation = 0U;
        output->target_slot = 0U;
        return FaceInstallPlanError::kOk;
    }

    if (candidates.state != MetadataLoadState::kFound ||
        candidates.count == 0U || candidates.count > 2U) {
        return FaceInstallPlanError::kMetadataInvalid;
    }

    for (uint8_t i = 0U; i < candidates.count; ++i) {
        const ActiveFaceMetadata& candidate = candidates.records[i];
        if (candidate.active_slot > 1U ||
            candidate.design_id_length == 0U ||
            candidate.design_id_length > kMetadataDesignIdCapacity ||
            candidate.design_id[candidate.design_id_length] != '\0') {
            return FaceInstallPlanError::kMetadataInvalid;
        }
    }
    const ActiveFaceMetadata& newest = candidates.records[0];

    uint8_t protected_slot = newest.active_slot;
    if (boot_selection.source == BootFaceSource::kCustomSlotA ||
        boot_selection.source == BootFaceSource::kCustomSlotB) {
        if (boot_selection.reason != BootSelectionReason::kCustomFaceReady &&
            boot_selection.reason !=
                BootSelectionReason::kPreviousGenerationReady) {
            return FaceInstallPlanError::kBootStateUncertain;
        }
        if (boot_selection.active_slot > 1U ||
            boot_selection.source !=
                (boot_selection.active_slot == 0U
                    ? BootFaceSource::kCustomSlotA
                    : BootFaceSource::kCustomSlotB)) {
            return FaceInstallPlanError::kSelectionMismatch;
        }

        const uint8_t selected_candidate_index =
            boot_selection.reason == BootSelectionReason::kCustomFaceReady
                ? 0U : 1U;
        if ((boot_selection.reason ==
                 BootSelectionReason::kPreviousGenerationReady &&
             candidates.count < 2U) ||
            !same_selected_record(
                candidates.records[selected_candidate_index], boot_selection)) {
            return FaceInstallPlanError::kSelectionMismatch;
        }
        // Protect the face actually booted. In the rollback case this can be
        // the older generation, while NVS still requires the next generation
        // after the newest metadata record.
        protected_slot = boot_selection.active_slot;
    } else {
        if (boot_selection.reason == BootSelectionReason::kFaceFileIoError ||
            boot_selection.reason ==
                BootSelectionReason::kFilesystemUnavailable ||
            boot_selection.reason ==
                BootSelectionReason::kMetadataUnavailable ||
            boot_selection.reason == BootSelectionReason::kMetadataInvalid ||
            (boot_selection.reason != BootSelectionReason::kFaceFileMissing &&
             boot_selection.reason != BootSelectionReason::kFaceFileInvalid)) {
            return FaceInstallPlanError::kBootStateUncertain;
        }
    }

    output->next_generation = newest.generation + 1U;
    // When boot fell back because no custom package was usable, there is no\n    // active slot to protect. Match the first-install path resolver and target\n    // slot A; preserve the newest metadata generation for monotonic commits.\n    output->target_slot = boot_selection.source == BootFaceSource::kBuiltInFallback\n        ? 0U : static_cast<uint8_t>(1U - protected_slot);
    return FaceInstallPlanError::kOk;
}

FaceInstallCommitError commit_published_face_metadata(
    NvsMetadataSession* session,
    const BootFaceSelection& boot_selection,
    const FaceInstallPlan& plan,
    const ActiveFaceMetadata& verified_package,
    FaceInstallCommitResult* output) {
    if (output == nullptr) return FaceInstallCommitError::kNullArgument;
    *output = {};
    if (session == nullptr) {
        output->error = FaceInstallCommitError::kNullArgument;
        return output->error;
    }
    if (plan.target_slot > 1U || !session->is_open()) {
        output->error = plan.target_slot > 1U
            ? FaceInstallCommitError::kPlanInvalid
            : FaceInstallCommitError::kMetadataSessionFailed;
        output->session_error = NvsMetadataSessionError::kNotStarted;
        return output->error;
    }

    // Re-read the current metadata immediately before commit. A stale plan
    // must not activate a package into a slot that is no longer inactive.
    MetadataCandidateSet current_candidates{};
    output->session_error = session->load_candidates(
        &current_candidates, &output->store_error);
    if (output->session_error != NvsMetadataSessionError::kOk) {
        output->error = FaceInstallCommitError::kMetadataSessionFailed;
        return output->error;
    }
    FaceInstallPlan current_plan{};
    const FaceInstallPlanError plan_error = make_face_install_plan(
        boot_selection, current_candidates, &current_plan);
    if (plan_error != FaceInstallPlanError::kOk ||
        current_plan.next_generation != plan.next_generation ||
        current_plan.target_slot != plan.target_slot) {
        output->error = FaceInstallCommitError::kPlanInvalid;
        return output->error;
    }

    ActiveFaceMetadata next = verified_package;
    next.generation = plan.next_generation;
    next.active_slot = plan.target_slot;

    uint8_t encoded[kMetadataRecordEncodedSize]{};
    if (encode_active_face_metadata(&next, encoded, sizeof(encoded)) !=
        MetadataCodecError::kOk) {
        output->error = FaceInstallCommitError::kPackageMetadataInvalid;
        return output->error;
    }

    output->committed_metadata = next;
    output->session_error = session->save(&next, &output->store_error);
    if (output->session_error != NvsMetadataSessionError::kOk) {
        // Do not remove or roll back the published package here. A failed
        // NVS commit/readback can be ambiguous; boot-time dual-copy recovery
        // decides whether the new metadata record became durable.
        output->error = FaceInstallCommitError::kMetadataSessionFailed;
        return output->error;
    }

    output->error = FaceInstallCommitError::kOk;
    return output->error;
}

}  // namespace watch::storage
