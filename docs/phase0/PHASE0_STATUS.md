# Phase 0 status — firmware foundation

Baseline architecture: ESP32-C3 Smart Watch Firmware Architecture & Technical Specification v2.3.

Repository: Quan285001/esp32_c3_very_simple_smart_watch.

Firmware is being developed from scratch in this repository. The old firmware repository is not a source dependency and must not be copied into this project.

## Phase gates

| Work item | Status | Evidence / exit condition |
|---|---|---|
| P0-A — board, flash and strapping checks | BLOCKED | Requires physical board measurements and boot logs; see HARDWARE_PREFLIGHT.md and HARDWARE_BOOT_CHECKLIST.md. The user asked to be reminded when the flash ID check becomes necessary. |
| P0-A2 — centralized board configuration | PLANNED | Define main/include/board_config.h as the single source of truth for board identity, GPIO assignments, display dimensions and bus parameters. Keep proposed pin values explicitly provisional until P0-A hardware checks pass. See BOARD_CONFIGURATION.md. |
| P0-B — ESP-IDF + Arduino framework smoke test | BUILD PASS / HARDWARE INCOMPLETE | CI build passed on commit 463f643c181a433e80530f081f80ff9e4a379c46. Actual board boot, M0/M1 runtime heap values and repeated resets remain untested. |
| P0-C — GC9A01/display driver and buffer benchmarks | PREPARED / HARDWARE BLOCKED | Benchmark plan is in DISPLAY_BENCHMARK.md. No driver has been selected and no physical timing is claimed. |
| P0-D — frontend WFS v1 schema/exporter audit | INITIAL AUDIT PASS / CONTRACT INCOMPLETE | Initial source map is in WFS_V1_AUDIT.md; firmware-side compatibility remains unverified. Wave/background and chunk-size regression tests were added. |
| P0-E — integration and Phase 0 acceptance | NOT STARTED | Requires P0-A through P0-D evidence and explicit review of unresolved risks. |

## P0-B CI evidence

- GitHub Actions run 46155634557 passed on commit 463f643c181a433e80530f081f80ff9e4a379c46.
- Job: build-esp32c3. Configure and build step: success.
- Build environment: ESP-IDF 5.3.2 container with Arduino-ESP32 3.1.2 managed component.
- The smoke-test source logs chip model/revision/core count and memory snapshots M0 (before Arduino) and M1 (after Arduino), then suspends app_main's task.
- The latest CI build is compile evidence only. It does not prove the app boots or that heap readings are correct on the physical board.
- The generated build currently uses ESP-IDF's default 2 MB flash-size setting. This is not a measurement of the user's board. Do not flash until P0-A reads the actual flash JEDEC ID/capacity and the flash-size/partition configuration is reconciled.

## P0-B memory checkpoints

Each snapshot records free 8-bit heap, largest free 8-bit block, minimum free 8-bit heap, free DMA-capable heap and app_main stack high-water mark in bytes. Values are observations, not pass/fail thresholds; thresholds must be established from measurements and the v2.3 memory budget.

## P0-C benchmark scope

- B1: 240×1 scanline (480 bytes RGB565).
- B2: 240×8 full-width block (3,840 bytes).
- B3: 240×16 full-width block (7,680 bytes).
- B4: 32×32 tile (2,048 bytes).
- B5: 64×64 tile (8,192 bytes).
- Optional E1: 240×32 (15,360 bytes).
- Measure render time separately from SPI transfer time; record median, P95, maximum, sample count, SPI clock, heap and DMA behavior.
- Hardware timings require the actual ESP32-C3 and GC9A01. Host simulation is not a substitute.

## P0-D current findings

- Frontend uses a 16-byte WF frame header and a 64-byte WFS1 package header.
- Browser-side package builder exports RGB565 little-endian assets and uses negotiated capability fields with fallback defaults.
- WFS chunk-size reservation is validated as an integer in 1..216 before entering the transfer loop.
- The actual firmware contract cannot be verified until the new C++ decoder exists.
- Elements Water exports a frozen wave configuration when a custom background image is active; see WFS_V1_AUDIT.md and the Node regression test.
- The initial audit is not a complete compatibility contract; exact source/limit traceability and firmware-side golden-package tests remain outstanding.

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
- All board-specific GPIO and peripheral settings must be centralized in main/include/board_config.h; feature modules must consume this configuration rather than redefining pin numbers locally.
