#include "wfs_ble_service.h"

namespace watch::transport {

WfsBleService::WfsBleService(
    WfsFaceInstallStorage* storage,
    bool display_ready,
    WfsFaceAppliedCallback face_applied,
    void* face_applied_context)
    : protocol_(
          storage, display_ready, false,
          face_applied, face_applied_context) {}

esp_err_t WfsBleService::start() {
    return gatt_.start(WfsProtocolHandler::request_handler, &protocol_);
}

esp_err_t WfsBleService::stop() {
    const esp_err_t result = gatt_.stop();
    // The GATT worker is drained before stop() returns, including teardown
    // errors, so the protocol/storage state is now safe to abort.
    protocol_.abort_incomplete_transfer();
    return result;
}

bool WfsBleService::is_running() const { return gatt_.is_running(); }
bool WfsBleService::is_connected() const { return gatt_.is_connected(); }
uint16_t WfsBleService::negotiated_mtu() const {
    return gatt_.negotiated_mtu();
}

}  // namespace watch::transport
