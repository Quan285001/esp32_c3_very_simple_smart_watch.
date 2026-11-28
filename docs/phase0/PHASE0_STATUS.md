# Phase 0 status — firmware foundation

Baseline architecture: ESP32-C3 Smart Watch Firmware Architecture & Technical Specification v2.3.

Repository: Quan285001/esp32_c3_very_simple_smart_watch.

Firmware is being developed from scratch in this repository. The old firmware repository is not a source dependency and must not be copied into this project.

## Phase gates

| Work item | Status | Evidence / exit condition |
|---|---|---|
| P0-A — board, flash and strapping checks | BLOCKED | Requires physical board measurements and boot logs; see HARDWARE_PREFLIGHT.md and HARDWARE_BOOT_CHECKLIST.md. The user asked to be reminded when the flash ID check becomes necessary. |
| P0-A2 — centralized board configuration | IMPLEMENTED / BUILD PASS / HARDWARE PENDING | `main/include/board_config.h` now centralizes the provisional ESP32-C3 DevKitM-1 pin map, display dimensions, RGB565 format and candidate SPI clock. Compile-time checks cover duplicate/out-of-range active GPIOs. The smoke test logs the selected configuration. CI passed on commit `04c7d43`; physical strap/reset and wiring checks remain blocked. See BOARD_CONFIGURATION.md. |
| P0-B — ESP-IDF + Arduino framework smoke test | BUILD PASS / HARDWARE INCOMPLETE | Initial CI build passed on commit `463f643c181a433e80530f081f80ff9e4a379c46`; latest build including `board_config.h` passed on commit `04c7d43b4fbedde4c17db756323f0b01d20d44b3` (run [46163297377](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46163297377)). Actual board boot, M0/M1 runtime heap values and repeated resets remain untested. |
| P0-C — GC9A01/display driver and buffer benchmarks | ISOLATED BUILD PASS / HARDWARE BLOCKED | `espressif/esp_lcd_gc9a01` 2.0.4 compiles and links in an isolated ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 probe (experiment commit `1b407d3`; run [46162386073](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46162386073)). The probe function is not called; no panel initialization, pixels, callback behavior, DMA lifetime or timing has been tested. Driver remains a candidate, not selected. See DISPLAY_BENCHMARK.md. |
| P0-D — frontend WFS v1 schema/exporter audit | INITIAL AUDIT PASS / CONTRACT INCOMPLETE | Initial source map is in WFS_V1_AUDIT.md; firmware-side compatibility remains unverified. Wave/background and chunk-size regression tests were added. |
| P0-A3 — library and technology audit | IN PROGRESS — SOURCE AUDIT + ISOLATED GC9A01 BUILD | Current release and manifest checks plus the isolated GC9A01 compile/link result are recorded below. The exact transitive dependency lock is not committed in the experiment branch; no dependency upgrade or display-driver selection has been approved. Hardware benchmarks remain outstanding. |
| P0-E — integration and Phase 0 acceptance | NOT STARTED | Requires P0-A through P0-D evidence and explicit review of unresolved risks. |

## P0-B CI evidence

- GitHub Actions run 46155634557 passed on commit 463f643c181a433e80530f081f80ff9e4a379c46.
- Job: build-esp32c3. Configure and build step: success.
- Build environment: ESP-IDF 5.3.2 container with Arduino-ESP32 3.1.2 managed component.
- The smoke-test source logs chip model/revision/core count and memory snapshots M0 (before Arduino) and M1 (after Arduino), then suspends app_main's task.
- The latest CI build is compile evidence only. It does not prove the app boots or that heap readings are correct on the physical board.
- The generated build currently uses ESP-IDF's default 2 MB flash-size setting. This is not a measurement of the user's board. Do not flash until P0-A reads the actual flash JEDEC ID/capacity and the flash-size/partition configuration is reconciled.


## P0-A3 library and technology audit

### P0-A3 initial audit findings — checked 2026-11-28

This is a source/manifest review only. It is not a build, runtime, memory or performance comparison.

#### Platform and framework

| Candidate | Verified source facts | Assessment |
|---|---|---|
| Existing ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 | Arduino 3.1.2 component manifest declares ESP-IDF `>=5.3,<5.4` and lists ESP32-C3 as a target. This matches the current CI pair. | KEEP as the reproducible baseline until a replacement passes an isolated CI build. |
| ESP-IDF 5.5.6 + Arduino-ESP32 3.3.12 | Espressif release notes list ESP-IDF 5.5.6; Arduino 3.3.12 release is based on ESP-IDF 5.5.5. Its component manifest declares `>=5.3,<6.2`. | Candidate for a controlled upgrade experiment. Pair exact release versions and verify Component Manager resolution; do not infer support solely from a broad manifest range. |
| ESP-IDF 6.1.1 + Arduino-ESP32 4.0.0 | Both have stable releases dated November 2026. Arduino 4.0.0 release notes state it is based on ESP-IDF 6.1.1; its component manifest declares `>=5.3,<6.2`. | Candidate, but higher migration risk because this crosses both major framework versions. DEFER until the 5.5.x candidate is built or a concrete requirement justifies it. |

Official references:
- ESP-IDF release notes: https://release-notes.espressif.com/
- ESP-IDF 6.1.1 release: https://github.com/espressif/esp-idf/releases/tag/v6.1.1
- Arduino-ESP32 releases: https://github.com/espressif/arduino-esp32/releases
- Arduino 3.1.2 component manifest: https://github.com/espressif/arduino-esp32/blob/3.1.2/idf_component.yml
- Arduino 3.3.12 component manifest: https://github.com/espressif/arduino-esp32/blob/3.3.12/idf_component.yml
- Arduino 4.0.0 component manifest: https://github.com/espressif/arduino-esp32/blob/4.0.0/idf_component.yml

