# Phase 0 status — firmware foundation

Baseline architecture: **ESP32-C3 Smart Watch Firmware Architecture & Technical Specification v2.3**.

Repository: Quan285001/esp32_c3_very_simple_smart_watch.

Firmware is being developed from scratch in this repository. The old firmware repository is not a source dependency and must not be copied into this project.

## Phase gates

| Work item | Status | Evidence / exit condition |
|---|---|---|
| P0-A — board, flash and strapping checks | BLOCKED | Requires physical board measurements and boot logs; see HARDWARE_BOOT_CHECKLIST.md. |
| P0-B — ESP-IDF + Arduino framework smoke test | INCOMPLETE | Initial C++ app and memory checkpoints added. Must pass pinned CI build before acceptance. |
| P0-C — GC9A01/display driver and buffer benchmarks | NOT STARTED | Begins after framework build is green; requires physical display for hardware timings. |
| P0-D — frontend WFS v1 schema/exporter audit | IN PROGRESS | Initial source map is in WFS_V1_AUDIT.md; firmware-side compatibility remains unverified. Wave/background regression fix is included in this branch. |
| P0-E — integration and Phase 0 acceptance | NOT STARTED | Requires P0-A through P0-D evidence and explicit review of unresolved risks. |

## P0-D current findings

- Frontend uses a 16-byte WF frame header and a 64-byte WFS1 package header.
- The browser-side package builder exports RGB565 little-endian assets and uses negotiated capability fields with fallback defaults.
- The WFS chunk-size reservation field is validated as an integer in 1..216 before entering the transfer loop.
- The actual firmware contract cannot be verified until the new C++ decoder exists.
- Elements Water now exports a frozen wave configuration when a custom background image is active; see WFS_V1_AUDIT.md and the Node regression test.

## P0-B CI evidence

- GitHub Actions ESP-IDF build passed on commit 5811b668155ac4ca8fda07004c7c929a9d2d0286 using ESP-IDF 5.3.2 and Arduino-ESP32 3.1.2.
- That build produced a 0x31fb0-byte application binary and reported a 0x100000-byte smallest app partition (80% partition space free).
- Important: the generated esptool command used the ESP-IDF default flash-size setting of 2 MB. This is a build default, **not a measurement of the user's board**. The firmware must not be flashed until P0-A reads the actual flash JEDEC ID/capacity and the project flash-size/partition configuration is reconciled.
- The latest smoke-test source also suspends app_main after M1 to avoid returning from Arduino's ESP-IDF component startup path; that exact revision is awaiting its own CI run.

## P0-B smoke-test checkpoints

- M0: heap snapshot before Arduino initialization.
- M1: heap snapshot after Arduino initialization.
- After M1, the smoke-test app_main task suspends itself indefinitely; it does not fall through or spin.
- Each snapshot records free 8-bit heap, largest 8-bit block, minimum free 8-bit heap, free DMA-capable heap and app_main stack high-water mark in bytes.
- The snapshot values are observations, not pass/fail thresholds. Thresholds must be established from measurements and the v2.3 memory budget.

## Framework prototype decision

- ESP-IDF is the application/build-system owner.
- Arduino-ESP32 is integrated as an ESP-IDF managed component.
- Arduino autostart is disabled; ESP-IDF app_main() owns startup.
- Initial reproducible pins: ESP-IDF 5.3.2 CI image and Arduino-ESP32 3.1.2 component.
- This is a Phase 0 prototype pin, not a permanent framework lock. Compatibility and resource use must be demonstrated by CI and hardware measurements.

## Rules

- Do not add display, BLE, storage or networking features to the smoke-test app before the framework build passes.
- Do not assume flash capacity, partition layout, DMA behavior or GPIO reset levels.
- Do not freeze the new binary watch-face format until P0-D maps the current frontend schema, exporter and WFS v1 transport.
- Mark hardware-only checks BLOCKED until tested on the actual board.
