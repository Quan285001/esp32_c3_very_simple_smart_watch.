#include "runtime_coordinator.h"

#include <cassert>
#include <cstring>

namespace {

using watch::runtime::RuntimeCoordinator;
using watch::runtime::RuntimeError;
using watch::runtime::RuntimeState;

void assert_error(RuntimeError actual, RuntimeError expected) {
    assert(actual == expected);
}

void test_healthy_boot_and_explicit_transfer() {
    RuntimeCoordinator runtime;
    assert(runtime.state() == RuntimeState::kCold);
    assert(!runtime.ble_should_be_enabled());

    assert_error(runtime.begin_boot(), RuntimeError::kOk);
    assert(runtime.state() == RuntimeState::kBooting);
    assert(!runtime.ble_should_be_enabled());

    assert_error(runtime.mark_platform_ready(), RuntimeError::kOk);
    assert_error(runtime.mark_storage_result(true), RuntimeError::kOk);
    assert_error(runtime.mark_display_result(true), RuntimeError::kOk);
    assert_error(runtime.enter_running(), RuntimeError::kOk);
    assert(runtime.state() == RuntimeState::kRunning);
    assert(!runtime.ble_should_be_enabled());

    assert_error(runtime.request_transfer(), RuntimeError::kOk);
    assert(runtime.state() == RuntimeState::kTransferStarting);
    assert(!runtime.ble_should_be_enabled());

    assert_error(runtime.mark_transfer_started(true), RuntimeError::kOk);
    assert(runtime.state() == RuntimeState::kTransferring);
    assert(runtime.ble_should_be_enabled());

    assert_error(runtime.finish_transfer(), RuntimeError::kOk);
    assert(runtime.state() == RuntimeState::kRunning);
    assert(!runtime.ble_should_be_enabled());

    assert_error(runtime.begin_shutdown(), RuntimeError::kOk);
    assert(runtime.state() == RuntimeState::kStopping);
    assert_error(runtime.complete_shutdown(), RuntimeError::kOk);
    assert(runtime.state() == RuntimeState::kStopped);
    assert(!runtime.ble_should_be_enabled());
}

void test_storage_failure_keeps_runtime_degraded_and_blocks_transfer() {
    RuntimeCoordinator runtime;
    assert_error(runtime.begin_boot(), RuntimeError::kOk);
    assert_error(runtime.mark_platform_ready(), RuntimeError::kOk);
    assert_error(runtime.mark_storage_result(false), RuntimeError::kOk);
    assert(!runtime.storage_ready());

    // A built-in fallback may still be rendered when persistent storage fails.
    assert_error(runtime.mark_display_result(true), RuntimeError::kOk);
    assert_error(runtime.enter_running(), RuntimeError::kOk);
    assert(runtime.state() == RuntimeState::kRunningDegraded);
    assert(!runtime.ble_should_be_enabled());
    assert_error(runtime.request_transfer(), RuntimeError::kStorageUnavailable);
    assert(!runtime.ble_should_be_enabled());
}

void test_display_failure_keeps_ble_off_and_blocks_transfer() {
    RuntimeCoordinator runtime;
    assert_error(runtime.begin_boot(), RuntimeError::kOk);
    assert_error(runtime.mark_platform_ready(), RuntimeError::kOk);
    assert_error(runtime.mark_storage_result(true), RuntimeError::kOk);
    assert_error(runtime.mark_display_result(false), RuntimeError::kOk);
    assert(!runtime.display_ready());
    assert_error(runtime.enter_running(), RuntimeError::kOk);
    assert(runtime.state() == RuntimeState::kRunningDegraded);
    assert_error(runtime.request_transfer(), RuntimeError::kDisplayUnavailable);
    assert(!runtime.ble_should_be_enabled());
}

void test_failed_transfer_start_returns_to_running_without_ble() {
    RuntimeCoordinator runtime;
    assert_error(runtime.begin_boot(), RuntimeError::kOk);
    assert_error(runtime.mark_platform_ready(), RuntimeError::kOk);
    assert_error(runtime.mark_storage_result(true), RuntimeError::kOk);
    assert_error(runtime.mark_display_result(true), RuntimeError::kOk);
    assert_error(runtime.enter_running(), RuntimeError::kOk);

    assert_error(runtime.request_transfer(), RuntimeError::kOk);
    assert_error(runtime.mark_transfer_started(false), RuntimeError::kOk);
    assert(runtime.state() == RuntimeState::kRunning);
    assert(!runtime.ble_should_be_enabled());
}

void test_invalid_transitions_are_rejected() {
    RuntimeCoordinator runtime;
    assert_error(runtime.mark_platform_ready(), RuntimeError::kInvalidState);
    assert_error(runtime.mark_storage_result(true), RuntimeError::kInvalidState);
    assert_error(runtime.mark_display_result(true), RuntimeError::kInvalidState);
    assert_error(runtime.enter_running(), RuntimeError::kInvalidState);
    assert_error(runtime.request_transfer(), RuntimeError::kInvalidState);
    assert_error(runtime.finish_transfer(), RuntimeError::kInvalidState);
    assert_error(runtime.complete_shutdown(), RuntimeError::kInvalidState);

    assert_error(runtime.begin_boot(), RuntimeError::kOk);
    assert_error(runtime.begin_boot(), RuntimeError::kInvalidState);
    assert_error(runtime.mark_display_result(true), RuntimeError::kInvalidState);
}

void test_state_names_are_stable() {
    assert(std::strcmp(watch::runtime::runtime_state_name(RuntimeState::kRunning),
                       "running") == 0);
    assert(std::strcmp(watch::runtime::runtime_error_name(RuntimeError::kOk),
                       "ok") == 0);
}

}  // namespace

int main() {
    test_healthy_boot_and_explicit_transfer();
    test_storage_failure_keeps_runtime_degraded_and_blocks_transfer();
    test_display_failure_keeps_ble_off_and_blocks_transfer();
    test_failed_transfer_start_returns_to_running_without_ble();
    test_invalid_transitions_are_rejected();
    test_state_names_are_stable();
    return 0;
}
