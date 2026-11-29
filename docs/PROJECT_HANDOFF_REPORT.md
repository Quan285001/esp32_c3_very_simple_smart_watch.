# Project Handoff Report — ESP32-C3 Smart Watch

> **Purpose:** This is the portable project briefing for a new AI assistant, reviewer or contributor. It summarizes the repository state, engineering decisions, verified work, open work and future ideas.
>
> **Last checked:** 2026-11-29  
> **Repository:** `Quan285001/esp32_c3_very_simple_smart_watch.`  
> **Working branch:** `firmware/phase0-foundation`  
> **Snapshot commit when this report was first created:** `9b0238ce823fb9bb5d5c6b313ab2a8621d9e388e`
>
> **Important:** This report is a maintained summary, not a replacement for source code, test output or the detailed technical documents linked below. If a statement here conflicts with the current source, test results or a newer decision document, inspect the newer evidence and update this report.

---

## 1. Project overview

The project is a self-built **ESP32-C3 smartwatch** with an offline-first **Watch Face Studio (WFS)** web application.

The intended product direction is:
- A circular 240×240 smartwatch display using a GC9A01 panel.
- A browser-based Watch Face Studio that works offline and does not require a cloud account.
- Watch-face designs exported from the web app into a compact binary package.
- Firmware that receives, validates, stores and eventually renders those packages.
- Battery-conscious operation, bounded memory use and robust recovery from interrupted transfers or power loss.

### Repository boundary — read this first

This repository is the **new firmware project built from scratch**:

- New repository: `Quan285001/esp32_c3_very_simple_smart_watch.`
- The previous repository `Quan285001/esp32_very_simple_smart_watch.` is a **legacy reference only**.
- Do not copy its firmware implementation or treat its firmware architecture, PlatformIO setup or libraries as dependencies of this project.
- The old `platformio.ini` may be consulted only as a provisional source of hardware pin/wiring values. Those values still require physical confirmation.

### Current development phase

The project is in **Phase 0: foundation, constraints and protocol verification**.

The current firmware is not a complete smartwatch. The main branch has a framework smoke test, centralized provisional board configuration and a WFS1 package-envelope reader. Display runtime, BLE transfer, persistent storage, manifest semantic validation, renderer and power management are not yet integrated into the main firmware.

---

## 2. Hardware and development environment

### Target hardware

| Item | Current target / status |
|---|---|
| MCU board | ESP32-C3 DevKitM-1 |
| CPU | Single-core RISC-V, up to 160 MHz |
| SRAM | Approximately 400 KB internal SRAM; no PSRAM assumed |
| Display | GC9A01, 240×240, circular |
| Pixel format | RGB565, 16 bits per pixel |
| Display SPI | SCLK GPIO4, MOSI GPIO6, MISO unused, CS GPIO7 |
| Display control | DC GPIO2, reset GPIO3 |
| BOOT button | GPIO9 |
| Candidate SPI clock | 40 MHz, carried over from legacy config but not validated on this new driver |

Pin assignments are centralized in `main/include/board_config.h`. GPIO2 and GPIO9 have ESP32-C3 strapping implications; GPIO8 is also relevant to reset-time strapping checks. Do not treat the current wiring as electrically approved until the actual board and reset levels have been checked.

Hardware reference used for the provisional pin map:
- Legacy reference file: https://github.com/Quan285001/esp32_very_simple_smart_watch./blob/main/platformio.ini
- New project board configuration: `main/include/board_config.h`
- Board notes: `docs/phase0/BOARD_CONFIGURATION.md`
- Boot checklist: `docs/phase0/HARDWARE_BOOT_CHECKLIST.md`
- Preflight checklist: `docs/phase0/HARDWARE_PREFLIGHT.md`

### Framework and pinned baseline

- ESP-IDF owns application startup and the build system.
- Arduino-ESP32 is integrated as a managed ESP-IDF component.
- Arduino autostart is disabled; ESP-IDF `app_main()` owns startup.
- Initial reproducible pins: ESP-IDF 5.3.2 and Arduino-ESP32 3.1.2.
- The resolved main-branch dependency graph is committed in root `dependencies.lock`.
- The main baseline does not include the GC9A01 driver component.

