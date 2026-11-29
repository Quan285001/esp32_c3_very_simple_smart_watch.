#include "active_face_metadata_store.h"

namespace watch::storage {
namespace {

struct CopyState {
    bool missing = false;
    bool valid = false;
    ActiveFaceMetadata metadata{};
};

MetadataStoreError read_copy(MetadataBlobBackend* backend,
                              uint8_t index,
                              CopyState* state) {
    uint8_t encoded[kMetadataRecordEncodedSize]{};
    size_t actual_size = 0;
    const MetadataBackendResult result =
        backend->read_blob(index, encoded, sizeof(encoded), &actual_size);

    if (result == MetadataBackendResult::kNotFound) {
        state->missing = true;
        return MetadataStoreError::kOk;
    }
    if (result != MetadataBackendResult::kOk) {
        return MetadataStoreError::kBackendReadFailed;
    }
    if (actual_size != sizeof(encoded)) {
        return MetadataStoreError::kOk;  // Existing but wrong-sized copy.
    }

    const MetadataCodecError decode =
        decode_active_face_metadata(encoded, actual_size, &state->metadata);
    if (decode != MetadataCodecError::kOk) {
        return MetadataStoreError::kOk;  // Existing but invalid copy.
    }
    state->valid = true;
    return MetadataStoreError::kOk;
}

MetadataStoreError inspect_copies(MetadataBlobBackend* backend,
                                  CopyState* first,
                                  CopyState* second) {
    MetadataStoreError error = read_copy(backend, 0, first);
    if (error != MetadataStoreError::kOk) return error;
    return read_copy(backend, 1, second);
}

MetadataStoreError select_copies(const CopyState& first,
                                 const CopyState& second,
                                 ActiveFaceMetadata* selected,
                                 uint8_t* selected_index) {
    if (!first.valid && !second.valid) {
        if (first.missing && second.missing) return MetadataStoreError::kNoValidRecord;
        return MetadataStoreError::kInvalidRecord;
    }
    if (first.valid && !second.valid) {
        *selected = first.metadata;
        *selected_index = 0;
        return MetadataStoreError::kOk;
    }
    if (!first.valid && second.valid) {
        *selected = second.metadata;
        *selected_index = 1;
        return MetadataStoreError::kOk;
    }

    switch (compare_metadata_generations(first.metadata.generation,
                                         second.metadata.generation)) {
        case GenerationOrder::kFirstNewer:
            *selected = first.metadata;
            *selected_index = 0;
            return MetadataStoreError::kOk;
        case GenerationOrder::kSecondNewer:
            *selected = second.metadata;
            *selected_index = 1;
            return MetadataStoreError::kOk;
        case GenerationOrder::kEqual:
            if (select_newest_active_face_metadata(
                    &first.metadata, &second.metadata, selected) !=
                MetadataSelectionError::kOk) {
                return MetadataStoreError::kEqualGenerationConflict;
            }
            *selected_index = 0;
            return MetadataStoreError::kOk;
        case GenerationOrder::kAmbiguous:
            return MetadataStoreError::kGenerationAmbiguous;
    }
    return MetadataStoreError::kGenerationAmbiguous;
}

}  // namespace

ActiveFaceMetadataStore::ActiveFaceMetadataStore(
    MetadataBlobBackend* backend)
    : backend_(backend) {}

MetadataStoreError ActiveFaceMetadataStore::load_candidates(
    MetadataCandidateSet* output) {
    if (output == nullptr) return MetadataStoreError::kNullOutput;
    *output = {};
    if (backend_ == nullptr) return MetadataStoreError::kNullInput;

    CopyState first{};
    CopyState second{};
    const MetadataStoreError read_error =
        inspect_copies(backend_, &first, &second);
    if (read_error != MetadataStoreError::kOk) return read_error;

    if (first.missing && second.missing) {
        output->state = MetadataLoadState::kEmpty;
        return MetadataStoreError::kOk;
    }
    if (!first.valid && !second.valid) {
        return MetadataStoreError::kInvalidRecord;
    }

    output->state = MetadataLoadState::kFound;
    if (first.valid && !second.valid) {
        output->count = 1U;
        output->copy_indices[0] = 0U;
        output->records[0] = first.metadata;
        return MetadataStoreError::kOk;
    }
    if (!first.valid && second.valid) {
        output->count = 1U;
        output->copy_indices[0] = 1U;
        output->records[0] = second.metadata;
        return MetadataStoreError::kOk;
    }

    switch (compare_metadata_generations(first.metadata.generation,
                                         second.metadata.generation)) {
        case GenerationOrder::kFirstNewer:
            output->count = 2U;
            output->copy_indices[0] = 0U;
            output->records[0] = first.metadata;
            output->copy_indices[1] = 1U;
            output->records[1] = second.metadata;
            return MetadataStoreError::kOk;
        case GenerationOrder::kSecondNewer:
            output->count = 2U;
            output->copy_indices[0] = 1U;
            output->records[0] = second.metadata;
            output->copy_indices[1] = 0U;
            output->records[1] = first.metadata;
            return MetadataStoreError::kOk;
        case GenerationOrder::kEqual: {
            ActiveFaceMetadata selected{};
            if (select_newest_active_face_metadata(
                    &first.metadata, &second.metadata, &selected) !=
                MetadataSelectionError::kOk) {
                *output = {};
                return MetadataStoreError::kEqualGenerationConflict;
            }
            output->count = 1U;
            output->copy_indices[0] = 0U;
            output->records[0] = selected;
            return MetadataStoreError::kOk;
        }
        case GenerationOrder::kAmbiguous:
            *output = {};
            return MetadataStoreError::kGenerationAmbiguous;
    }
    *output = {};
    return MetadataStoreError::kGenerationAmbiguous;
}

MetadataStoreError ActiveFaceMetadataStore::load(
    ActiveFaceMetadata* output,
    MetadataLoadResult* result) {
    if (output == nullptr || result == nullptr) {
        return MetadataStoreError::kNullOutput;
    }
    *output = {};
    *result = {};

    MetadataCandidateSet candidates{};
    const MetadataStoreError error = load_candidates(&candidates);
    if (error != MetadataStoreError::kOk) return error;

    if (candidates.state == MetadataLoadState::kEmpty) {
        result->state = MetadataLoadState::kEmpty;
        return MetadataStoreError::kOk;
    }
    if (candidates.count == 0U || candidates.count > 2U) {
        return MetadataStoreError::kInvalidRecord;
    }

    *output = candidates.records[0];
    result->state = MetadataLoadState::kFound;
    result->copy_index = candidates.copy_indices[0];
    return MetadataStoreError::kOk;
}

MetadataStoreError ActiveFaceMetadataStore::save(
    const ActiveFaceMetadata* metadata) {
    if (metadata == nullptr) return MetadataStoreError::kNullInput;
    if (backend_ == nullptr) return MetadataStoreError::kNullInput;

    uint8_t encoded[kMetadataRecordEncodedSize]{};
    if (encode_active_face_metadata(metadata, encoded, sizeof(encoded)) !=
        MetadataCodecError::kOk) {
        return MetadataStoreError::kInvalidRecord;
    }

    CopyState first{};
    CopyState second{};
    const MetadataStoreError read_error =
        inspect_copies(backend_, &first, &second);
    if (read_error != MetadataStoreError::kOk) return read_error;

    uint8_t target_index = 0;
    if (first.missing && second.missing) {
        if (metadata->generation != 0U) {
            return MetadataStoreError::kGenerationMismatch;
        }
        target_index = 0;
    } else {
        ActiveFaceMetadata current{};
        uint8_t current_index = 0;
        const MetadataStoreError selection =
            select_copies(first, second, &current, &current_index);
        if (selection != MetadataStoreError::kOk) return selection;
        if (metadata->generation != current.generation + 1U) {
            return MetadataStoreError::kGenerationMismatch;
        }
        target_index = static_cast<uint8_t>(1U - current_index);
    }

    if (backend_->write_blob(target_index, encoded, sizeof(encoded)) !=
        MetadataBackendResult::kOk) {
        return MetadataStoreError::kBackendWriteFailed;
    }
    if (backend_->commit() != MetadataBackendResult::kOk) {
        return MetadataStoreError::kCommitFailed;
    }

    uint8_t readback[kMetadataRecordEncodedSize]{};
    size_t readback_size = 0;
    if (backend_->read_blob(target_index, readback, sizeof(readback),
                            &readback_size) != MetadataBackendResult::kOk ||
        readback_size != sizeof(readback)) {
        return MetadataStoreError::kReadbackFailed;
    }

    ActiveFaceMetadata decoded{};
    if (decode_active_face_metadata(readback, readback_size, &decoded) !=
            MetadataCodecError::kOk ||
        decoded.generation != metadata->generation ||
        decoded.active_slot != metadata->active_slot ||
        decoded.design_id_length != metadata->design_id_length) {
        return MetadataStoreError::kReadbackFailed;
    }
    for (size_t i = 0; i < metadata->design_id_length; ++i) {
        if (decoded.design_id[i] != metadata->design_id[i]) {
            return MetadataStoreError::kReadbackFailed;
        }
    }
    for (size_t i = 0; i < kMetadataDigestSize; ++i) {
        if (decoded.package_sha256[i] != metadata->package_sha256[i]) {
            return MetadataStoreError::kReadbackFailed;
        }
    }
    return MetadataStoreError::kOk;
}

const char* metadata_store_error_name(MetadataStoreError error) {
    switch (error) {
        case MetadataStoreError::kOk: return "ok";
        case MetadataStoreError::kNullInput: return "null_input";
        case MetadataStoreError::kNullOutput: return "null_output";
        case MetadataStoreError::kBackendReadFailed: return "backend_read_failed";
        case MetadataStoreError::kBackendWriteFailed: return "backend_write_failed";
        case MetadataStoreError::kCommitFailed: return "commit_failed";
        case MetadataStoreError::kReadbackFailed: return "readback_failed";
        case MetadataStoreError::kNoValidRecord: return "no_valid_record";
        case MetadataStoreError::kGenerationMismatch: return "generation_mismatch";
        case MetadataStoreError::kGenerationAmbiguous: return "generation_ambiguous";
        case MetadataStoreError::kEqualGenerationConflict: return "equal_generation_conflict";
        case MetadataStoreError::kInvalidRecord: return "invalid_record";
    }
    return "unknown";
}

}  // namespace watch::storage
