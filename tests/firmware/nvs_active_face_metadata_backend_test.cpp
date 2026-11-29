#include "nvs_active_face_metadata_backend.h"
#include "active_face_metadata_store.h"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace {

constexpr size_t kFakeBlobCapacity = 400;

struct FakeBlob {
    bool exists = false;
    size_t size = 0;
    std::array<uint8_t, kFakeBlobCapacity> bytes{};
};

FakeBlob g_persisted[2];
FakeBlob g_pending[2];
bool g_fail_get = false;
bool g_fail_set = false;
bool g_fail_commit = false;

int key_index(const char* key) {
    if (key == nullptr) return -1;
    if (std::strcmp(key, "face0") == 0) return 0;
    if (std::strcmp(key, "face1") == 0) return 1;
    return -1;
}

void reset_fake_nvs() {
    for (FakeBlob& blob : g_persisted) blob = {};
    for (FakeBlob& blob : g_pending) blob = {};
    g_fail_get = false;
    g_fail_set = false;
    g_fail_commit = false;
}

void seed_persisted(int index, const uint8_t* bytes, size_t size) {
    assert(index >= 0 && index < 2);
    assert(size <= kFakeBlobCapacity);
    g_persisted[index] = {};
    g_persisted[index].exists = true;
    g_persisted[index].size = size;
    if (size != 0U) {
        std::memcpy(g_persisted[index].bytes.data(), bytes, size);
    }
}

watch::storage::ActiveFaceMetadata make_metadata(
    uint32_t generation,
    uint8_t slot,
    const char* design_id,
    uint8_t digest_seed) {
    watch::storage::ActiveFaceMetadata metadata{};
    metadata.generation = generation;
    metadata.active_slot = slot;
    metadata.design_id_length =
        static_cast<uint16_t>(std::strlen(design_id));
    std::memcpy(metadata.design_id, design_id,
                metadata.design_id_length);
    for (size_t i = 0; i < watch::storage::kMetadataDigestSize; ++i) {
        metadata.package_sha256[i] =
            static_cast<uint8_t>(digest_seed + i);
    }
    return metadata;
}

}  // namespace

extern "C" esp_err_t nvs_get_blob(nvs_handle_t,
                                   const char* key,
                                   void* out_value,
                                   size_t* length) {
    if (g_fail_get) return ESP_FAIL;
    if (length == nullptr) return ESP_FAIL;
    const int index = key_index(key);
    if (index < 0) return ESP_FAIL;

    const FakeBlob& blob = g_persisted[index];
    if (!blob.exists) return ESP_ERR_NVS_NOT_FOUND;

    if (out_value == nullptr) {
        *length = blob.size;
        return ESP_OK;
    }
    if (*length < blob.size) {
        *length = blob.size;
        return ESP_ERR_NVS_INVALID_LENGTH;
    }
    if (blob.size != 0U) {
        std::memcpy(out_value, blob.bytes.data(), blob.size);
    }
    *length = blob.size;
    return ESP_OK;
}

extern "C" esp_err_t nvs_set_blob(nvs_handle_t,
                                   const char* key,
                                   const void* value,
                                   size_t length) {
    const int index = key_index(key);
    if (index < 0 || value == nullptr || length > kFakeBlobCapacity) {
        return ESP_FAIL;
    }

    g_pending[index] = {};
    g_pending[index].exists = true;
    g_pending[index].size = length;
    if (length != 0U) {
        std::memcpy(g_pending[index].bytes.data(), value, length);
    }
    // Simulate an error after the backend may already have staged data.
    return g_fail_set ? ESP_FAIL : ESP_OK;
}

extern "C" esp_err_t nvs_commit(nvs_handle_t) {
    // Simulate uncertain persistence on failure: data may have reached flash
    // even though commit reports an error.
    for (int i = 0; i < 2; ++i) {
        if (g_pending[i].exists) {
            g_persisted[i] = g_pending[i];
            g_pending[i] = {};
        }
    }
    return g_fail_commit ? ESP_FAIL : ESP_OK;
}

using watch::storage::MetadataBackendResult;
using watch::storage::NvsActiveFaceMetadataBackend;