These are Phase 0 prototype pins, not a permanent decision that newer versions should never be considered. Any upgrade must be an isolated, exact-version experiment with a reproducible lock and CI evidence.

### Flash-size safety — do not skip

The current CI build uses ESP-IDF's default 2 MB flash-size setting. This is **not a measurement of the user's board**.

Before flashing firmware or finalizing flash-size/partition settings:
1. Ask the user to run `esptool --chip esp32c3 -p PORT flash-id` when they have the board available.
2. Read the actual JEDEC ID and flash capacity.
3. Reconcile the measured capacity with the ESP-IDF flash configuration and partition table.
4. Complete reset/strapping and boot-mode checks.

The user does not currently have the board available and has asked not to be prompted to connect it prematurely. Do not ask for the flash-ID command until it is actually needed before a hardware flash/configuration decision.

---

## 3. Current repository structure

The following is the functional structure at the report's creation snapshot. It is intentionally a role-based overview, not a complete listing of every individual frontend asset or test fixture.

```text
repository-root/
├── .github/
│   └── workflows/
│       ├── firmware-build.yml
│       └── firmware-host-tests.yml
├── index.html
├── web/
│   ├── app.js
│   ├── device-compatibility.js
│   ├── styles.css
│   └── ... frontend modules/assets
├── shared/
│   └── schemas/
│       └── wfs-v1-capabilities.schema.json
├── main/
│   ├── app_main.cpp
│   ├── CMakeLists.txt
│   ├── idf_component.yml
│   ├── include/
│   │   └── board_config.h
│   └── wfs/
│       ├── wfs1_package_reader.h
│       └── wfs1_package_reader.cpp
├── tests/
│   ├── fixtures/
│   │   ├── wfs-v1-capabilities.json
│   │   ├── wfs-v1-golden.wfs
│   │   ├── wfs-v1-golden-image.wfs
│   │   ├── wfs-v1-golden-multi-image.wfs
│   │   └── ... source design fixtures
│   ├── firmware/
│   │   └── wfs1_package_reader_test.cpp
│   ├── frontend/
│   │   └── ... frontend regression tests
│   ├── helpers/
│   │   └── wfs-exporter-harness.cjs
│   └── tools/
│       └── ... golden fixture generators
├── docs/
│   ├── PROJECT_HANDOFF_REPORT.md
│   └── phase0/
│       ├── PHASE0_STATUS.md
│       ├── MEMORY_BUDGET.md
│       ├── DISPLAY_BENCHMARK.md
│       ├── WFS_V1_AUDIT.md
│       ├── WFS_JSON_PARSER_DECISION.md
│       ├── BOARD_CONFIGURATION.md
│       ├── HARDWARE_PREFLIGHT.md
│       └── HARDWARE_BOOT_CHECKLIST.md
├── long_term_vision/
│   ├── README.md
│   ├── IDEA_TEMPLATE.md
│   └── rendering/
│       ├── RENDER-001-shared-javascript-watch-face.md
│       └── FONT-001-shared-bitmap-font-assets.md
├── CMakeLists.txt
├── sdkconfig.defaults
├── dependencies.lock
└── README.md
```

### Main directories and files

| Path | Responsibility |
|---|---|
| `index.html` | Entry point for the static Watch Face Studio frontend. |
| `web/` | Browser-side UI, watch-face model/compatibility, export and transfer logic. Plain HTML/CSS/JavaScript; no React/Vue/Vite build pipeline is required. |
| `shared/schemas/` | Shared machine-readable contracts, including the WFS v1 CAPABILITIES schema. |
| `main/app_main.cpp` | Current ESP-IDF application entry point; initializes Arduino and records early memory snapshots for the Phase 0 smoke test. |
| `main/include/board_config.h` | Central source of provisional board pins, display geometry and candidate SPI clock. Feature modules should consume it rather than redeclare pin numbers. |
| `main/wfs/wfs1_package_reader.*` | Allocation-free WFS1 outer-envelope parser and integrity checker. It does not yet validate JSON manifest semantics. |
| `tests/fixtures/` | Canonical CAPABILITIES and exporter-generated binary packages used by regression tests. |
| `tests/firmware/` | Portable C++ host tests for firmware-side logic. |
| `tests/frontend/` | Node-based frontend regression tests. |
| `docs/phase0/` | Detailed specifications, acceptance criteria, source audits and current Phase 0 status. |
| `long_term_vision/` | Future ideas kept separate from the active Phase 0 implementation plan. |
| `dependencies.lock` | Exact resolved dependency graph for the main baseline. |

