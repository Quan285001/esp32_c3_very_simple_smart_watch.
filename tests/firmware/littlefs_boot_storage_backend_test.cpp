#include "littlefs_boot_storage_backend.h"
#include "active_face_metadata.h"
#include "esp_littlefs.h"
#include "nvs_flash.h"

#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <sys/stat.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
using namespace watch::storage;
constexpr size_t kBlobCapacity = 400;
struct Blob {
    bool exists = false;
    size_t size = 0;
    std::array<uint8_t, kBlobCapacity> bytes{};
};
Blob g_blobs[2];
Blob g_pending[2];
bool g_mounted = false;
bool g_external_mount = false;
esp_err_t g_register_result = ESP_OK;
bool g_format_requested = false;
unsigned g_register_calls = 0;

int key_index(const char* key) {
    if (key == nullptr) return -1;
    if (std::strcmp(key, "face0") == 0) return 0;
    if (std::strcmp(key, "face1") == 0) return 1;
    return -1;
}
void reset_fake_nvs() {
    for (auto& blob : g_blobs) blob = {};
    for (auto& blob : g_pending) blob = {};
}
ActiveFaceMetadata make_metadata(uint32_t generation, uint8_t slot,
                                 const char* id, uint8_t digest_seed) {
    ActiveFaceMetadata value{};
    value.generation = generation;
    value.active_slot = slot;
    value.design_id_length = static_cast<uint16_t>(std::strlen(id));
    std::memcpy(value.design_id, id, value.design_id_length);
    for (size_t i = 0; i < kMetadataDigestSize; ++i) {
        value.package_sha256[i] = static_cast<uint8_t>(digest_seed + i);
    }
    return value;
}
void write_file(const std::string& path, const char* value) {
    std::ofstream out(path, std::ios::binary);
    out << value;
    assert(out.good());
}
bool validate_file(const char* path, const ActiveFaceMetadata& metadata,
                   void* context) {
    const char* expected = static_cast<const char*>(context);
    if (path == nullptr || expected == nullptr ||
        std::strcmp(metadata.design_id, "watch-face") != 0) return false;
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::string actual((std::istreambuf_iterator<char>(in)),
                       std::istreambuf_iterator<char>());
    return actual == expected;
}
struct TempDirectory {
    char path[64]{};
    TempDirectory() {
        std::strcpy(path, "/tmp/watch-boot-backend-XXXXXX");
        assert(mkdtemp(path) != nullptr);
    }
    ~TempDirectory() {
        (void)unlink((std::string(path) + "/A.wfs").c_str());
        (void)unlink((std::string(path) + "/B.wfs").c_str());
        (void)rmdir(path);
    }
};
}  // namespace

extern "C" esp_err_t nvs_flash_init(void) { return ESP_OK; }
extern "C" esp_err_t nvs_flash_erase(void) { return ESP_OK; }
extern "C" esp_err_t nvs_open(const char* name, nvs_open_mode_t,
                              nvs_handle_t* handle) {
    if (name == nullptr || handle == nullptr ||
        std::strcmp(name, "watch_face") != 0) return ESP_FAIL;
    *handle = 1U;
    return ESP_OK;
}
extern "C" void nvs_close(nvs_handle_t) {}
extern "C" esp_err_t nvs_get_blob(nvs_handle_t, const char* key,
                                  void* output, size_t* length) {
    if (length == nullptr) return ESP_FAIL;
    const int index = key_index(key);
    if (index < 0) return ESP_FAIL;
    const Blob& blob = g_blobs[index];
    if (!blob.exists) return ESP_ERR_NVS_NOT_FOUND;
    if (output == nullptr) { *length = blob.size; return ESP_OK; }
    if (*length < blob.size) { *length = blob.size; return ESP_ERR_NVS_INVALID_LENGTH; }
    if (blob.size != 0U) std::memcpy(output, blob.bytes.data(), blob.size);
    *length = blob.size;
    return ESP_OK;
}
extern "C" esp_err_t nvs_set_blob(nvs_handle_t, const char* key,
                                  const void* data, size_t length) {
    const int index = key_index(key);
    if (index < 0 || data == nullptr || length > kBlobCapacity) return ESP_FAIL;
    g_pending[index] = {};
    g_pending[index].exists = true;
    g_pending[index].size = length;
    std::memcpy(g_pending[index].bytes.data(), data, length);
    return ESP_OK;
}
extern "C" esp_err_t nvs_commit(nvs_handle_t) {
    for (size_t i = 0; i < 2; ++i) {
        if (g_pending[i].exists) {
            g_blobs[i] = g_pending[i];
            g_pending[i] = {};
        }
    }
    return ESP_OK;
}
extern "C" esp_err_t esp_vfs_littlefs_register(
    const esp_vfs_littlefs_conf_t* config) {
    ++g_register_calls;
    if (config == nullptr) return ESP_ERR_INVALID_ARG;
    g_format_requested = config->format_if_mount_failed;
    if (g_register_result == ESP_OK) g_mounted = true;
    return g_register_result;
}
extern "C" esp_err_t esp_vfs_littlefs_unregister(const char*) {
    g_mounted = false;
    return ESP_OK;
}
extern "C" bool esp_littlefs_mounted(const char*) {
    return g_mounted || g_external_mount;
}
extern "C" esp_err_t esp_littlefs_info(const char*, size_t*, size_t*) {
    return ESP_OK;
}

