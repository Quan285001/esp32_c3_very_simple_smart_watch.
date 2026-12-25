#include "wfs_ble_gatt_server.h"

#include "wfs_ble_protocol.h"

#include <cstring>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
#include "host/ble_uuid.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "os/os_mbuf.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

namespace watch::transport {
namespace {

constexpr char kTag[] = "wfs_ble";
constexpr size_t kMaximumRequestBytes = 256U;
constexpr size_t kMaximumResponseBytes = 240U;
constexpr UBaseType_t kRequestQueueDepth = 4U;
constexpr uint32_t kWorkerStackBytes = 4096U;

struct QueuedRequest {
    uint16_t connection_handle;
    WfsBleChannel channel;
    uint16_t length;
    uint8_t bytes[kMaximumRequestBytes];
};

static const ble_uuid128_t kWfsServiceUuid = BLE_UUID128_INIT(
    0x00,0x71,0x6b,0x5c,0x4a,0x8e,0x70,0x9d,
    0x1b,0x4c,0x3a,0x2f,0x00,0xb1,0xc6,0xf2);
static const ble_uuid128_t kControlRxUuid = BLE_UUID128_INIT(
    0x01,0x71,0x6b,0x5c,0x4a,0x8e,0x70,0x9d,
    0x1b,0x4c,0x3a,0x2f,0x01,0xb1,0xc6,0xf2);
static const ble_uuid128_t kControlTxUuid = BLE_UUID128_INIT(
    0x02,0x71,0x6b,0x5c,0x4a,0x8e,0x70,0x9d,
    0x1b,0x4c,0x3a,0x2f,0x02,0xb1,0xc6,0xf2);
static const ble_uuid128_t kDataRxUuid = BLE_UUID128_INIT(
    0x03,0x71,0x6b,0x5c,0x4a,0x8e,0x70,0x9d,
    0x1b,0x4c,0x3a,0x2f,0x03,0xb1,0xc6,0xf2);
static const ble_uuid128_t kDataTxUuid = BLE_UUID128_INIT(
    0x04,0x71,0x6b,0x5c,0x4a,0x8e,0x70,0x9d,
    0x1b,0x4c,0x3a,0x2f,0x04,0xb1,0xc6,0xf2);
static const ble_uuid128_t kLegacyServiceUuid = BLE_UUID128_INIT(
    0x4b,0x91,0x31,0xc3,0xc9,0xc5,0xcc,0x8f,
    0x9e,0x45,0xb5,0x1f,0x01,0xc2,0xaf,0x4f);
static const ble_uuid128_t kLegacyCharacteristicUuid = BLE_UUID128_INIT(
    0xa8,0x26,0x1b,0x36,0x61,0xea,0xf5,0xb7,
    0x88,0x46,0xe1,0x36,0x3e,0x48,0xb5,0xbe);

static uint16_t control_rx_handle = 0U;
static uint16_t control_tx_handle = 0U;
static uint16_t data_rx_handle = 0U;
static uint16_t data_tx_handle = 0U;
static uint16_t legacy_value_handle = 0U;
static uint8_t own_address_type = BLE_OWN_ADDR_PUBLIC;

static ble_gatt_chr_def wfs_characteristics[5]{};
static ble_gatt_chr_def legacy_characteristics[2]{};
static ble_gatt_svc_def services[3]{};

void initialize_service_definitions() {
    wfs_characteristics[0] = {};
    wfs_characteristics[0].uuid = &kControlRxUuid.u;
    wfs_characteristics[0].access_cb = WfsBleGattServer::access_callback;
    wfs_characteristics[0].flags =
        BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP;
    wfs_characteristics[0].val_handle = &control_rx_handle;

    wfs_characteristics[1] = {};
    wfs_characteristics[1].uuid = &kControlTxUuid.u;
    wfs_characteristics[1].access_cb = WfsBleGattServer::access_callback;
    wfs_characteristics[1].flags = BLE_GATT_CHR_F_NOTIFY;
    wfs_characteristics[1].val_handle = &control_tx_handle;

    wfs_characteristics[2] = {};
    wfs_characteristics[2].uuid = &kDataRxUuid.u;
    wfs_characteristics[2].access_cb = WfsBleGattServer::access_callback;
    wfs_characteristics[2].flags =
        BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP;
    wfs_characteristics[2].val_handle = &data_rx_handle;

    wfs_characteristics[3] = {};
    wfs_characteristics[3].uuid = &kDataTxUuid.u;
    wfs_characteristics[3].access_cb = WfsBleGattServer::access_callback;
    wfs_characteristics[3].flags = BLE_GATT_CHR_F_NOTIFY;
    wfs_characteristics[3].val_handle = &data_tx_handle;

    services[0] = {};
    services[0].type = BLE_GATT_SVC_TYPE_PRIMARY;
    services[0].uuid = &kWfsServiceUuid.u;
    services[0].characteristics = wfs_characteristics;

    legacy_characteristics[0] = {};
    legacy_characteristics[0].uuid = &kLegacyCharacteristicUuid.u;
    legacy_characteristics[0].access_cb = WfsBleGattServer::access_callback;
    legacy_characteristics[0].flags =
        BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_WRITE |
        BLE_GATT_CHR_F_WRITE_NO_RSP | BLE_GATT_CHR_F_NOTIFY;
    legacy_characteristics[0].val_handle = &legacy_value_handle;

    services[1] = {};
    services[1].type = BLE_GATT_SVC_TYPE_PRIMARY;
    services[1].uuid = &kLegacyServiceUuid.u;
    services[1].characteristics = legacy_characteristics;
}

uint16_t response_attribute(WfsBleChannel channel) {
    switch (channel) {
        case WfsBleChannel::kControl: return control_tx_handle;
        case WfsBleChannel::kData: return data_tx_handle;
        case WfsBleChannel::kLegacy: return legacy_value_handle;
    }
    return 0U;
}

}  // namespace

WfsBleGattServer* WfsBleGattServer::instance_ = nullptr;

esp_err_t WfsBleGattServer::start(
    WfsBleRequestHandler handler, void* context) {
    if (running_.load()) return ESP_ERR_INVALID_STATE;
    if (handler == nullptr || instance_ != nullptr) return ESP_ERR_INVALID_ARG;

    handler_ = handler;
    context_ = context;
    instance_ = this;
    request_queue_ = xQueueCreate(kRequestQueueDepth, sizeof(QueuedRequest));
    if (request_queue_ == nullptr) {
        instance_ = nullptr;
        handler_ = nullptr;
        context_ = nullptr;
        return ESP_ERR_NO_MEM;
    }

    worker_stopped_ = xSemaphoreCreateBinary();
    if (worker_stopped_ == nullptr) {
        vQueueDelete(static_cast<QueueHandle_t>(request_queue_));
        request_queue_ = nullptr;
        instance_ = nullptr;
        handler_ = nullptr;
        context_ = nullptr;
        return ESP_ERR_NO_MEM;
    }

    TaskHandle_t worker_handle = nullptr;
    if (xTaskCreate(
            worker_task, "wfs_ble_worker", kWorkerStackBytes,
            this, 5U, &worker_handle) != pdPASS) {
        vSemaphoreDelete(static_cast<SemaphoreHandle_t>(worker_stopped_));
        worker_stopped_ = nullptr;
        vQueueDelete(static_cast<QueueHandle_t>(request_queue_));
        request_queue_ = nullptr;
        instance_ = nullptr;
        handler_ = nullptr;
        context_ = nullptr;
        return ESP_ERR_NO_MEM;
    }
    worker_task_ = worker_handle;

    esp_err_t result = nimble_port_init();
    if (result != ESP_OK) {
        vTaskDelete(static_cast<TaskHandle_t>(worker_task_));
        worker_task_ = nullptr;
        vSemaphoreDelete(static_cast<SemaphoreHandle_t>(worker_stopped_));
        worker_stopped_ = nullptr;
        vQueueDelete(static_cast<QueueHandle_t>(request_queue_));
        request_queue_ = nullptr;
        instance_ = nullptr;
        handler_ = nullptr;
        context_ = nullptr;
        return result;
    }

    ble_svc_gap_init();
    ble_svc_gatt_init();
    result = ble_svc_gap_device_name_set("ESP32_Watch_C3");
    if (result != 0) {
        (void)nimble_port_deinit();
        vTaskDelete(static_cast<TaskHandle_t>(worker_task_));
        worker_task_ = nullptr;
        vSemaphoreDelete(static_cast<SemaphoreHandle_t>(worker_stopped_));
        worker_stopped_ = nullptr;
        vQueueDelete(static_cast<QueueHandle_t>(request_queue_));
        request_queue_ = nullptr;
        instance_ = nullptr;
        handler_ = nullptr;
        context_ = nullptr;
        return ESP_FAIL;
    }

    initialize_service_definitions();
    result = static_cast<esp_err_t>(ble_gatts_count_cfg(services));
    if (result == ESP_OK) {
        result = static_cast<esp_err_t>(ble_gatts_add_svcs(services));
    }
    if (result != ESP_OK) {
        (void)nimble_port_deinit();
        vTaskDelete(static_cast<TaskHandle_t>(worker_task_));
        worker_task_ = nullptr;
        vSemaphoreDelete(static_cast<SemaphoreHandle_t>(worker_stopped_));
        worker_stopped_ = nullptr;
        vQueueDelete(static_cast<QueueHandle_t>(request_queue_));
        request_queue_ = nullptr;
        instance_ = nullptr;
        handler_ = nullptr;
        context_ = nullptr;
        return ESP_FAIL;
    }

    ble_hs_cfg.sync_cb = on_host_sync;
    running_.store(true);
    nimble_port_freertos_init(host_task);
    ESP_LOGI(kTag, "NimBLE GATT server initialized; advertising starts after host sync.");
    return ESP_OK;
}

esp_err_t WfsBleGattServer::stop() {
    if (!running_.load()) return ESP_ERR_INVALID_STATE;
    running_.store(false);

    if (connected_.load()) {
        (void)ble_gap_terminate(connection_handle_.load(), BLE_ERR_REM_USER_CONN_TERM);
        connected_.store(false);
        connection_handle_.store(BLE_HS_CONN_HANDLE_NONE);
    }
    (void)ble_gap_adv_stop();

    // Drain any in-flight package verification before shutting down NimBLE.
    // The worker acknowledges the sentinel only after its current callback ends.
    if (worker_task_ != nullptr && request_queue_ != nullptr) {
        QueuedRequest shutdown_request{};
        if (xQueueSend(
                static_cast<QueueHandle_t>(request_queue_),
                &shutdown_request, portMAX_DELAY) == pdTRUE) {
            (void)xSemaphoreTake(
                static_cast<SemaphoreHandle_t>(worker_stopped_), portMAX_DELAY);
        }
        vTaskDelete(static_cast<TaskHandle_t>(worker_task_));
        worker_task_ = nullptr;
    }

    const int host_stop_result = nimble_port_stop();
    if (host_stop_result != 0) {
        ESP_LOGE(kTag, "NimBLE host did not stop cleanly: rc=%d",
                 host_stop_result);
        return ESP_FAIL;
    }
    const esp_err_t deinit_result = nimble_port_deinit();
    if (deinit_result != ESP_OK) {
        ESP_LOGE(kTag, "NimBLE/controller deinitialization failed: %s", esp_err_to_name(deinit_result));
        return deinit_result;
    }

    if (request_queue_ != nullptr) {
        vQueueDelete(static_cast<QueueHandle_t>(request_queue_));
        request_queue_ = nullptr;
    }
    if (worker_stopped_ != nullptr) {
        vSemaphoreDelete(static_cast<SemaphoreHandle_t>(worker_stopped_));
        worker_stopped_ = nullptr;
    }
    handler_ = nullptr;
    context_ = nullptr;
    instance_ = nullptr;
    negotiated_mtu_.store(23U);

    return ESP_OK;
}

bool WfsBleGattServer::is_running() const { return running_.load(); }
bool WfsBleGattServer::is_connected() const { return connected_.load(); }
uint16_t WfsBleGattServer::negotiated_mtu() const { return negotiated_mtu_.load(); }

void WfsBleGattServer::host_task(void*) {
    nimble_port_run();
    nimble_port_freertos_deinit();
}

void WfsBleGattServer::worker_task(void* argument) {
    auto* self = static_cast<WfsBleGattServer*>(argument);
    auto* queue = static_cast<QueueHandle_t>(self->request_queue_);
    QueuedRequest request{};
    uint8_t response[kMaximumResponseBytes]{};

    for (;;) {
        if (xQueueReceive(queue, &request, portMAX_DELAY) != pdTRUE) continue;
        if (request.length == 0U) {
            xSemaphoreGive(static_cast<SemaphoreHandle_t>(self->worker_stopped_));
            vTaskSuspend(nullptr);
            continue;
        }
        if (!self->running_.load() || self->handler_ == nullptr) continue;

        size_t response_length = 0U;
        WfsBleChannel response_channel = request.channel;
        const bool has_response = self->handler_(
            request.channel, request.bytes, request.length,
            response, sizeof(response), &response_length,
            &response_channel, self->context_);
        if (!has_response || response_length == 0U ||
            response_length > sizeof(response)) {
            continue;
        }

        const uint16_t attribute = response_attribute(response_channel);
        if (attribute == 0U) continue;
        os_mbuf* packet = os_msys_get_pkthdr(
            static_cast<uint16_t>(response_length), 0U);
        if (packet == nullptr) continue;
        if (os_mbuf_append(packet, response, response_length) != 0) {
            os_mbuf_free_chain(packet);
            continue;
        }
        const int notify_result = ble_gatts_notify_custom(
            request.connection_handle, attribute, packet);
        if (notify_result != 0) {
            ESP_LOGW(kTag, "Notification failed: rc=%d channel=%u",
                     notify_result, static_cast<unsigned>(response_channel));
        }
    }
}

int WfsBleGattServer::access_callback(
    uint16_t connection_handle,
    uint16_t attribute_handle,
    ::ble_gatt_access_ctxt* context,
    void*) {
    WfsBleGattServer* self = instance_;
    if (self == nullptr || !self->running_.load() || context == nullptr) {
        return BLE_ATT_ERR_UNLIKELY;
    }

    if (context->op == BLE_GATT_ACCESS_OP_READ_CHR) {
        return 0;
    }
    if (context->op != BLE_GATT_ACCESS_OP_WRITE_CHR) {
        return BLE_ATT_ERR_UNLIKELY;
    }

    WfsBleChannel channel;
    size_t maximum_length = 0U;
    if (attribute_handle == control_rx_handle) {
        channel = WfsBleChannel::kControl;
        maximum_length = kWfsFrameHeaderBytes + kWfsControlPayloadMaximum;
    } else if (attribute_handle == data_rx_handle) {
        channel = WfsBleChannel::kData;
        maximum_length = kWfsFrameHeaderBytes + kWfsDataPayloadMaximum;
    } else if (attribute_handle == legacy_value_handle) {
        channel = WfsBleChannel::kLegacy;
        maximum_length = kMaximumRequestBytes;
    } else {
        return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
    }

    const uint16_t packet_length = OS_MBUF_PKTLEN(context->om);
    if (packet_length == 0U || packet_length > maximum_length ||
        packet_length > kMaximumRequestBytes) {
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    }

    QueuedRequest request{};
    request.connection_handle = connection_handle;
    request.channel = channel;
    uint16_t copied_length = 0U;
    const int copy_result = ble_hs_mbuf_to_flat(
        context->om, request.bytes, sizeof(request.bytes), &copied_length);
    if (copy_result != 0 || copied_length != packet_length) {
        return BLE_ATT_ERR_UNLIKELY;
    }
    request.length = copied_length;

    // The current Web client uses 216 package bytes per DATA frame:
    // 16-byte WFS header + 8-byte DATA prefix + 216 bytes = 240 bytes.
    // ATT adds 3 bytes, so the negotiated MTU must be at least 247.
    // Reject BEGIN here (before the worker opens a .part file) rather than
    // accepting a transfer that cannot be carried by the active connection.
    WfsFrameView decoded_frame{};
    if (channel == WfsBleChannel::kControl &&
        decode_wfs_frame(
            request.bytes, request.length, kWfsControlPayloadMaximum,
            &decoded_frame) == WfsFrameError::kOk &&
        decoded_frame.type == static_cast<uint8_t>(WfsMessageType::kBegin)) {
        const uint16_t mtu = self->negotiated_mtu_.load();
        if (!wfs_att_mtu_supports_transfer(mtu)) {
            ESP_LOGW(
                kTag,
                "WFS BEGIN rejected: negotiated ATT MTU=%u, required=%u",
                static_cast<unsigned>(mtu),
                static_cast<unsigned>(kWfsMinimumTransferAttMtu));
            return BLE_ATT_ERR_INSUFFICIENT_RES;
        }
    }

    if (xQueueSend(
            static_cast<QueueHandle_t>(self->request_queue_),
            &request, 0U) != pdTRUE) {
        return BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    return 0;
}

int WfsBleGattServer::gap_event(::ble_gap_event* event, void*) {
    WfsBleGattServer* self = instance_;
    if (self == nullptr || event == nullptr) return 0;

    switch (event->type) {
        case BLE_GAP_EVENT_LINK_ESTAB:
            if (event->connect.status == 0) {
                self->connected_.store(true);
                self->connection_handle_.store(event->connect.conn_handle);
                self->negotiated_mtu_.store(23U);
                ESP_LOGI(kTag, "BLE client connected; handle=%u",
                         static_cast<unsigned>(self->connection_handle_.load()));
            } else if (self->running_.load()) {
                (void)self->start_advertising();
            }
            return 0;

        case BLE_GAP_EVENT_DISCONNECT:
            self->connected_.store(false);
            self->connection_handle_.store(BLE_HS_CONN_HANDLE_NONE);
            self->negotiated_mtu_.store(23U);
            ESP_LOGI(kTag, "BLE client disconnected; reason=%d",
                     event->disconnect.reason);
            if (self->running_.load()) (void)self->start_advertising();
            return 0;

        case BLE_GAP_EVENT_MTU:
            self->negotiated_mtu_.store(event->mtu.value);
            ESP_LOGI(kTag, "BLE ATT MTU negotiated: %u",
                     static_cast<unsigned>(self->negotiated_mtu_.load()));
            return 0;

        default:
            return 0;
    }
}

void WfsBleGattServer::on_host_sync() {
    WfsBleGattServer* self = instance_;
    if (self == nullptr || !self->running_.load()) return;
    const int result = ble_hs_id_infer_auto(0, &own_address_type);
    if (result != 0) {
        ESP_LOGE(kTag, "Could not infer BLE address type: rc=%d", result);
        return;
    }
    (void)self->start_advertising();
}

int WfsBleGattServer::start_advertising() {
    if (!running_.load() || connected_.load()) return 0;

    ble_hs_adv_fields fields{};
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
    const char* name = ble_svc_gap_device_name();
    fields.name = reinterpret_cast<const uint8_t*>(name);
    fields.name_len = static_cast<uint8_t>(std::strlen(name));
    fields.name_is_complete = 1;

    int result = ble_gap_adv_set_fields(&fields);
    if (result != 0) {
        ESP_LOGE(kTag, "Could not set BLE advertising fields: rc=%d", result);
        return result;
    }

    ble_gap_adv_params parameters{};
    parameters.conn_mode = BLE_GAP_CONN_MODE_UND;
    parameters.disc_mode = BLE_GAP_DISC_MODE_GEN;
    result = ble_gap_adv_start(
        own_address_type, nullptr, BLE_HS_FOREVER,
        &parameters, gap_event, nullptr);
    if (result != 0) {
        ESP_LOGE(kTag, "Could not start BLE advertising: rc=%d", result);
    }
    return result;
}

}  // namespace watch::transport
