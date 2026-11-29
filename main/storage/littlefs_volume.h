#pragma once

#include <cstddef>

#include "esp_err.h"

namespace watch::storage {

// Mounts an existing LittleFS partition through ESP-IDF VFS.
// The partition must already exist in the partition table.
// This function never formats the partition.
esp_err_t mount_littlefs_volume(const char* partition_label,
                                const char* base_path);

// Unmounts only a volume mounted successfully through this module.
esp_err_t unmount_littlefs_volume(const char* partition_label);

// Returns filesystem capacity and current usage for this mounted volume.
esp_err_t get_littlefs_volume_info(size_t* total_bytes, size_t* used_bytes);

// True only after mount_littlefs_volume() has returned ESP_OK.
bool littlefs_volume_is_ready();

}  // namespace watch::storage
