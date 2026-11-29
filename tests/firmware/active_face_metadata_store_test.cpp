#include "active_face_metadata_store.h"

#include <cassert>
#include <cstdint>
#include <cstring>
#include <iostream>

using namespace watch::storage;

namespace {
class FakeBackend final : public MetadataBlobBackend {
public:
    uint8_t blobs[2][kMetadataRecordEncodedSize]{};
    size_t lengths[2]{};
    bool exists[2]{};
    MetadataBackendResult read_failure = MetadataBackendResult::kOk;
    MetadataBackendResult write_failure = MetadataBackendResult::kOk;
    MetadataBackendResult commit_failure = MetadataBackendResult::kOk;
    bool corrupt_readback = false;
    uint8_t pending_blob[kMetadataRecordEncodedSize]{};
    size_t pending_length = 0;
    uint8_t pending_index = 0;
    bool pending = false;
    uint8_t writes[8]{};
    size_t write_count = 0;

    MetadataBackendResult read_blob(uint8_t index, uint8_t* output,
                                    size_t capacity, size_t* actual_size) override {
        if (read_failure != MetadataBackendResult::kOk) return read_failure;
        if (index > 1 || output == nullptr || actual_size == nullptr)
            return MetadataBackendResult::kError;
        if (!exists[index]) return MetadataBackendResult::kNotFound;
        *actual_size = lengths[index];
        if (lengths[index] > capacity) return MetadataBackendResult::kOk;
        std::memcpy(output, blobs[index], lengths[index]);
        if (corrupt_readback && write_count > 0 && index == writes[write_count - 1])
            output[280] ^= 0x01;
        return MetadataBackendResult::kOk;
    }

    MetadataBackendResult write_blob(uint8_t index, const uint8_t* data,
                                     size_t length) override {
        if (write_failure != MetadataBackendResult::kOk) return write_failure;
        if (index > 1 || data == nullptr || length > sizeof(blobs[index]))
            return MetadataBackendResult::kError;
        std::memcpy(pending_blob, data, length);
        pending_length = length;
        pending_index = index;
        pending = true;
        if (write_count < sizeof(writes)) writes[write_count++] = index;
        return MetadataBackendResult::kOk;
    }

    MetadataBackendResult commit() override {
        if (commit_failure != MetadataBackendResult::kOk)
            return commit_failure;
        if (pending) {
            std::memcpy(blobs[pending_index], pending_blob, pending_length);
            lengths[pending_index] = pending_length;
            exists[pending_index] = true;
            pending = false;
        }
        return MetadataBackendResult::kOk;
    }