int main() {
    using namespace watch::storage;
    reset_fake_nvs();
    TempDirectory temp;
    char expected_content[] = "valid";
    NvsMetadataSession session;
    assert(session.begin() == NvsMetadataSessionError::kOk);

    // Empty NVS is reported as empty, and invalid backend configuration
    // cannot mount or inspect a path.
    LittleFsBootStorageBackend invalid(
        &session, "faces", "relative", validate_file, expected_content);
    assert(!invalid.is_configured());
    assert(!invalid.mount_filesystem_without_format());

    LittleFsBootStorageBackend backend(
        &session, "faces", temp.path, validate_file, expected_content);
    assert(backend.is_configured());
    assert(backend.load_active_metadata_candidates(nullptr) ==
           BootMetadataStatus::kInvalid);
    assert(backend.mount_filesystem_without_format());
    assert(!g_format_requested);
    BootMetadataCandidates empty_candidates{};
    assert(backend.load_active_metadata_candidates(&empty_candidates) ==
           BootMetadataStatus::kEmpty);

    // Install generation zero in slot A and validate the exact file path.
    MetadataStoreError store_error{};
    const ActiveFaceMetadata first =
        make_metadata(0U, 0U, "watch-face", 0x20U);
    assert(session.save(&first, &store_error) == NvsMetadataSessionError::kOk);
    write_file(std::string(temp.path) + "/A.wfs", "valid");
    BootFaceSelection selection{};
    assert(select_boot_face(&backend, &selection) ==
           BootSelectionReason::kCustomFaceReady);
    assert(selection.source == BootFaceSource::kCustomSlotA);
    assert(selection.generation == 0U);

    // A missing slot and a non-regular path both fail closed.
    assert(unlink((std::string(temp.path) + "/A.wfs").c_str()) == 0);
    assert(select_boot_face(&backend, &selection) ==
           BootSelectionReason::kFaceFileMissing);
    assert(selection.source == BootFaceSource::kBuiltInFallback);
    assert(mkdir((std::string(temp.path) + "/A.wfs").c_str(), 0700) == 0);
    assert(select_boot_face(&backend, &selection) ==
           BootSelectionReason::kFaceFileInvalid);
    assert(rmdir((std::string(temp.path) + "/A.wfs").c_str()) == 0);

    // Two generations are returned newest-first; a corrupt newest package
    // falls back to the older valid slot.
    const ActiveFaceMetadata second =
        make_metadata(1U, 1U, "watch-face", 0x40U);
    assert(session.save(&second, &store_error) == NvsMetadataSessionError::kOk);
    write_file(std::string(temp.path) + "/A.wfs", "valid");
    write_file(std::string(temp.path) + "/B.wfs", "corrupt");
    BootMetadataCandidates candidates{};
    assert(backend.load_active_metadata_candidates(&candidates) ==
           BootMetadataStatus::kFound);
    assert(candidates.count == 2U);
    assert(candidates.records[0].generation == 1U);
    assert(candidates.records[1].generation == 0U);
    assert(select_boot_face(&backend, &selection) ==
           BootSelectionReason::kPreviousGenerationReady);
    assert(selection.source == BootFaceSource::kCustomSlotA);
    assert(selection.generation == 0U);

    assert(unmount_littlefs_volume("faces") == ESP_OK);
    session.end();
    std::puts("littlefs_boot_storage_backend_test: PASS");
    return 0;
}
