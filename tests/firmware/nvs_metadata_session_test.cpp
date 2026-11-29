#include "nvs_metadata_session.h"
#include "nvs_flash.h"

#include <array>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace {

constexpr size_t kBlobCapacity = 400;

struct Blob {
    bool exists = false;
    size_t size = 0;
    std::array<uint8_t, kBlobCapacity> bytes{};
};

Blob g_persisted[2];
Blob g_pending[2];
esp_err_t g_init_result = ESP_OK;
esp_err_t g_open_result = ESP_OK;
bool g_commit_failure_persists = true;
bool g_fail_commit = false;
unsigned g_init_calls = 0;
unsigned g_open_calls = 0;
unsigned g_close_calls = 0;
unsigned g_erase_calls = 0;

void reset_fake() {
    for (Blob& blob : g_persisted) blob = {};
    for (Blob& blob : g_pending) blob = {};
    g_init_result = ESP_OK;
    g_open_result = ESP_OK;
    g_commit_failure_persists = true;
    g_fail_commit = false;
    g_init_calls = 0;
    g_open_calls = 0;
    g_close_calls = 0;
    g_erase_calls = 0;
}

int key_index(const char* key) {
    if (key == nullptr) return -1;
    if (std::strcmp(key, "face0") == 0) return 0;
    if (std::strcmp(key, "face1") == 0) return 1;
    return -1;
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
    std::memcpy(metadata.design_id, design_id, metadata.design_id_length);
    for (size_t i = 0; i < watch::storage::kMetadataDigestSize; ++i) {
        metadata.package_sha256[i] =
            static_cast<uint8_t>(digest_seed + i);
    }
    return metadata;
}

}  // namespace

extern "C" esp_err_t nvs_flash_init(void) {
    ++g_init_calls;
    return g_init_result;
}

extern "C" esp_err_t nvs_flash_erase(void) {
    ++g_erase_calls;
    return ESP_OK;
}

extern "C" esp_err_t nvs_open(const char* name,
                               nvs_open_mode_t,
                               nvs_handle_t* out_handle) {
    ++g_open_calls;
    if (name == nullptr || out_handle == nullptr ||
        std::strcmp(name, "watch_face") != 0 ||
        g_open_result != ESP_OK) {
        return g_open_result == ESP_OK ? ESP_FAIL : g_open_result;
    }
    *out_handle = 7U;
    return ESP_OK;
}

extern "C" void nvs_close(nvs_handle_t) {
    ++g_close_calls;
}

extern "C" esp_err_t nvs_get_blob(nvs_handle_t,
                                   const char* key,
                                   void* output,
                                   size_t* length) {
    if (length == nullptr) return ESP_FAIL;
    const int index = key_index(key);
    if (index < 0) return ESP_FAIL;
    const Blob& blob = g_persisted[index];
    if (!blob.exists) return ESP_ERR_NVS_NOT_FOUND;
    if (output == nullptr) {
        *length = blob.size;
        return ESP_OK;
    }
    if (*length < blob.size) {
        *length = blob.size;
        return ESP_ERR_NVS_INVALID_LENGTH;
    }
    if (blob.size != 0U) std::memcpy(output, blob.bytes.data(), blob.size);
    *length = blob.size;
    return ESP_OK;
}

extern "C" esp_err_t nvs_set_blob(nvs_handle_t,
                                   const char* key,
                                   const void* value,
                                   size_t length) {
    const int index = key_index(key);
    if (index < 0 || value == nullptr || length > kBlobCapacity) {
        return ESP_FAIL;
    }
    g_pending[index] = {};
    g_pending[index].exists = true;
    g_pending[index].size = length;
    std::memcpy(g_pending[index].bytes.data(), value, length);
    return ESP_OK;
}

extern "C" esp_err_t nvs_commit(nvs_handle_t) {
    if (!g_fail_commit || g_commit_failure_persists) {
        for (int i = 0; i < 2; ++i) {
            if (g_pending[i].exists) {
                g_persisted[i] = g_pending[i];
                g_pending[i] = {};
            }
        }
    }
    return g_fail_commit ? ESP_FAIL : ESP_OK;
}

