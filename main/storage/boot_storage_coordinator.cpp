#include "boot_storage_coordinator.h"

#include <cstring>

namespace watch::storage {

BootSelectionReason select_boot_face(
    BootStorageBackend* backend,
    BootFaceSelection* output) {
    if (output == nullptr) {
        return BootSelectionReason::kInvalidArgument;
    }

    *output = {};
    output->source = BootFaceSource::kBuiltInFallback;
    output->reason = BootSelectionReason::kInvalidArgument;

    if (backend == nullptr) {
        return output->reason;
    }

    if (!backend->mount_filesystem_without_format()) {
        output->reason = BootSelectionReason::kFilesystemUnavailable;
        return output->reason;
    }
    output->filesystem_ready = true;

    BootMetadataCandidates candidates{};
    const BootMetadataStatus metadata_status =
        backend->load_active_metadata_candidates(&candidates);

    if (metadata_status == BootMetadataStatus::kEmpty) {
        output->reason = BootSelectionReason::kMetadataEmpty;
        return output->reason;
    }
    if (metadata_status == BootMetadataStatus::kUnavailable) {
        output->reason = BootSelectionReason::kMetadataUnavailable;
        return output->reason;
    }
    if (metadata_status != BootMetadataStatus::kFound ||
        candidates.count == 0U || candidates.count > 2U) {
        output->reason = BootSelectionReason::kMetadataInvalid;
        return output->reason;
    }

    BootSelectionReason newest_file_failure =
        BootSelectionReason::kFaceFileInvalid;
    for (uint8_t index = 0; index < candidates.count; ++index) {
        const ActiveFaceMetadata& metadata = candidates.records[index];
        // Never trust a backend candidate until its bounds and slot are checked.
        if (metadata.active_slot > 1U ||
            metadata.design_id_length > kMetadataDesignIdCapacity ||
            metadata.design_id[metadata.design_id_length] != '\0') {
            output->reason = BootSelectionReason::kMetadataInvalid;
            return output->reason;
        }

        const BootFaceFileStatus file_status =
            backend->validate_face_file(metadata);
        if (file_status == BootFaceFileStatus::kValid) {
            output->source = metadata.active_slot == 0U
                ? BootFaceSource::kCustomSlotA
                : BootFaceSource::kCustomSlotB;
            output->reason = index == 0U
                ? BootSelectionReason::kCustomFaceReady
                : BootSelectionReason::kPreviousGenerationReady;
            output->generation = metadata.generation;
            output->active_slot = metadata.active_slot;
            output->design_id_length = metadata.design_id_length;
            std::memcpy(output->design_id, metadata.design_id,
                        metadata.design_id_length);
            output->design_id[metadata.design_id_length] = '\0';
            std::memcpy(output->package_sha256, metadata.package_sha256,
                        kMetadataDigestSize);
            return output->reason;
        }

        if (file_status == BootFaceFileStatus::kIoError) {
            // An I/O error on either candidate means its validity is unknown.
            // Preserve that diagnostic instead of reporting only the newest
            // candidate's earlier missing/invalid result.
            output->reason = BootSelectionReason::kFaceFileIoError;
            return output->reason;
        }
        if (index == 0U) {
            newest_file_failure = file_status == BootFaceFileStatus::kMissing
                ? BootSelectionReason::kFaceFileMissing
                : BootSelectionReason::kFaceFileInvalid;
        }
    }

    output->reason = newest_file_failure;
    return output->reason;
}

const char* boot_selection_reason_name(BootSelectionReason reason) {
    switch (reason) {
        case BootSelectionReason::kCustomFaceReady: return "custom_face_ready";
        case BootSelectionReason::kPreviousGenerationReady: return "previous_generation_ready";
        case BootSelectionReason::kFilesystemUnavailable: return "filesystem_unavailable";
        case BootSelectionReason::kMetadataEmpty: return "metadata_empty";
        case BootSelectionReason::kMetadataUnavailable: return "metadata_unavailable";
        case BootSelectionReason::kMetadataInvalid: return "metadata_invalid";
        case BootSelectionReason::kFaceFileMissing: return "face_file_missing";
        case BootSelectionReason::kFaceFileInvalid: return "face_file_invalid";
        case BootSelectionReason::kFaceFileIoError: return "face_file_io_error";
        case BootSelectionReason::kInvalidArgument: return "invalid_argument";
    }
    return "unknown";
}

}  // namespace watch::storage
