#include "littlefs_volume.h"

#include <cstring>

#include "esp_littlefs.h"

namespace watch::storage {
namespace {

constexpr size_t kPartitionLabelMax = 16;
constexpr size_t kBasePathMax = 32;

bool mounted_by_module = false;
char mounted_partition_label[kPartitionLabelMax] = {};
char mounted_base_path[kBasePathMax] = {};

bool valid_text(const char* value, size_t capacity) {
    if (value == nullptr || value[0] == '\0') return false;
    for (size_t i = 0; i < capacity; ++i) {
        if (value[i] == '\0') return true;
    }
    return false;
}

}  // namespace

esp_err_t mount_littlefs_volume(const char* partition_label,
                                const char* base_path) {
    if (!valid_text(partition_label, kPartitionLabelMax) ||
        !valid_text(base_path, kBasePathMax) ||
        base_path[0] != '/') {
        return ESP_ERR_INVALID_ARG;
    }

    if (mounted_by_module) {
        if (std::strncmp(mounted_partition_label, partition_label,
                         sizeof(mounted_partition_label)) == 0 &&
            std::strncmp(mounted_base_path, base_path,
                         sizeof(mounted_base_path)) == 0 &&
            esp_littlefs_mounted(partition_label)) {
            return ESP_OK;
        }
        return ESP_ERR_INVALID_STATE;
    }

    if (esp_littlefs_mounted(partition_label)) {
        // Another module already owns this mount. Do not claim ownership.
        return ESP_ERR_INVALID_STATE;
    }

    esp_vfs_littlefs_conf_t config{};
    config.base_path = base_path;
    config.partition_label = partition_label;
    config.format_if_mount_failed = false;
    config.read_only = false;
    config.dont_mount = false;
    config.grow_on_mount = false;

    const esp_err_t result = esp_vfs_littlefs_register(&config);
    if (result != ESP_OK) return result;

    std::strncpy(mounted_partition_label, partition_label,
                 sizeof(mounted_partition_label) - 1U);
    mounted_partition_label[sizeof(mounted_partition_label) - 1U] = '\0';
    std::strncpy(mounted_base_path, base_path, sizeof(mounted_base_path) - 1U);
    mounted_base_path[sizeof(mounted_base_path) - 1U] = '\0';
    mounted_by_module = true;
    return ESP_OK;
}

esp_err_t unmount_littlefs_volume(const char* partition_label) {
    if (!valid_text(partition_label, kPartitionLabelMax)) {
        return ESP_ERR_INVALID_ARG;
    }
    if (!mounted_by_module ||
        std::strncmp(mounted_partition_label, partition_label,
                     sizeof(mounted_partition_label)) != 0) {
        return ESP_ERR_INVALID_STATE;
    }

    const esp_err_t result = esp_vfs_littlefs_unregister(partition_label);
    if (result != ESP_OK) return result;

    mounted_by_module = false;
    mounted_partition_label[0] = '\0';
    mounted_base_path[0] = '\0';
    return ESP_OK;
}

esp_err_t get_littlefs_volume_info(size_t* total_bytes, size_t* used_bytes) {
    if (total_bytes == nullptr || used_bytes == nullptr) {
        return ESP_ERR_INVALID_ARG;
    }
    *total_bytes = 0;
    *used_bytes = 0;
    if (!mounted_by_module ||
        !esp_littlefs_mounted(mounted_partition_label)) {
        return ESP_ERR_INVALID_STATE;
    }
    return esp_littlefs_info(mounted_partition_label, total_bytes, used_bytes);
}

bool littlefs_volume_is_ready() {
    return mounted_by_module &&
           esp_littlefs_mounted(mounted_partition_label);
}

}  // namespace watch::storage