The structure is deliberately still small. Do not create layers of wrappers or split files without a concrete maintenance, testability or ownership reason.

---

## 4. Architecture and non-negotiable engineering constraints

The accepted starting point is **ESP32-C3 Smart Watch Firmware Architecture & Technical Specification v2.3**. It is a design baseline, not proof that every subsystem has been implemented or measured.

### System data path (intended)

1. User creates a watch face in the browser-based WFS.
2. The frontend validates the design and exports a WFS1 binary package.
3. The phone/browser transfers the package to the ESP32-C3 over BLE.
4. Firmware validates the package envelope, manifest, layout and assets.
5. Firmware stages and verifies the new face before making it active.
6. A renderer composes the watch face and sends pixels to the GC9A01 display.

The actual BLE, storage and rendering stages are future implementation work in the main branch. Do not describe this full pipeline as currently working.

### Memory and rendering

- ESP32-C3 has limited internal SRAM and no PSRAM is assumed.
- Do not default to a full 240×240 RGB565 framebuffer (115,200 bytes) without a measured justification.
- The intended renderer is tile/scanline based, with bounded buffers.
- Measure free heap, largest free block, minimum free heap, DMA-capable heap and task stack high-water marks at defined lifecycle checkpoints.
- Rendering time and SPI transfer time must be measured separately.
- A successful compile is not a performance result.

### Display and DMA ownership

A GC9A01 driver candidate was explored on a separate branch, not adopted into the main baseline.

- Candidate component: `espressif/esp_lcd_gc9a01: 2.0.4`.
- Isolated branch: `experiment/gc9a01-panel-init`.
- The probe compiles/links panel initialization and an optional 64×64 RGB565 color-transfer path.
- The probe is disabled by default.
- No physical panel initialization, visible pixel output, callback timing, DMA runtime behavior or SPI throughput has been proven.

The intended DMA buffer ownership rule is:

`FREE → COMPOSING → IN_FLIGHT → FREE`

A buffer must not be reused until the driver completion callback confirms the transfer has completed. Queue-full or timeout alone is not proof that DMA has stopped reading the buffer. ISR callbacks must remain short and ISR-safe.

Do not merge the experiment branch wholesale. Any adoption must be a deliberate minimal port onto the current foundation branch after hardware validation.

### BLE and transfer reliability (design constraints)

The intended transfer protocol uses Stop-and-Wait:
- The device advertises its actual supported chunk size.
- Browser-side chunk size must be an integer from 1 to 216 bytes.
- Encoded data frames include an 8-byte transfer/index prefix.
- Retries must retransmit the same sequence/frame.
- Duplicate sequence with identical bytes must not write the data twice; resend the previous ACK.
- Same sequence with different bytes is a protocol error.
- Out-of-order frames must request the expected sequence.
- ACK should mean that the chunk has been successfully written to staging and is considered stored, not merely queued in RAM.
- Retry exhaustion ends the session without damaging the currently active face.

Current frontend behavior observed in the audit: it retries the same encoded frame up to 3 attempts and waits 8 seconds per ACK. These are current source values, not yet proven optimal on a real phone/device pair.

Bluetooth should be OFF after the boot terminal completes for battery safety. Do not leave BLE enabled by default after boot.

### Safe package application and recovery

Intended flow:
1. Receive into staging.
2. Flush and close staging.
3. Verify the staged package.
4. Prepare the inactive A/B slot.
5. Write/copy and verify the destination.
6. Update active metadata only after successful verification.
7. Apply the new face.

A built-in fallback face must remain available independently of LittleFS if both face slots become invalid. Power-loss safety must be tested on hardware; host simulation alone is not sufficient proof.

### Scope discipline

