# Runtime Coordinator — lifecycle contract

Status: **IMPLEMENTED — portable state machine, host-tested; hardware services remain incomplete.**

Branch: `firmware/phase0-foundation`

## Responsibility

`main/runtime/runtime_coordinator.{h,cpp}` owns only application lifecycle policy. It does not initialize peripherals, mount filesystems, render pixels, allocate buffers, or implement BLE.

Storage, display and transfer adapters must perform their own work and report outcomes to the coordinator. This keeps the coordinator small and allows lifecycle/failure behavior to be tested on the host before every hardware adapter exists.

## Lifecycle

```text
COLD
  -> BOOTING
  -> PLATFORM_READY
  -> STORAGE_READY | STORAGE_DEGRADED
  -> DISPLAY_READY | DISPLAY_DEGRADED
  -> RUNNING | RUNNING_DEGRADED
  -> TRANSFER_STARTING
  -> TRANSFERRING
  -> RUNNING | RUNNING_DEGRADED
  -> STOPPING
  -> STOPPED
```

The coordinator rejects out-of-order transitions. A storage failure may still permit a built-in fallback face to be rendered, but it blocks transfer. A display failure leaves the runtime degraded and blocks transfer because the current product has no alternate user-facing transfer control.

## BLE policy

- BLE is OFF in every state except `TRANSFERRING`.
- `request_transfer()` only enters `TRANSFER_STARTING`; it does not enable BLE.
- The future BLE adapter must explicitly report successful session startup through `mark_transfer_started(true)`.
- A failed start returns to the previous running/degraded state without enabling BLE.
- `finish_transfer()` returns to running/degraded and makes `ble_should_be_enabled()` false.
- This is a policy gate, not a BLE implementation. No BLE controller is initialized by this module.

## Current app_main integration

The Phase 0 startup path now:
1. Starts the coordinator.
2. Initializes Arduino and marks the platform ready.
3. Runs the existing read-only NVS/LittleFS boot-selection path and reports whether persistent face storage is usable.
4. Reports display unavailable because a GC9A01 adapter is not yet registered.
5. Enters `RUNNING_DEGRADED`, logs storage/display/BLE status, and retains the temporary Phase 0 task suspend.

This is deliberate. It exercises real boot lifecycle transitions without pretending that display, rendering, BLE or a complete watch runtime already exist. The current board test can verify chip/flash identity, boot, Arduino, NVS and the coordinator log; it cannot yet validate GC9A01 output or BLE transfer.

## Verification

Host test: `tests/firmware/runtime_coordinator_test.cpp`

Coverage:
- valid boot and healthy running path;
- storage degraded fallback and transfer denial;
- display degraded path and transfer denial;
- BLE policy OFF before/after a transfer and ON only in the active transfer state;
- failed transfer startup;
- invalid transition rejection;
- orderly shutdown.

CI compiles with `-Wall -Wextra -Werror -pedantic` and runs AddressSanitizer + UndefinedBehaviorSanitizer variants.

## Next integration gates

1. Add a real display adapter and report its initialization result; do not mark display ready before SPI/panel initialization succeeds.
2. Add the Design Runtime/renderer path and ensure the active face's package/layout lifetime covers rendering.
3. Add an explicit user input/control path for transfer.
4. Add BLE adapter/session lifecycle; verify controller is not initialized or advertising after boot.
5. Add runtime task scheduling and power policy only after actual workload/timing measurements.

No board-level behavior is claimed by host tests.