using watch::storage::ActiveFaceMetadata;
using watch::storage::MetadataLoadResult;
using watch::storage::MetadataLoadState;
using watch::storage::MetadataStoreError;
using watch::storage::NvsMetadataSession;
using watch::storage::NvsMetadataSessionError;

int main() {
    reset_fake();

    // NVS migration/space errors are surfaced. The session never erases flash.
    {
        NvsMetadataSession session;
        g_init_result = ESP_ERR_NVS_NO_FREE_PAGES;
        assert(session.begin() == NvsMetadataSessionError::kRecoveryRequired);
        assert(!session.is_open());
        assert(g_init_calls == 1U);
        assert(g_erase_calls == 0U);
    }

    reset_fake();
    {
        NvsMetadataSession session;
        g_init_result = ESP_ERR_NVS_NEW_VERSION_FOUND;
        assert(session.begin() == NvsMetadataSessionError::kRecoveryRequired);
        assert(!session.is_open());
        assert(g_init_calls == 1U);
        assert(g_erase_calls == 0U);
    }

    reset_fake();

    // An open failure can be retried without re-running global NVS init.
    {
        NvsMetadataSession session;
        g_open_result = ESP_FAIL;
        assert(session.begin() == NvsMetadataSessionError::kOpenFailed);
        assert(!session.is_open());
        assert(g_init_calls == 1U);
        g_open_result = ESP_OK;
        assert(session.begin() == NvsMetadataSessionError::kOk);
        assert(session.is_open());
        assert(g_init_calls == 1U);
        assert(g_open_calls == 2U);
        assert(session.begin() == NvsMetadataSessionError::kAlreadyStarted);

        ActiveFaceMetadata selected{};
        MetadataLoadResult load_result{};
        MetadataStoreError store_error{};
        assert(session.load(&selected, &load_result, &store_error) ==
               NvsMetadataSessionError::kOk);
        assert(store_error == MetadataStoreError::kOk);
        assert(load_result.state == MetadataLoadState::kEmpty);

        const ActiveFaceMetadata first =
            make_metadata(0U, 0U, "classic", 0x10U);
        const ActiveFaceMetadata second =
            make_metadata(1U, 1U, "night", 0x30U);
        assert(session.save(&first, &store_error) ==
               NvsMetadataSessionError::kOk);
        assert(store_error == MetadataStoreError::kOk);
        assert(session.save(&second, &store_error) ==
               NvsMetadataSessionError::kOk);

        watch::storage::MetadataCandidateSet candidates{};
        assert(session.load_candidates(&candidates, &store_error) ==
               NvsMetadataSessionError::kOk);
        assert(store_error == MetadataStoreError::kOk);
        assert(candidates.count == 2U);
        assert(candidates.records[0].generation == 1U);
        assert(candidates.records[1].generation == 0U);

        assert(session.load(&selected, &load_result, &store_error) ==
               NvsMetadataSessionError::kOk);
        assert(selected.generation == 1U);
        assert(std::strcmp(selected.design_id, "night") == 0);

        // Commit failure may still persist. Session closes and reopens the
        // handle before returning, then a fresh load determines actual state.
        const ActiveFaceMetadata third =
            make_metadata(2U, 0U, "sport", 0x50U);
        g_fail_commit = true;
        assert(session.save(&third, &store_error) ==
               NvsMetadataSessionError::kStoreFailed);
        assert(store_error == MetadataStoreError::kCommitFailed);
        assert(session.is_open());
        assert(g_close_calls == 1U);
        assert(g_open_calls == 3U);

        g_fail_commit = false;
        assert(session.load(&selected, &load_result, &store_error) ==
               NvsMetadataSessionError::kOk);
        assert(selected.generation == 2U);
        assert(std::strcmp(selected.design_id, "sport") == 0);

        session.end();
        assert(!session.is_open());
        assert(g_close_calls == 2U);
    }

    // A failed global init is not silently retried by the same object.
    reset_fake();
    {
        NvsMetadataSession session;
        g_init_result = ESP_FAIL;
        assert(session.begin() == NvsMetadataSessionError::kInitFailed);
        assert(session.begin() == NvsMetadataSessionError::kInitFailed);
        assert(g_init_calls == 1U);
        assert(g_open_calls == 0U);
    }

    return 0;
}
