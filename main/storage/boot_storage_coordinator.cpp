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

    ActiveFaceMetadata metadata{};
    const BootMetadataStatus metadata_status =
        backend->load_active_metadata(&metadata);

    if (metadata_status == BootMetadataStatus::kEmpty) {
        output->reason = BootSelectionReason::kMetadataEmpty;
        return output->reason;
    }
    if (metadata_status == BootMetadataStatus::kUnavailable) {
        output->reason = BootSelectionReason::kMetadataUnavailable;
        return output->reason;
    }
    if (metadata_status != BootMetadataStatus::kFound) {
        output->reason = BootSelectionReason::kMetadataInvalid;
        return output->reason;
    }

    // Do not trust backend-provided metadata fields until their bounds and slot
    // are checked. The normal NVS store returns decoded records, but this
    // coordinator remains safe against a faulty adapter.
    if (metadata.active_slot > 1U ||
        metadata.design_id_length > kMetadataDesignIdCapacity ||
        metadata.design_id[metadata.design_id_length] != '\0') {
        output->reason = BootSelectionReason::kMetadataInvalid;
        return output->reason;
    }

    const BootFaceFileStatus file_status =
        backend->validate_face_file(metadata);
    if (file_status != BootFaceFileStatus::kValid) {
        switch (file_status) {
            case BootFaceFileStatus::kMissing:
                output->reason = BootSelectionReason::kFaceFileMissing;
                break;
            case BootFaceFileStatus::kInvalid:
                output->reason = BootSelectionReason::kFaceFileInvalid;
                break;
            case BootFaceFileStatus::kIoError:
                output->reason = BootSelectionReason::kFaceFileIoError;
                break;
            case BootFaceFileStatus::kValid:
                break;
        }
        return output->reason;
    }

    output->source = metadata.active_slot == 0U
        ? BootFaceSource::kCustomSlotA
        : BootFaceSource::kCustomSlotB;
    output->reason = BootSelectionReason::kCustomFaceReady;
    output->generation = metadata.generation;
    output->active_slot = metadata.active_slot;
    output->design_id_length = metadata.design_id_length;
    std::memcpy(output->design_id, metadata.design_id,
                metadata.design_id_length);
    output->design_id[metadata.design_id_length] = '\0';
    return output->reason;
}

const char* boot_selection_reason_name(BootSelectionReason reason) {
    switch (reason) {
        case BootSelectionReason::kCustomFaceReady: return "custom_face_ready";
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