- Stability and recoverability take priority over speed.
- Do not freeze or change the WFS binary contract casually.
- Do not add a general-purpose framework/library merely because it is popular.
- Keep candidate experiments isolated until they have evidence.
- Hardware-only checks remain **BLOCKED** until physically performed.
- Do not claim physical hardware tests, screen output or measured runtime behavior without evidence.

---

## 5. Work completed and evidence

This section distinguishes implementation from verification. CI build success does not prove that code works on the physical board.

### 5.1 Frontend and WFS v1 CAPABILITIES contract

**Implemented:**
- A strict JSON Schema for the WFS v1 CAPABILITIES response at `shared/schemas/wfs-v1-capabilities.schema.json`.
- A runtime validator in `web/device-compatibility.js`.
- The WFS frontend handshake validates the received CAPABILITIES response and fails closed if it is malformed or the validator is unavailable.
- The frontend uses negotiated limits instead of permissive fallback values.
- A canonical valid CAPABILITIES fixture is checked in.
- Tests cover missing/unknown fields, types, ranges and cross-field contradictions.

**Important contract details:**
- 15 required fields: `v, upload, pid, cw, ch, cs, bw, bh, obj, assets, json, img, stage, el, wc`.
- Current WFS v1 exporter profile is 240×240 circular.
- Unknown fields are rejected.
- Zero capacities have explicit meanings; missing fields must not be silently replaced by permissive defaults.
- Cross-field constraints tie image support, image element code, bitmap dimensions and asset count together; weather-condition support requires the weather element code.

**Evidence recorded in project history:**
- Frontend CI passed 12/12 tests after CAPABILITIES contract integration (run [46213185646](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46213185646)).
- The frontend suite later expanded with golden package tests and passed 18/18 (run [46214696871](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46214696871)).

These run IDs are historical evidence recorded in the project status at report creation. Check the live Actions page for newer runs before relying on them as the latest state.

### 5.2 Exporter-generated WFS1 golden packages

Three binary fixtures were generated through the **actual browser exporter** (`buildWfsPackage()`) using a test harness, rather than by writing an unrelated second packer.

| Fixture | Total bytes | Manifest bytes | Layout bytes | Asset-data bytes | Header asset count |
|---|---:|---:|---:|---:|---:|
| `wfs-v1-golden.wfs` | 943 | 277 | 602 | 0 | 0 |
| `wfs-v1-golden-image.wfs` | 1,070 | 478 | 520 | 8 | 1 |
| `wfs-v1-golden-multi-image.wfs` | 1,778 | 705 | 993 | 16 | 2 |

The two-image fixture includes a second asset at offset 8, so tests can exercise non-zero asset offsets. The source design fixtures are also checked in.

### 5.3 C++ WFS1 package-envelope reader

**Implemented:**
- `main/wfs/wfs1_package_reader.h`
- `main/wfs/wfs1_package_reader.cpp`
- `tests/firmware/wfs1_package_reader_test.cpp`

The reader:
- Parses the 64-byte WFS1 header.
- Checks magic, format version, header size and reserved fields.
- Checks header CRC32.
- Checks section and payload lengths.
- Verifies the payload SHA-256 through an injected callback.
- Returns non-owning pointers/lengths for manifest, layout and asset-data sections.
- Does not allocate a full copy of the package.

**Not implemented in this reader yet:**
- JSON manifest parsing or semantic validation.
- Layout JSON hash validation.
- Per-asset SHA-256 validation.
- Asset ID uniqueness and asset offset/range/overlap checks.
- Manifest asset-count consistency checks.
- BLE, storage or renderer integration.

**Verification recorded:**
- Strict C++17 host test command uses `-Wall -Wextra -Werror -pedantic` and OpenSSL for the test SHA-256 callback.
- Host tests passed against all three golden packages and malformed envelope/header cases (run [46214942998](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46214942998)).
- ESP-IDF build after adding the reader to the component passed (run [46214942919](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46214942919)).

### 5.4 Framework smoke test and board configuration

**Implemented:**
- ESP-IDF + Arduino-ESP32 managed-component startup prototype.
- Arduino autostart disabled.
- Centralized provisional pin map and display settings in `main/include/board_config.h`.
- Compile-time validation for active GPIO range and duplicate pin assignments, with `-1` representing unused MISO.
- `app_main.cpp` logs chip details and memory checkpoints:
  - M0: before Arduino initialization.
  - M1: after Arduino initialization.