int main() {
    reset_fake_nvs();
    NvsActiveFaceMetadataBackend backend(1);

    uint8_t output[watch::storage::kMetadataRecordEncodedSize]{};
    size_t actual_size = 99;

    assert(backend.read_blob(0, output, sizeof(output), &actual_size) ==
           MetadataBackendResult::kNotFound);
    assert(actual_size == 0U);
    assert(backend.read_blob(2, output, sizeof(output), &actual_size) ==
           MetadataBackendResult::kError);
    assert(backend.read_blob(0, output, sizeof(output), nullptr) ==
           MetadataBackendResult::kError);

    std::array<uint8_t, watch::storage::kMetadataRecordEncodedSize> record{};
    for (size_t i = 0; i < record.size(); ++i) {
        record[i] = static_cast<uint8_t>(i & 0xffU);
    }

    assert(backend.write_blob(0, record.data(), record.size()) ==
           MetadataBackendResult::kOk);
    // The backend's commit method is the explicit persistence boundary.
    assert(backend.commit() == MetadataBackendResult::kOk);

    assert(backend.read_blob(0, output, sizeof(output), &actual_size) ==
           MetadataBackendResult::kOk);
    assert(actual_size == record.size());
    assert(std::memcmp(output, record.data(), record.size()) == 0);

    // The second key is independent of the first key.
    assert(backend.write_blob(1, record.data(), record.size()) ==
           MetadataBackendResult::kOk);
    assert(backend.commit() == MetadataBackendResult::kOk);
    assert(g_persisted[0].exists && g_persisted[1].exists);

    // Oversized values report their size without touching the caller buffer.
    std::array<uint8_t, kFakeBlobCapacity> oversized{};
    oversized.fill(0x5aU);
    seed_persisted(1, oversized.data(), oversized.size());
    output[0] = 0xa5U;
    assert(backend.read_blob(1, output, sizeof(output), &actual_size) ==
           MetadataBackendResult::kOk);
    assert(actual_size == oversized.size());
    assert(output[0] == 0xa5U);

    // Read errors are distinct from missing keys and do not poison the handle.
    g_fail_get = true;
    assert(backend.read_blob(0, output, sizeof(output), &actual_size) ==
           MetadataBackendResult::kError);
    assert(backend.is_usable());
    g_fail_get = false;

    // A failed write poisons this adapter instance until the handle is reopened.
    g_fail_set = true;
    assert(backend.write_blob(0, record.data(), record.size()) ==
           MetadataBackendResult::kError);
    assert(!backend.is_usable());
    assert(backend.read_blob(0, output, sizeof(output), &actual_size) ==
           MetadataBackendResult::kError);
    g_fail_set = false;

    // A failed commit may nevertheless have persisted the new value. Reopening
    // with a fresh adapter allows recovery to inspect what actually survived.
    reset_fake_nvs();
    NvsActiveFaceMetadataBackend commit_backend(2);
    assert(commit_backend.write_blob(0, record.data(), record.size()) ==
           MetadataBackendResult::kOk);
    g_fail_commit = true;
    assert(commit_backend.commit() == MetadataBackendResult::kError);
    assert(!commit_backend.is_usable());

    NvsActiveFaceMetadataBackend reopened_backend(3);
    assert(reopened_backend.read_blob(0, output, sizeof(output), &actual_size) ==
           MetadataBackendResult::kOk);
    assert(actual_size == record.size());
    assert(std::memcmp(output, record.data(), record.size()) == 0);

    // The adapter only accepts the canonical fixed-size metadata record.
    assert(reopened_backend.write_blob(0, record.data(), record.size() - 1U) ==
           MetadataBackendResult::kError);
    assert(reopened_backend.is_usable());

    // Exercise the real portable store state machine through the NVS adapter.
    reset_fake_nvs();
    NvsActiveFaceMetadataBackend integrated_backend(4);
    watch::storage::ActiveFaceMetadataStore integrated_store(
        &integrated_backend);

    const watch::storage::ActiveFaceMetadata first =
        make_metadata(0U, 0U, "classic", 0x10U);
    const watch::storage::ActiveFaceMetadata second =
        make_metadata(1U, 1U, "night", 0x40U);
    assert(integrated_store.save(&first) ==
           watch::storage::MetadataStoreError::kOk);
    assert(integrated_store.save(&second) ==
           watch::storage::MetadataStoreError::kOk);

    watch::storage::ActiveFaceMetadata selected{};
    watch::storage::MetadataLoadResult load_result{};
    assert(integrated_store.load(&selected, &load_result) ==
           watch::storage::MetadataStoreError::kOk);
    assert(load_result.state == watch::storage::MetadataLoadState::kFound);
    assert(load_result.copy_index == 1U);
    assert(selected.generation == 1U);
    assert(std::strcmp(selected.design_id, "night") == 0);

    // A corrupt newest record must fall back to the older valid copy.
    const uint8_t corrupt_record[] = {0x00U, 0x01U, 0x02U};
    seed_persisted(1, corrupt_record, sizeof(corrupt_record));
    assert(integrated_store.load(&selected, &load_result) ==
           watch::storage::MetadataStoreError::kOk);
    assert(load_result.copy_index == 0U);
    assert(selected.generation == 0U);
    assert(std::strcmp(selected.design_id, "classic") == 0);

    // If commit reports an error, do not trust this handle. Reopen and let
    // the normal two-copy selector decide whether the new generation exists.
    g_fail_commit = true;
    assert(integrated_store.save(&second) ==
           watch::storage::MetadataStoreError::kCommitFailed);
    assert(!integrated_backend.is_usable());

    NvsActiveFaceMetadataBackend recovered_backend(5);
    watch::storage::ActiveFaceMetadataStore recovered_store(
        &recovered_backend);
    assert(recovered_store.load(&selected, &load_result) ==
           watch::storage::MetadataStoreError::kOk);
    assert(load_result.copy_index == 1U);
    assert(selected.generation == 1U);
    assert(std::strcmp(selected.design_id, "night") == 0);

    return 0;
}
