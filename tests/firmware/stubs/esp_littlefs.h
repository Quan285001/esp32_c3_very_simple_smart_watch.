#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

typedef struct {
    const char* base_path;
    const char* partition_label;
    bool format_if_mount_failed;
    bool read_only;
    bool dont_mount;
    bool grow_on_mount;
} esp_vfs_littlefs_conf_t;

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t esp_vfs_littlefs_register(const esp_vfs_littlefs_conf_t* conf);
esp_err_t esp_vfs_littlefs_unregister(const char* partition_label);
bool esp_littlefs_mounted(const char* partition_label);
esp_err_t esp_littlefs_info(const char* partition_label,
                            size_t* total_bytes,
                            size_t* used_bytes);

#ifdef __cplusplus
}
#endif
