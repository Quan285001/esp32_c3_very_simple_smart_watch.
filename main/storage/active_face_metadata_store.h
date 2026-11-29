#pragma once

#include "active_face_metadata.h"

#include <cstddef>
#include <cstdint>

namespace watch::storage {

// The backend maps copy_index 0/1 to two independent persistent keys.
// read_blob returns kNotFound only when the key does not exist. Any other
// failure is distinct from a missing key and must not be treated as empty.
// On kOk it sets actual_size to the stored length. If that length exceeds
// capacity, it must not copy bytes; the caller can classify the copy invalid.
enum class MetadataBackendResult : uint8_t {
    kOk,
    kNotFound,
    kError,
};

class MetadataBlobBackend {
public:
    virtual ~MetadataBlobBackend() = default;
    virtual MetadataBackendResult read_blob(uint8_t copy_index,
                                            uint8_t* output,
                                            size_t capacity,
                                            size_t* actual_size) = 0;
    virtual MetadataBackendResult write_blob(uint8_t copy_index,
                                             const uint8_t* data,
                                             size_t length) = 0;
    virtual MetadataBackendResult commit() = 0;
};

enum class MetadataStoreError : uint8_t {
    kOk,
    kNullInput,
    kNullOutput,
    kBackendReadFailed,
    kBackendWriteFailed,
    kCommitFailed,
    kReadbackFailed,
    kNoValidRecord,
    kGenerationMismatch,
    kGenerationAmbiguous,
    kEqualGenerationConflict,
    kInvalidRecord,
};

enum class MetadataLoadState : uint8_t {
    kFound,
    kEmpty,
};

struct MetadataLoadResult {
    MetadataLoadState state = MetadataLoadState::kEmpty;
    uint8_t copy_index = 0;
};

struct MetadataCandidateSet {
    MetadataLoadState state = MetadataLoadState::kEmpty;
    uint8_t count = 0;
    uint8_t copy_indices[2] = {};
    ActiveFaceMetadata records[2] = {};
};

// Two-copy metadata store. It never updates the currently selected copy:
// writes go to the other key, are committed, then read back and decoded.
// The caller owns backend initialization and serializes all store calls.
class ActiveFaceMetadataStore {
public:
    explicit ActiveFaceMetadataStore(MetadataBlobBackend* backend);

    MetadataStoreError load(ActiveFaceMetadata* output,
                            MetadataLoadResult* result);

    // Returns valid records ordered newest-first. Equal identical generations
    // are collapsed to one candidate; conflicts and ambiguous generations fail.
    MetadataStoreError load_candidates(MetadataCandidateSet* output);

    // First save must use generation 0. Later saves must use current+1
    // (uint32 wrap is intentional). The active copy is never overwritten.
    MetadataStoreError save(const ActiveFaceMetadata* metadata);

private:
    MetadataBlobBackend* backend_;
};

const char* metadata_store_error_name(MetadataStoreError error);

}  // namespace watch::storage
