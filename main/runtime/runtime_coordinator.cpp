#include "runtime_coordinator.h"

namespace watch::runtime {

RuntimeError RuntimeCoordinator::begin_boot() {
    if (state_ != RuntimeState::kCold) return RuntimeError::kInvalidState;
    state_ = RuntimeState::kBooting;
    return RuntimeError::kOk;
}

RuntimeError RuntimeCoordinator::mark_platform_ready() {
    if (state_ != RuntimeState::kBooting) return RuntimeError::kInvalidState;
    state_ = RuntimeState::kPlatformReady;
    return RuntimeError::kOk;
}

RuntimeError RuntimeCoordinator::mark_storage_result(bool ready) {
    if (state_ != RuntimeState::kPlatformReady) {
        return RuntimeError::kInvalidState;
    }
    storage_ready_ = ready;
    state_ = ready ? RuntimeState::kStorageReady
                   : RuntimeState::kStorageDegraded;
    return RuntimeError::kOk;
}

RuntimeError RuntimeCoordinator::mark_display_result(bool ready) {
    if (state_ != RuntimeState::kStorageReady &&
        state_ != RuntimeState::kStorageDegraded) {
        return RuntimeError::kInvalidState;
    }
    display_ready_ = ready;
    state_ = ready ? RuntimeState::kDisplayReady
                   : RuntimeState::kDisplayDegraded;
    return RuntimeError::kOk;
}

RuntimeError RuntimeCoordinator::enter_running() {
    if (state_ != RuntimeState::kDisplayReady &&
        state_ != RuntimeState::kDisplayDegraded) {
        return RuntimeError::kInvalidState;
    }
    state_ = running_state();
    return RuntimeError::kOk;
}

RuntimeError RuntimeCoordinator::request_transfer() {
    if (state_ != RuntimeState::kRunning &&
        state_ != RuntimeState::kRunningDegraded) {
        return RuntimeError::kInvalidState;
    }
    if (!storage_ready_) return RuntimeError::kStorageUnavailable;
    if (!display_ready_) return RuntimeError::kDisplayUnavailable;
    state_ = RuntimeState::kTransferStarting;
    return RuntimeError::kOk;
}

RuntimeError RuntimeCoordinator::mark_transfer_started(bool started) {
    if (state_ != RuntimeState::kTransferStarting) {
        return RuntimeError::kInvalidState;
    }
    state_ = started ? RuntimeState::kTransferring : running_state();
    return RuntimeError::kOk;
}

RuntimeError RuntimeCoordinator::finish_transfer() {
    if (state_ != RuntimeState::kTransferring) {
        return RuntimeError::kInvalidState;
    }
    state_ = running_state();
    return RuntimeError::kOk;
}

RuntimeError RuntimeCoordinator::begin_shutdown() {
    if (state_ != RuntimeState::kRunning &&
        state_ != RuntimeState::kRunningDegraded) {
        return RuntimeError::kInvalidState;
    }
    state_ = RuntimeState::kStopping;
    return RuntimeError::kOk;
}

RuntimeError RuntimeCoordinator::complete_shutdown() {
    if (state_ != RuntimeState::kStopping) {
        return RuntimeError::kInvalidState;
    }
    state_ = RuntimeState::kStopped;
    return RuntimeError::kOk;
}

const char* runtime_state_name(RuntimeState state) {
    switch (state) {
        case RuntimeState::kCold: return "cold";
        case RuntimeState::kBooting: return "booting";
        case RuntimeState::kPlatformReady: return "platform_ready";
        case RuntimeState::kStorageReady: return "storage_ready";
        case RuntimeState::kStorageDegraded: return "storage_degraded";
        case RuntimeState::kDisplayReady: return "display_ready";
        case RuntimeState::kDisplayDegraded: return "display_degraded";
        case RuntimeState::kRunning: return "running";
        case RuntimeState::kRunningDegraded: return "running_degraded";
        case RuntimeState::kTransferStarting: return "transfer_starting";
        case RuntimeState::kTransferring: return "transferring";
        case RuntimeState::kStopping: return "stopping";
        case RuntimeState::kStopped: return "stopped";
    }
    return "unknown";
}

const char* runtime_error_name(RuntimeError error) {
    switch (error) {
        case RuntimeError::kOk: return "ok";
        case RuntimeError::kInvalidState: return "invalid_state";
        case RuntimeError::kStorageUnavailable: return "storage_unavailable";
        case RuntimeError::kDisplayUnavailable: return "display_unavailable";
    }
    return "unknown";
}

}  // namespace watch::runtime
