#pragma once

#include "esp_err.h"

namespace watch::transport {

// On-demand controls intended for the future Menu -> Connectivity UI.
// These functions never initialize BLE during boot.
esp_err_t start_watch_ble();
esp_err_t stop_watch_ble();
bool watch_ble_is_running();

}  // namespace watch::transport