- It then suspends the smoke-test task rather than falling through or busy-looping.

**Verification:** CI compile/link passes are recorded in `docs/phase0/PHASE0_STATUS.md`. The code has not yet been booted on the physical board, so actual M0/M1 heap values and reset behavior are unknown.

### 5.5 Display driver investigation

- The Espressif GC9A01 component 2.0.4 has been tested on an isolated experiment branch at compile/link level.
- The experiment uses explicit SPI settings rather than blindly using a convenience macro that hardcodes a different clock/queue configuration.
- The panel probe has a conservative buffer-lifetime strategy: on timeout it retains the in-flight buffer and resources rather than freeing memory that DMA might still read.
- The branch has its own dependency lock because its dependency graph differs from the main baseline.

**Status:** isolated compile/link PASS; physical runtime test BLOCKED. The driver is still a candidate, not selected.

### 5.6 Long-term idea workspace

The repository has `long_term_vision/`, separated from the active Phase 0 roadmap.

- `RENDER-001`: investigate whether one JavaScript watch-face source can run in both browser and ESP32 environments through separate runtimes/adapters.
- `FONT-001`: investigate `lv_font_conv` for shared compact bitmap-font assets and glyph metrics between web and ESP32.

Both are HIGH long-term importance, LOW current priority, and status IDEA. Neither has been approved for implementation. Do not add an embedded JavaScript engine, LVGL or a font conversion runtime to Phase 0 because these ideas exist.

---

## 6. Current open work and next steps

### Immediate next task — implement the WFS1 manifest validator

The most recent decision document is `docs/phase0/WFS_JSON_PARSER_DECISION.md`.

**The parser has NOT been implemented yet.** The current C++ reader only validates the outer package envelope and payload digest. The next engineering task is to prototype a bounded, forward-only JSON reader for the manifest.

The recorded prototype decision is:
- Input is a non-owning byte span; do not assume NUL termination.
- No heap allocation in the parser.
- Caller-owned bounded scratch memory.
- Fixed, checked nesting depth.
- Incremental parsing of top-level fields and asset records; do not build a JSON DOM or copy the manifest.
- Reject malformed JSON, invalid UTF-8, malformed escapes, duplicate required keys, trailing non-whitespace bytes and excessive nesting.
- Validate package/schema versions and required manifest fields.
- Verify layout SHA-256 and per-asset SHA-256 through the injected hash callback model.
- Validate unique asset IDs, media type/encoding, dimensions, byte length and overflow-safe arithmetic.
- Validate offsets relative to the asset-data region, bounds and overlap.
- Require the manifest asset count to match the WFS1 header asset count.
- Allow multiple layout objects to reference the same deduplicated asset record.
- Do not parse or apply layout object semantics in this task.

**Important implementation caution:** The parser design is a prototype choice, not proof that a custom parser is safer than a maintained library. If the custom parser becomes too complex or fragile, compare a maintained parser such as ArduinoJson with an explicit memory cap and measured allocation behavior.

### Required tests before integration

Add host tests for:
1. All three current golden packages.
2. Valid whitespace and escaped strings.
3. Missing/duplicate required keys and wrong JSON types.
4. Unknown media type or encoding.
5. Invalid hash length/hex, wrong layout hash and wrong per-asset hash.
6. Duplicate asset IDs.
7. Zero dimensions, multiplication overflow and byte-length mismatch.
8. Out-of-range and overlapping asset regions.
9. Header/manifest asset-count mismatch.
10. Truncated JSON, invalid escapes, invalid UTF-8, trailing garbage and excessive nesting.
11. Caller scratch/descriptor capacity too small.
12. Valid repeated references to a deduplicated asset ID.

When mutating a golden package for inner-manifest tests, recompute the outer payload SHA-256 and header CRC32; otherwise the envelope reader will reject the package before the semantic parser is reached.

### Suggested sequence after the manifest validator

The order below is a proposed roadmap, not permission to skip acceptance gates:

