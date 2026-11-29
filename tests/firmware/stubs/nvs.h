#pragma once

#include <stddef.h>
#include <stdint.h>

typedef int32_t esp_err_t;
typedef uint32_t nvs_handle_t;

#define ESP_OK ((esp_err_t)0)
#define ESP_FAIL ((esp_err_t)-1)
#define ESP_ERR_NVS_NOT_FOUND ((esp_err_t)0x1102)
#define ESP_ERR_NVS_INVALID_LENGTH ((esp_err_t)0x110c)

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t nvs_get_blob(nvs_handle_t handle,
                       const char* key,
                       void* out_value,
                       size_t* length);
esp_err_t nvs_set_blob(nvs_handle_t handle,
                       const char* key,
                       const void* value,
                       size_t length);
esp_err_t nvs_commit(nvs_handle_t handle);

#ifdef __cplusplus
}
#endif