Espressif's guidance recommends a current stable release for production and notes that major-version upgrades can require code changes and retesting. The current prototype pin is not automatically the long-term choice, but neither is the newest major version automatically the best choice.

#### GC9A01 display driver

| Candidate | Verified source facts | Assessment |
|---|---|---|
| Espressif `espressif/esp_lcd_gc9a01` 2.0.4 | Component manifest declares ESP-IDF `>=5.2`, depends on `cmake_utilities: 0.*`, and the component CMake file requires `esp_lcd` plus private `driver`. Source supports RGB565 (16 bpp) and calls `esp_lcd_panel_io_tx_color()` for pixel transfer. | KEEP as first candidate for isolated build/source review. Manifest-level IDF compatibility includes the current 5.3.2 baseline, but this is not proof that the full dependency graph builds in this repository. |
| `espp/display_drivers` GC9A01 | Not yet audited to the same level. | DEFER. |
| TFT_eSPI / LovyanGFX | Not yet audited against the current ESP-IDF component architecture and target workload. | DEFER; do not add unless a measured or integration advantage is demonstrated. |

Official references:
- Component Registry: https://components.espressif.com/components/espressif/esp_lcd_gc9a01
- Component manifest: https://github.com/espressif/esp-bsp/blob/master/components/lcd/esp_lcd_gc9a01/idf_component.yml
- Driver source: https://github.com/espressif/esp-bsp/blob/master/components/lcd/esp_lcd_gc9a01/esp_lcd_gc9a01.c
- Driver usage example: https://github.com/espressif/esp-bsp/blob/master/components/lcd/esp_lcd_gc9a01/README.md

The driver submits pixel data through the ESP-IDF panel-IO color-transfer API. The application must follow the exact panel-IO buffer-lifetime and completion-callback contract; a successful return from the panel draw function is not proof that the source buffer can be reused. Callback registration, callback context, queue-full recovery and error handling still need a minimal prototype and API-level verification.

#### Isolated GC9A01 build result — 2026-11-28

- Experiment branch: `experiment/esp-lcd-gc9a01-2.0.4`.
- Tested commit: `1b407d3ab3427276bf13af07199c7b64a8fffe42`.
- CI run: [46162386073](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46162386073), job `build-esp32c3`, configure/build step succeeded.
- Exact direct component pin: `espressif/esp_lcd_gc9a01: 2.0.4`; baseline pair: ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2.
- The probe includes `esp_lcd_gc9a01.h` and references `esp_lcd_new_panel_gc9a01()` so the public C++ API and factory symbol are compile/link checked. The probe function is deliberately never called.
- Component Manager generated the root `dependencies.lock` during CI, but the repository's root `.gitignore` currently ignores that file. Exact transitive dependency versions are therefore not preserved in Git. Before accepting the dependency, remove that ignore rule and commit the generated lock file.
- The experiment branch was created from an earlier baseline and has diverged from `firmware/phase0-foundation`. Keep it isolated; do not merge its commits wholesale. Its CI result is evidence for the candidate only.
- Result: **BUILD/LINK PASS; PANEL INIT, DISPLAY OUTPUT, DMA CALLBACK, BUFFER LIFETIME AND PERFORMANCE NOT TESTED.**

#### Remaining audit work

- Run isolated CI builds for exact framework pairs before changing the baseline. Do not upgrade ESP-IDF and Arduino independently in the same experiment.
- Repeat the GC9A01 build from a clean experiment based on the latest baseline, capture and commit the resolved dependency lock (if supported by the selected Component Manager workflow), and record all transitive versions.
- Inspect the panel-IO callback contract against the selected ESP-IDF release and design a safe buffer-release path.
- Audit BLE/GATT, filesystem, image decoding and parser choices when their actual requirements are specified; do not add unused libraries speculatively.
- Physical memory, SPI throughput, display correctness and reset behavior remain BLOCKED until the actual board is available.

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


## Long-term development planning — outside Phase 0

This is a parallel documentation track, not a new Phase 0 gate and not permission to expand current firmware scope.

Workspace: `long_term_vision/`

- [x] Create the long-term idea index and management rules in `long_term_vision/README.md`.
- [x] Create the reusable idea document structure in `long_term_vision/IDEA_TEMPLATE.md`.
- [x] Record the shared JavaScript watch-face source concept as `RENDER-001`.
- [x] Link the workspace from the repository root README.
- [ ] Add future ideas only when they are meaningful enough to have their own goals, constraints and acceptance criteria.
- [ ] Review idea status, importance, current priority, dependencies and evidence when the project reaches relevant milestones.
- [ ] Promote an idea into active engineering only after an explicit feasibility and scope review; update the active roadmap and technical specifications at that point.

### Initial long-term idea: RENDER-001

- **Concept:** one JavaScript watch-face source can run in the browser and on ESP32 through separate platform runtimes and compatible drawing adapters.
- **Importance:** HIGH. **Current priority:** LOW. **Status:** IDEA.
- **Not selected:** no embedded JavaScript engine, rendering API or firmware architecture has been approved.
- **Earliest sensible research point:** after Phase 0 acceptance, WFS v1 contract audit and a stable renderer baseline.
- **Required proof:** an isolated representative-face prototype, actual ESP32-C3 memory and execution measurements, bounded/sandboxed script execution, and repeatable web-versus-firmware output comparison.
- **Current-phase rule:** do not add a JavaScript engine, alter the transfer format or restructure the firmware for this idea during Phase 0.

The vision workspace records possible futures. Phase 0 remains governed only by its existing gates and evidence.
