#pragma once

#include "wfs_ble_gatt_server.h"
#include "wfs_ble_protocol.h"
#include "wfs_face_install_storage.h"
#include "wfs_transfer_session.h"

#include <cstddef>
#include <cstdint>

namespace watch::transport {

// Stateful WFS v1 command dispatcher. It is called only by the GATT worker
// task; storage verification therefore never executes inside NimBLE callbacks.
using WfsFaceAppliedCallback = bool (*)(
    const storage::BootFaceSelection& selection, void* context);

class WfsProtocolHandler {
public:
    WfsProtocolHandler(
        WfsFaceInstallStorage* storage,
        bool display_ready,
        bool wifi_connected = false,
        WfsFaceAppliedCallback face_applied = nullptr,
        void* face_applied_context = nullptr);

    WfsProtocolHandler(const WfsProtocolHandler&) = delete;
    WfsProtocolHandler& operator=(const WfsProtocolHandler&) = delete;

    // Called after the GATT host has stopped; removes only an unfinished staging transaction.
    void abort_incomplete_transfer();

    bool handle(
        WfsBleChannel request_channel,
        const uint8_t* request,
        size_t request_length,
        uint8_t* response,
        size_t response_capacity,
        size_t* response_length,
        WfsBleChannel* response_channel);

    static bool request_handler(
        WfsBleChannel request_channel,
        const uint8_t* request,
        size_t request_length,
        uint8_t* response,
        size_t response_capacity,
        size_t* response_length,
        WfsBleChannel* response_channel,
        void* context);

private:
    WfsFaceInstallStorage* storage_ = nullptr;
    WfsTransferSession transfer_{};
    WfsRequestSequenceGuard sequence_guard_{};
    uint32_t session_id_ = 0U;
    uint16_t transmit_sequence_ = 0U;
    bool display_ready_ = false;
    bool wifi_connected_ = false;
    WfsFaceAppliedCallback face_applied_ = nullptr;
    void* face_applied_context_ = nullptr;

    bool send_json(
        uint8_t message_type,
        uint32_t session_id,
        const char* json,
        size_t json_length,
        uint8_t* response,
        size_t response_capacity,
        size_t* response_length,
        WfsBleChannel* response_channel);
    bool send_error(
        const char* message,
        uint8_t* response,
        size_t response_capacity,
        size_t* response_length,
        WfsBleChannel* response_channel);
};

}  // namespace watch::transport
