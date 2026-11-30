#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

#include "esp_err.h"

struct ble_gatt_access_ctxt;
struct ble_gap_event;

namespace watch::transport {

enum class WfsBleChannel : uint8_t {
    kControl,
    kData,
    kLegacy,
};

using WfsBleRequestHandler = bool (*)(
    WfsBleChannel request_channel,
    const uint8_t* request,
    size_t request_length,
    uint8_t* response,
    size_t response_capacity,
    size_t* response_length,
    WfsBleChannel* response_channel,
    void* context);

// On-demand NimBLE GATT transport. RX callbacks only copy bounded packets into
// a queue; protocol/storage work runs on a separate worker task so package
// verification never blocks the NimBLE host task.
class WfsBleGattServer {
public:
    WfsBleGattServer() = default;
    WfsBleGattServer(const WfsBleGattServer&) = delete;
    WfsBleGattServer& operator=(const WfsBleGattServer&) = delete;

    esp_err_t start(WfsBleRequestHandler handler, void* context);
    esp_err_t stop();

    bool is_running() const;
    bool is_connected() const;
    uint16_t negotiated_mtu() const;

    // NimBLE access callback is public so the static GATT table can bind it.
    static int access_callback(
        uint16_t connection_handle,
        uint16_t attribute_handle,
        ::ble_gatt_access_ctxt* context,
        void* argument);

private:
    WfsBleRequestHandler handler_ = nullptr;
    void* context_ = nullptr;
    std::atomic<bool> running_{false};
    std::atomic<bool> connected_{false};
    std::atomic<uint16_t> connection_handle_{0xFFFFU};
    std::atomic<uint16_t> negotiated_mtu_{23U};
    void* request_queue_ = nullptr;
    void* worker_task_ = nullptr;
    void* worker_stopped_ = nullptr;

    static WfsBleGattServer* instance_;
    static void host_task(void* argument);
    static void worker_task(void* argument);
    static int gap_event(::ble_gap_event* event, void* argument);
    static void on_host_sync();
    int start_advertising();
};

}  // namespace watch::transport