| Order | Work | Exit condition |
|---:|---|---|
| 1 | Implement bounded manifest parser | Strict host tests pass; no heap allocation; bounded depth/scratch behavior documented. |
| 2 | Verify hashes and asset table | Layout/per-asset hashes, offsets, ranges, overlap and count consistency all covered by tests. |
| 3 | Integrate parser with package reader | Failure leaves output structures empty; all host tests still pass. |
| 4 | Run ESP-IDF build and review | Main baseline CI passes; no new project-source warnings or unexplained regressions. |
| 5 | Finish frontend WFS contract audit | All exporter limits and actual wire behavior have source references and tests. |
| 6 | Complete remaining Phase 0 source/technology gates | Framework, display and protocol choices have explicit evidence and unresolved risks. |
| 7 | Hardware preflight and measurements | Only when the board is available: flash ID, strapping, boot, display, memory and SPI tests. |
| 8 | Phase 0 acceptance review | All required gates have evidence; hardware-only items are not falsely marked complete. |

Do not wire the manifest validator into BLE transfer or persistent storage until its host semantics are robust.

---

## 7. Known blockers and unverified assumptions

These are important for any AI reviewer to preserve.

### Hardware is currently unavailable

The user does not currently have the board available and does not want to connect it yet. Continue source-level implementation, host tests, static checks and CI builds.

Explicitly BLOCKED / NOT TESTED ON HARDWARE:
- Actual flash JEDEC ID and flash capacity.
- GPIO2/GPIO8/GPIO9 reset-time strapping levels.
- Physical boot and repeated-reset behavior.
- Actual M0/M1 heap readings and runtime stack high-water.
- GC9A01 panel initialization and visible pixel output.
- SPI clock stability and real transfer throughput.
- Panel-IO completion callback behavior and DMA buffer ownership on the target.
- Runtime BLE connection, MTU negotiation, retries and transfer timing.
- Filesystem capacity, flush/durability behavior and power-loss recovery.
- Actual memory peak during receive, verify and apply.
- Battery/sleep behavior.

### Display driver is not selected

The GC9A01 2.0.4 branch is a compile/link experiment only. Do not call it a proven display solution or merge it wholesale.

### WFS firmware contract is incomplete

The frontend CAPABILITIES schema/validator and golden packages exist. The C++ firmware has only the outer WFS1 reader. Manifest semantic validation and later layout validation are still open.

### Flash configuration is provisional

The CI default flash size is not the user's physical flash measurement. Do not flash or finalize partitions until the flash ID is known.

### Source audit vs runtime behavior

Some frontend behavior is source-inspected or covered by tests but has not been pixel-tested or exercised against a real watch. Keep those evidence levels separate.

---

## 8. Long-term ideas — deliberately not current tasks

| ID | Idea | Status | Importance | Current priority | Earliest sensible time |
|---|---|---|---|---|---|
| RENDER-001 | Shared JavaScript watch-face source for web and ESP32 | IDEA | HIGH | LOW | After Phase 0, WFS v1 contract and renderer baseline are stable |
| FONT-001 | Shared bitmap-font assets using a tool such as `lv_font_conv` | IDEA | HIGH | LOW | After Phase 0 and WFS asset contract are stable |

### RENDER-001 — shared JavaScript

The concept is to use one JavaScript watch-face source with separate browser and embedded runtimes/adapters. No engine, drawing API, sandbox or firmware architecture has been selected. The idea requires an isolated representative-face prototype and real ESP32-C3 memory/execution measurements before it can be considered.

### FONT-001 — shared bitmap fonts

The concept is to generate a compact, versioned bitmap-font asset with glyph metrics that both the web preview and ESP32 can consume. `lv_font_conv` is a candidate build-time converter, not a renderer. This does not imply that LVGL must be added.

**Rule:** Ideas in `long_term_vision/` do not automatically enter the active roadmap. Do not change Phase 0 scope, firmware architecture or WFS v1 asset format for these ideas without an explicit feasibility review and approval.

---

## 9. Collaboration rules for another AI

The next AI should work as a technical reviewer and implementation partner, not as an automatic code generator.

### Required behavior

