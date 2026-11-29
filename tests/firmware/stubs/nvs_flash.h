#pragma once

#include "nvs.h"

#define ESP_ERR_NVS_NO_FREE_PAGES ((esp_err_t)0x110d)
#define ESP_ERR_NVS_NEW_VERSION_FOUND ((esp_err_t)0x1110)

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t nvs_flash_init(void);
esp_err_t nvs_flash_erase(void);

#ifdef __cplusplus
}
#endif
