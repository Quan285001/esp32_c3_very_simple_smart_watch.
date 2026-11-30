#pragma once

#include <cstdint>

namespace watch::runtime {

// The coordinator owns lifecycle policy only. Hardware drivers and storage
// implementations remain outside this module and report their outcomes.
enum class RuntimeState : uint8_t {
    kCold = 0,
    kBooting,
    kPlatformReady,
    kStorageReady,
    kStorageDegraded,
    kDisplayReady,
    kDisplayDegraded,
    kRunning,
    kRunningDegraded,
    kTransferStarting,
    kTransferring,
    kStopping,
    kStopped,
};

enum class RuntimeError : uint8_t {
    kOk = 0,
    kInvalidState,
    kStorageUnavailable,
    kDisplayUnavailable,
};

class RuntimeCoordinator final {
public:
    RuntimeError begin_boot();
    RuntimeError mark_platform_ready();
    RuntimeError mark_storage_result(bool ready);
    RuntimeError mark_display_result(bool ready);
    RuntimeError enter_running();

    // A transfer is allowed only from a healthy running state. BLE is enabled
    // only after mark_transfer_started(true), never merely by booting.
    RuntimeError request_transfer();
    RuntimeError mark_transfer_started(bool started);
    RuntimeError finish_transfer();

    RuntimeError begin_shutdown();
    RuntimeError complete_shutdown();

    RuntimeState state() const { return state_; }
    bool storage_ready() const { return storage_ready_; }
    bool display_ready() const { return display_ready_; }
    bool ble_should_be_enabled() const {
        return state_ == RuntimeState::kTransferring;
    }

private:
    RuntimeState running_state() const {
        return storage_ready_ && display_ready_
            ? RuntimeState::kRunning
            : RuntimeState::kRunningDegraded;
    }

    RuntimeState state_ = RuntimeState::kCold;
    bool storage_ready_ = false;
    bool display_ready_ = false;
};

const char* runtime_state_name(RuntimeState state);
const char* runtime_error_name(RuntimeError error);

}  // namespace watch::runtime