    void put(uint8_t index, const ActiveFaceMetadata& metadata) {
        assert(encode_active_face_metadata(&metadata, blobs[index],
                                           sizeof(blobs[index])) ==
               MetadataCodecError::kOk);
        lengths[index] = sizeof(blobs[index]);
        exists[index] = true;
    }
};

ActiveFaceMetadata make_record(uint32_t generation, uint8_t slot,
                               const char* id) {
    ActiveFaceMetadata value{};
    value.generation = generation;
    value.active_slot = slot;
    value.design_id_length = static_cast<uint16_t>(std::strlen(id));
    std::memcpy(value.design_id, id, value.design_id_length + 1U);
    for (size_t i = 0; i < kMetadataDigestSize; ++i)
        value.package_sha256[i] = static_cast<uint8_t>(i + generation);
    return value;
}

void test_empty_and_initial_save() {
    FakeBackend backend;
    ActiveFaceMetadataStore store(&backend);
    ActiveFaceMetadata loaded{};
    MetadataLoadResult result{};
    assert(store.load(&loaded, &result) == MetadataStoreError::kOk);
    assert(result.state == MetadataLoadState::kEmpty);

    auto initial = make_record(0, 0, "face-a");
    assert(store.save(&initial) == MetadataStoreError::kOk);
    assert(backend.exists[0] && !backend.exists[1]);
    assert(store.load(&loaded, &result) == MetadataStoreError::kOk);
    assert(result.state == MetadataLoadState::kFound);
    assert(result.copy_index == 0 && loaded.generation == 0);
}

void test_alternating_write_preserves_previous_copy() {
    FakeBackend backend;
    backend.put(0, make_record(4, 0, "face-a"));
    ActiveFaceMetadataStore store(&backend);
    auto next = make_record(5, 1, "face-b");
    assert(store.save(&next) == MetadataStoreError::kOk);
    assert(backend.exists[0] && backend.exists[1]);
    assert(backend.writes[0] == 1);
    ActiveFaceMetadata loaded{};
    MetadataLoadResult result{};
    assert(store.load(&loaded, &result) == MetadataStoreError::kOk);
    assert(result.copy_index == 1 && loaded.generation == 5);
}

void test_rejects_bad_generations_and_corrupt_pair() {
    FakeBackend backend;
    backend.put(0, make_record(10, 0, "face-a"));
    ActiveFaceMetadataStore store(&backend);
    auto skipped = make_record(12, 1, "face-b");
    assert(store.save(&skipped) == MetadataStoreError::kGenerationMismatch);
    backend.blobs[0][280] ^= 1;
    ActiveFaceMetadata loaded{};
    MetadataLoadResult result{};
    assert(store.load(&loaded, &result) == MetadataStoreError::kInvalidRecord);
    assert(loaded.design_id[0] == '\0');
}

void test_uses_one_valid_copy_and_overwrites_invalid_copy() {
    FakeBackend backend;
    backend.put(0, make_record(7, 0, "face-a"));
    backend.exists[1] = true;
    backend.lengths[1] = kMetadataRecordEncodedSize;
    backend.blobs[1][0] = 'X';
    ActiveFaceMetadataStore store(&backend);
    auto next = make_record(8, 1, "face-b");
    assert(store.save(&next) == MetadataStoreError::kOk);
    assert(backend.writes[0] == 1);
}

void test_wrong_sized_copy_is_replaced_when_other_copy_is_valid() {
    FakeBackend backend;
    backend.put(0, make_record(3, 0, "face-a"));
    backend.exists[1] = true;
    backend.lengths[1] = 12;
    ActiveFaceMetadataStore store(&backend);
    auto next = make_record(4, 1, "face-b");
    assert(store.save(&next) == MetadataStoreError::kOk);
    assert(backend.writes[0] == 1);
    ActiveFaceMetadata loaded{};
    MetadataLoadResult result{};
    assert(store.load(&loaded, &result) == MetadataStoreError::kOk);
    assert(result.copy_index == 1 && loaded.generation == 4);
}

void test_oversized_copy_is_replaced_when_other_copy_is_valid() {
    FakeBackend backend;
    backend.put(0, make_record(11, 0, "face-a"));
    backend.exists[1] = true;
    backend.lengths[1] = kMetadataRecordEncodedSize + 16;
    ActiveFaceMetadataStore store(&backend);
    auto next = make_record(12, 1, "face-b");
    assert(store.save(&next) == MetadataStoreError::kOk);
    assert(backend.writes[0] == 1);
}

void test_backend_failures_and_readback_failure() {
    FakeBackend backend;
    ActiveFaceMetadataStore store(&backend);
    auto initial = make_record(0, 0, "face-a");
    backend.write_failure = MetadataBackendResult::kError;
    assert(store.save(&initial) == MetadataStoreError::kBackendWriteFailed);
    backend.write_failure = MetadataBackendResult::kOk;
    backend.commit_failure = MetadataBackendResult::kError;
    assert(store.save(&initial) == MetadataStoreError::kCommitFailed);
    backend.commit_failure = MetadataBackendResult::kOk;
    backend.corrupt_readback = true;
    assert(store.save(&initial) == MetadataStoreError::kReadbackFailed);
}

void test_read_failure_is_not_treated_as_empty() {
    FakeBackend backend;
    backend.read_failure = MetadataBackendResult::kError;
    ActiveFaceMetadataStore store(&backend);
    ActiveFaceMetadata loaded{};
    MetadataLoadResult result{};
    assert(store.load(&loaded, &result) == MetadataStoreError::kBackendReadFailed);
    auto initial = make_record(0, 0, "face-a");
    assert(store.save(&initial) == MetadataStoreError::kBackendReadFailed);
}

void test_load_candidates_orders_newest_first() {
    FakeBackend backend;
    backend.put(0, make_record(20U, 0U, "older"));
    backend.put(1, make_record(21U, 1U, "newer"));
    ActiveFaceMetadataStore store(&backend);
    MetadataCandidateSet candidates{};
    assert(store.load_candidates(&candidates) == MetadataStoreError::kOk);
    assert(candidates.state == MetadataLoadState::kFound);
    assert(candidates.count == 2U);
    assert(candidates.copy_indices[0] == 1U);
    assert(candidates.records[0].generation == 21U);
    assert(std::strcmp(candidates.records[0].design_id, "newer") == 0);
    assert(candidates.copy_indices[1] == 0U);
    assert(candidates.records[1].generation == 20U);
}

void test_load_candidates_collapses_identical_generation() {
    FakeBackend backend;
    const ActiveFaceMetadata same = make_record(9U, 0U, "same");
    backend.put(0, same);
    backend.put(1, same);
    ActiveFaceMetadataStore store(&backend);
    MetadataCandidateSet candidates{};
    assert(store.load_candidates(&candidates) == MetadataStoreError::kOk);
    assert(candidates.count == 1U);
    assert(candidates.records[0].generation == 9U);
}

void test_load_candidates_rejects_conflict_and_ambiguous_order() {
    FakeBackend backend;
    backend.put(0, make_record(9U, 0U, "first"));
    backend.put(1, make_record(9U, 1U, "other"));
    ActiveFaceMetadataStore store(&backend);
    MetadataCandidateSet candidates{};
    assert(store.load_candidates(&candidates) ==
           MetadataStoreError::kEqualGenerationConflict);
    assert(candidates.count == 0U);

    backend.put(0, make_record(0U, 0U, "zero"));
    backend.put(1, make_record(0x80000000U, 1U, "half-range"));
    assert(store.load_candidates(&candidates) ==
           MetadataStoreError::kGenerationAmbiguous);
    assert(candidates.count == 0U);
}

void test_generation_wrap() {
    FakeBackend backend;
    backend.put(0, make_record(0xffffffffU, 0, "face-a"));
    ActiveFaceMetadataStore store(&backend);
    auto wrapped = make_record(0, 1, "face-b");
    assert(store.save(&wrapped) == MetadataStoreError::kOk);
}

}  // namespace

int main() {
    test_empty_and_initial_save();
    test_alternating_write_preserves_previous_copy();
    test_rejects_bad_generations_and_corrupt_pair();
    test_uses_one_valid_copy_and_overwrites_invalid_copy();
    test_wrong_sized_copy_is_replaced_when_other_copy_is_valid();
    test_oversized_copy_is_replaced_when_other_copy_is_valid();
    test_backend_failures_and_readback_failure();
    test_read_failure_is_not_treated_as_empty();
    test_generation_wrap();
    test_load_candidates_orders_newest_first();
    test_load_candidates_collapses_identical_generation();
    test_load_candidates_rejects_conflict_and_ambiguous_order();
    std::cout << "active face metadata store tests passed\n";
    return 0;
}
