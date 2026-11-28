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

| P0-A3 — library and technology audit | PLANNED | Audit platform/library versions, maintenance, ESP32-C3 compatibility, dependencies, memory and speed before locking implementation choices. Results are recorded in this status document to avoid creating a separate file for a short audit. |

## P0-B CI evidence

- GitHub Actions run 46155634557 passed on commit 463f643c181a433e80530f081f80ff9e4a379c46.
- Job: build-esp32c3. Configure and build step: success.
- Build environment: ESP-IDF 5.3.2 container with Arduino-ESP32 3.1.2 managed component.
- The smoke-test source logs chip model/revision/core count and memory snapshots M0 (before Arduino) and M1 (after Arduino), then suspends app_main's task.
- The latest CI build is compile evidence only. It does not prove the app boots or that heap readings are correct on the physical board.
- The generated build currently uses ESP-IDF's default 2 MB flash-size setting. This is not a measurement of the user's board. Do not flash until P0-A reads the actual flash JEDEC ID/capacity and the flash-size/partition configuration is reconciled.


## P0-A3 library and technology audit

Purpose: avoid silently building on stale, incompatible or unnecessarily heavy dependencies. This is a recurring engineering gate, not a one-time search for the newest version.

### Audit scope

Review the platform and each candidate library that materially affects the firmware:

- ESP-IDF and Arduino-ESP32 component versions and their supported compatibility combinations.
- GC9A01/display driver and SPI/DMA implementation.
- Graphics/rendering helpers and image decoding.
- BLE/GATT stack and binary transfer support.
- Filesystem/storage and integrity-checking dependencies.
- JSON or binary parsing libraries, only where they are actually needed in firmware.

### Candidate comparison for the display

Initial candidates to evaluate, not pre-approved selections:

1. Espressif esp_lcd with espressif/esp_lcd_gc9a01.
2. espp/display_drivers GC9A01 implementation.
3. TFT_eSPI and LovyanGFX only if their integration cost, memory use and measurable performance justify considering them.

The renderer remains project-owned and tile/scanline based. A display driver candidate does not replace the watch-face renderer. Do not add LVGL merely for popularity; evaluate it only if the required UI scope justifies its RAM and complexity.

### Required audit record

For every candidate, record:

- Exact version/tag/commit and date checked.
- Official source/registry and release/changelog.
- Maintenance signals: recent releases, open critical issues, compatibility fixes and project activity. Do not use commit recency alone as proof of quality.
- Supported targets, ESP-IDF version range, Arduino component compatibility, compiler/toolchain requirements.
- Direct and transitive dependencies.
- Flash size, static RAM, peak heap, largest free block and stack impact where measurable.
- Runtime measurements: CPU/render time, SPI transfer time/throughput, latency and DMA behavior.
- Functional coverage, known limitations, license and security advisories where applicable.
- Build/test evidence and unresolved risks.

### Decision rules

- Newest does not automatically mean best; prefer a maintained, supported and reproducible version.
- Do not upgrade ESP-IDF and Arduino-ESP32 simultaneously without an explicit compatibility check and isolated build.
- Compare candidates using the same board, display, SPI clock, workload, compiler settings and benchmark method.
- Separate host/build evidence from physical-board evidence. Never label a library fast, lightweight or hardware-compatible based only on package download size or a successful compile.
- Keep the current known-good baseline until the alternative builds and passes the same tests. Change one major dependency at a time and retain a rollback point.
- Prefer native ESP-IDF APIs or a small project-owned module when they provide the required function with lower measured cost and acceptable maintenance burden.
- Record decisions as KEEP, REPLACE, DEFER or REJECT, with evidence and rationale.

### Phase 0 execution order

1. Capture the existing reproducible baseline: ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 and current CI build.
2. Check official compatibility/release information for supported newer ESP-IDF and Arduino-ESP32 combinations. Select one compatible pair for an isolated CI experiment; do not upgrade blindly.
3. Build the GC9A01 candidates against the selected baseline and record dependency/compile footprint.
4. Once hardware is available, run the same display benchmark suite from DISPLAY_BENCHMARK.md on each viable candidate.
5. Compare memory, speed, DMA ownership/error handling, stability and maintenance; then choose and pin versions.
6. Re-run CI and relevant regression tests after each accepted dependency change.

Current decision: **no dependency upgrade or display-driver selection is approved yet**. The existing ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 combination remains the reproducible prototype baseline only, not a claim that it is the newest or optimal combination.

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
