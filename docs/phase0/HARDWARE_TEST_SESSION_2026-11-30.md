# Hardware test session — 2026-11-30

Status: **READY FOR MCU/BOOT SMOKE TEST AFTER THE LATEST ESP-IDF CI BUILD PASSES.**
This document is a procedure, not a record of completed hardware results.

## What this firmware can test today

- ESP32-C3 chip identification and silicon revision.
- Physical Flash JEDEC ID/capacity.
- ESP-IDF boot and Arduino component initialization.
- Read-only NVS metadata session.
- LittleFS boot-selection path only if an explicit, correct partition label and mount path are configured in the build.
- Runtime Coordinator boot transitions and memory checkpoints.

## What this firmware cannot test yet

- GC9A01 initialization or visible pixel output: the display adapter is not implemented/registered.
- WFS layout rendering on the panel: Design Runtime + display pipeline is incomplete.
- BLE transfer or radio session behavior: no BLE runtime adapter exists.
- Sleep current or runtime battery life.

Do not interpret the current `RUNNING_DEGRADED` state as a board fault. The current Phase 0 firmware intentionally reports the display unavailable until a real adapter is integrated.

## 1. Identify the board before flashing

1. Disconnect the GC9A01 and other external wiring for the first test.
2. Connect the board by USB.
3. Identify the serial port in the operating system.
4. Run:

```sh
esptool --chip esp32c3 -p PORT chip-id
esptool --chip esp32c3 -p PORT flash-id
```

5. Save the complete output. Record chip model/revision, Flash manufacturer/device and capacity.
6. Compare the detected Flash capacity with the build's resolved flash-size and partition-table configuration before flashing.

Replace `PORT` with the actual serial port. Do not run `erase-flash`, do not erase NVS, and do not guess the Flash size.

## 2. Build and flash gate

- Confirm the latest Firmware build workflow for the exact branch commit is **success**.
- Build from the same branch commit locally with ESP-IDF 5.3.2.
- Check the generated partition table and flash-size setting against the measured Flash capacity.
- Only then flash the firmware. Do not use a CI flash command blindly.
- Open the serial monitor at 115200 baud.

If the CI firmware build fails, stop and resolve it before flashing.

## 3. Expected boot evidence

Capture the complete serial log. The expected checkpoints are:

- `Booting new firmware foundation: model=...`
- Board configuration and proposed GC9A01 pin report.
- SHA-256 known-answer test result.
- `M0_BEFORE_ARDUINO` memory snapshot.
- `M1_AFTER_ARDUINO` memory snapshot.
- `Arduino API smoke test passed: millis=...`
- NVS metadata result. On a clean NVS namespace, `No active-face metadata record exists yet.` is expected.
- `M2_AFTER_NVS_METADATA_LOAD` memory snapshot.
- Runtime status log with `display=unavailable` and `ble=off`.
- `Phase 0 framework + boot-selection smoke test reached M2.`

The coordinator should report `running_degraded` because the display adapter is not yet present. The current smoke path then suspends app_main intentionally.

## 4. Repeatability

With the display still disconnected:

- Perform at least five cold power-on boots.
- Perform at least five EN/reset cycles.
- Confirm each run reaches M2 without reboot loops, brownout, Guru Meditation or watchdog reset.
- Compare memory snapshots and note large unexplained variation.
- Keep all logs, including failed boots.

## 5. Display wiring preflight

Before attaching the GC9A01:

1. Power the board off.
2. Confirm the exact board and display breakout revisions.
3. Check GPIO2, GPIO8 and GPIO9 reset/strapping behavior using a safe high-impedance measurement setup.
4. Attach the display only while unpowered.
5. Repeat cold boot and BOOT/download-mode checks with the display connected.

The current firmware does not initialize the panel, so a dark display is expected and is not evidence that the panel or SPI wiring is faulty. Do not proceed to visual display testing until a GC9A01 adapter and a dedicated panel bring-up build exist.

## 6. Result record

Fill only from actual observation:

| Check | Result | Evidence |
|---|---|---|
| Board/module identity | NOT TESTED | |
| ESP32-C3 chip ID/revision | NOT TESTED | |
| Flash JEDEC ID/capacity | NOT TESTED | |
| Flash/partition configuration matched | NOT TESTED | |
| First boot reaches M2 | NOT TESTED | |
| Five cold boots | NOT TESTED | |
| Five reset cycles | NOT TESTED | |
| NVS read-only result | NOT TESTED | |
| Runtime reports degraded/display unavailable/BLE off | NOT TESTED | |
| BOOT/download mode | NOT TESTED | |
| Boot with display attached | NOT TESTED | |

Allowed results: PASS / FAIL / INCOMPLETE / BLOCKED. Attach logs and board revision for every PASS/FAIL.
