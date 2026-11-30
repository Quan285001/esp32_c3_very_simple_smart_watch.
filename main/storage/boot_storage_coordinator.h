#pragma once

#include "active_face_metadata.h"

#include <cstdint>

namespace watch::storage {

// Boot selection deliberately has no formatting, deletion, or persistence API.
// A backend implementation may only mount/read/validate during this operation.
enum class BootMetadataStatus : uint8_t {
    kFound,
    kEmpty,
    kUnavailable,
    kInvalid,
};

enum class BootFaceFileStatus : uint8_t {
    kValid,
    kMissing,
    kInvalid,
    kIoError,
};

enum class BootFaceSource : uint8_t {
    kBuiltInFallback,
    kCustomSlotA,
    kCustomSlotB,
};

enum class BootSelectionReason : uint8_t {
    kCustomFaceReady,
    kPreviousGenerationReady,
    kFilesystemUnavailable,
    kMetadataEmpty,
    kMetadataUnavailable,
    kMetadataInvalid,
    kFaceFileMissing,
    kFaceFileInvalid,
    kFaceFileIoError,
    kInvalidArgument,
};

struct BootMetadataCandidates {
    uint8_t count = 0;
    ActiveFaceMetadata records[2] = {};
};

struct BootFaceSelection {
    BootFaceSource source = BootFaceSource::kBuiltInFallback;
    BootSelectionReason reason = BootSelectionReason::kInvalidArgument;
    bool filesystem_ready = false;
    uint32_t generation = 0;
    uint8_t active_slot = 0;
    uint16_t design_id_length = 0;
    char design_id[kMetadataDesignIdCapacity + 1] = {};
    uint8_t package_sha256[kMetadataDigestSize] = {};
};

// Narrow read-only boundary for boot selection. Implementations must not format
// or erase storage, modify metadata, or retain the output metadata pointer.
class BootStorageBackend {
public:
    virtual ~BootStorageBackend() = default;
    virtual bool mount_filesystem_without_format() = 0;
    // Returns one or two valid records ordered newest-first. The backend
    // must preserve metadata-store errors instead of treating read failures
    // as an empty candidate set.
    virtual BootMetadataStatus load_active_metadata_candidates(
        BootMetadataCandidates* output) = 0;
    virtual BootFaceFileStatus validate_face_file(
        const ActiveFaceMetadata& metadata) = 0;
};

// Selects a custom face only after filesystem mount, metadata load, and face
// validation all succeed. Every failure deterministically selects built-in
// fallback. The output is cleared before any backend operation.
BootSelectionReason select_boot_face(
    BootStorageBackend* backend,
    BootFaceSelection* output);

const char* boot_selection_reason_name(BootSelectionReason reason);

}  // namespace watch::storage