1. **Inspect the current repository before proposing changes.** Use the current branch and current file contents; do not assume this report is newer than the code.
2. **Continue from the current state.** Do not redo completed work or create parallel implementations without first explaining why.
3. **Do not use the old firmware repository as a code base.** It is a limited hardware-reference source only.
4. **Preserve evidence distinctions:** source-inspected, host-tested, CI-built, physically tested and measured are different states.
5. **Work in bounded steps.** State the purpose, scope, affected files and acceptance criteria before substantial changes.
6. **After implementation, run the relevant tests/builds.** Inspect the changes for omissions and regressions, fix failures and rerun affected checks.
7. **Report PASS / FAIL / INCOMPLETE / BLOCKED honestly.** Never claim hardware testing without physical evidence; never claim zero defects.
8. **Keep documentation current.** Update this handoff report and the detailed phase document whenever a meaningful implementation, decision, test result or blocker changes.
9. **Do not expand Phase 0 with long-term ideas.**
10. **Explain major architectural changes before making them.** The project owner permits sensible restructuring when justified, but changes must solve a real problem, preserve interfaces where practical, update documentation and be tested.
11. **Keep code approachable.** Use clear file names and centralize settings that are genuinely shared. Avoid premature abstraction and needless file fragmentation.
12. **Do not ask the user to connect the board prematurely.** Hardware requests should be made only when the next acceptance gate genuinely requires them.

### Suggested prompt for the receiving AI

> You are joining an existing ESP32-C3 Smart Watch project. First inspect the current branch and the key documents linked in this report. Treat this report as a navigation guide, not as unquestionable truth: verify important claims against current source and CI.
>
> The new firmware is being built from scratch in this repository. Do not copy firmware from the legacy repository. The current phase is Phase 0. The next planned task is to implement and rigorously host-test the bounded WFS1 manifest parser described in `docs/phase0/WFS_JSON_PARSER_DECISION.md`. That parser is a design decision only; it does not exist yet.
>
> Before coding, summarize the current state you verified, identify any discrepancies with this report, and propose a small implementation plan with affected files and acceptance criteria. Then proceed in bounded steps, run strict host tests and the ESP-IDF CI build, inspect for regressions, and update the relevant documentation. Keep hardware-only claims marked BLOCKED until the actual board is tested. Preserve the distinction between the main baseline and isolated experiments.

---

## 10. Key documents and repository links

- [Repository root](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./tree/firmware/phase0-foundation)
- [Phase 0 status](./phase0/PHASE0_STATUS.md)
- [WFS v1 source audit](./phase0/WFS_V1_AUDIT.md)
- [WFS JSON parser decision](./phase0/WFS_JSON_PARSER_DECISION.md)
- [Display benchmark plan](./phase0/DISPLAY_BENCHMARK.md)
- [Memory budget plan](./phase0/MEMORY_BUDGET.md)
- [Board configuration](./phase0/BOARD_CONFIGURATION.md)
- [Hardware preflight](./phase0/HARDWARE_PREFLIGHT.md)
- [Hardware boot checklist](./phase0/HARDWARE_BOOT_CHECKLIST.md)
- [Long-term idea index](../long_term_vision/README.md)
- [Isolated GC9A01 experiment branch](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./tree/experiment/gc9a01-panel-init)

---

## 11. Update policy for this report

This file is intended to remain the project's portable handoff document.

Update it when one or more of these events occur:
- A meaningful implementation step is completed or reverted.
- A design/architecture/library decision changes.
- A test suite or CI workflow is added, changed or obtains a new meaningful result.
- A blocker is resolved or a new blocker is discovered.
- The project moves to a new phase or the next-task priority changes.
- The repository structure changes in a way that affects navigation.

For each update:
1. Change **Last checked** and the snapshot commit once the resulting commit is known.
2. Update the relevant status and evidence; do not merely append a new success claim.
3. Keep historical experiment results distinguishable from current main-branch results.
4. Remove or revise obsolete next steps.
5. Keep this document concise enough to hand to another AI, while leaving detailed technical reasoning in the linked phase documents.

**Update cadence:** maintain this file at meaningful project milestones and at the end of a work session that changes the implementation, decisions or verification state. It is not an automatically live dashboard; GitHub shows the latest committed version.
