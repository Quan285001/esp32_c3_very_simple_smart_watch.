#pragma once

#include <cstdint>

#include "esp_err.h"
#include "wfs_protocol_handler.h"

namespace watch::transport {

// Owns the WFS protocol state and on-demand NimBLE transport.
// Construction is inert: Bluetooth remains off until start() is called.
class WfsBleService {
public:
    WfsBleService(
        WfsFaceInstallStorage* storage,
        bool display_ready,
        WfsFaceAppliedCallback face_applied = nullptr,
        void* face_applied_context = nullptr);
    WfsBleService(const WfsBleService&) = delete;
    WfsBleService& operator=(const WfsBleService&) = delete;

    esp_err_t start();
    esp_err_t stop();

    bool is_running() const;
    bool is_connected() const;
    uint16_t negotiated_mtu() const;

private:
    WfsProtocolHandler protocol_;
    WfsBleGattServer gatt_;
};

}  // namespace watch::transport
