#include "littlefs_volume.h"

#include <cassert>
#include <cstddef>
#include <cstring>

#include "esp_littlefs.h"

namespace {

bool g_mounted = false;
bool g_external_mount = false;
esp_err_t g_register_result = ESP_OK;
unsigned g_register_calls = 0;
unsigned g_unregister_calls = 0;
esp_vfs_littlefs_conf_t g_last_config{};

void reset_fake() {
    g_mounted = false;
    g_external_mount = false;
    g_register_result = ESP_OK;
    g_register_calls = 0;
    g_unregister_calls = 0;
    g_last_config = {};
}

}  // namespace

extern "C" esp_err_t esp_vfs_littlefs_register(
    const esp_vfs_littlefs_conf_t* conf) {
    ++g_register_calls;
    if (conf == nullptr) return ESP_ERR_INVALID_ARG;
    g_last_config = *conf;
    if (g_register_result == ESP_OK) g_mounted = true;
    return g_register_result;
}

extern "C" esp_err_t esp_vfs_littlefs_unregister(const char*) {
    ++g_unregister_calls;
    g_mounted = false;
    return ESP_OK;
}

extern "C" bool esp_littlefs_mounted(const char*) {
    return g_mounted || g_external_mount;
}

extern "C" esp_err_t esp_littlefs_info(const char*,
                                       size_t* total_bytes,
                                       size_t* used_bytes) {
    if (total_bytes == nullptr || used_bytes == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    *total_bytes = 32768U;
    *used_bytes = 4096U;
    return ESP_OK;
}

int main() {
    using namespace watch::storage;

    reset_fake();
    assert(!littlefs_volume_is_ready());

    assert(mount_littlefs_volume(nullptr, "/faces") == ESP_ERR_INVALID_ARG);
    assert(mount_littlefs_volume("faces", nullptr) == ESP_ERR_INVALID_ARG);
    assert(mount_littlefs_volume("faces", "faces") == ESP_ERR_INVALID_ARG);
    assert(g_register_calls == 0U);

    // A volume mounted by another owner must never be claimed or unmounted.
    g_external_mount = true;
    assert(mount_littlefs_volume("faces", "/faces") ==
           ESP_ERR_INVALID_STATE);
    assert(!littlefs_volume_is_ready());
    assert(unmount_littlefs_volume("faces") == ESP_ERR_INVALID_STATE);
    assert(g_unregister_calls == 0U);
    g_external_mount = false;

    // Registration failure must not mark the module as the owner.
    g_register_result = ESP_FAIL;
    assert(mount_littlefs_volume("faces", "/faces") == ESP_FAIL);
    assert(!littlefs_volume_is_ready());
    assert(g_register_calls == 1U);
    g_register_result = ESP_OK;

    assert(mount_littlefs_volume("faces", "/faces") == ESP_OK);
    assert(littlefs_volume_is_ready());
    assert(g_register_calls == 2U);
    assert(g_last_config.base_path != nullptr);
    assert(std::strcmp(g_last_config.base_path, "/faces") == 0);
    assert(g_last_config.partition_label != nullptr);
    assert(std::strcmp(g_last_config.partition_label, "faces") == 0);
    assert(!g_last_config.format_if_mount_failed);
    assert(!g_last_config.grow_on_mount);
    assert(!g_last_config.read_only);
    assert(!g_last_config.dont_mount);

    // Repeating the exact mount is idempotent; conflicting paths are rejected.
    assert(mount_littlefs_volume("faces", "/faces") == ESP_OK);
    assert(g_register_calls == 2U);
    assert(mount_littlefs_volume("faces", "/other") ==
           ESP_ERR_INVALID_STATE);
    assert(mount_littlefs_volume("other", "/faces") ==
           ESP_ERR_INVALID_STATE);

    size_t total = 0;
    size_t used = 0;
    assert(get_littlefs_volume_info(&total, &used) == ESP_OK);
    assert(total == 32768U);
    assert(used == 4096U);
    assert(get_littlefs_volume_info(nullptr, &used) == ESP_ERR_INVALID_ARG);

    assert(unmount_littlefs_volume("other") == ESP_ERR_INVALID_STATE);
    assert(unmount_littlefs_volume("faces") == ESP_OK);
    assert(!littlefs_volume_is_ready());
    assert(g_unregister_calls == 1U);

    total = 123U;
    used = 456U;
    assert(get_littlefs_volume_info(&total, &used) ==
           ESP_ERR_INVALID_STATE);
    assert(total == 0U && used == 0U);

    // The same module can mount again after a successful unmount.
    assert(mount_littlefs_volume("faces", "/faces") == ESP_OK);
    assert(unmount_littlefs_volume("faces") == ESP_OK);

    return 0;
}
