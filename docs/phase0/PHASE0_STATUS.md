# Phase 0 status — firmware foundation

## Current integrated Phase 0 verification — 2026-12-25

The current firmware source includes the runtime/button menu, GC9A01 R1 rendering path, LittleFS/NVS-backed A/B face-install flow, and WFS v1 BLE transport. This section supersedes older historical statements below that describe these modules as not yet integrated; older entries are retained as chronological records.

- Firmware source commit: `ad7240f53de9f1fb7645b05f2011c3fb17c10e24`.
- Host regression + ASan/UBSan: PASS, workflow run [51775020997](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/51775020997).
- ESP-IDF v5.3.2 default build and configured-LittleFS variant: PASS, workflow run [51775020943](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/51775020943). Component RAM/Flash size reporting also completed.
- Frontend regression: PASS, workflow run [51791341011](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/51791341011), branch head `12ca02a`. The WFS exporter now applies the strict R1 scene validator to every package when the connected firmware advertises only `t,s` and no image support; generic WFS1 exporter fixtures remain governed by their advertised broader capabilities.
- WFS DATA frame is 240 bytes maximum (16-byte frame header + 8-byte DATA prefix + 216-byte package chunk). ATT Write Request adds 3 bytes, so the exact minimum ATT MTU is 243; NimBLE's preferred MTU remains 247. Host boundary tests cover 23/242 rejection and 243/244/247/517 acceptance.
- These CI results prove host behavior and compile/link only. No physical board boot, display appearance, LittleFS/NVS persistence, BLE phone connection, or end-to-end transfer is claimed.
- LittleFS remains deliberately configured with no auto-format. A blank/unformatted partition is not provisioned by `idf.py flash`; do not format it until an explicit first-boot policy is approved.

> Project-wide navigation and architecture map: [Project Technical Handbook](../README.md). Detailed rendering requirements and R0–R6 gates: [Rendering Engineering Reference](../handbook/RENDERING.md). This status file remains the Phase 0 gate/evidence record.

Baseline architecture: ESP32-C3 Smart Watch Firmware Architecture & Technical Specification v2.3.

Repository: Quan285001/esp32_c3_very_simple_smart_watch.

Firmware is being developed from scratch in this repository. The old firmware repository is not a source dependency and must not be copied into this project.

## Security policy update — 2026-11-29

The project now has a lightweight personal-device security policy in `docs/security/SECURITY_DESIGN.md`. Reliability, low resource use, battery life and recovery take priority over advanced hardening. The baseline keeps BLE off after boot, validates session commands and WFS packages, and preserves the active face on failure. Secure Boot V2, Flash Encryption, NVS Encryption, eFuse lockdown, signed WFS packages and complex key management are explicitly deferred. This is a policy decision, not proof that BLE/session security or hardware behavior is implemented; those checks remain part of later integration and hardware validation.

## Current source reconciliation — 2026-11-29

This note supersedes older status wording below wherever it conflicts with the current source tree.

- WFS1 envelope/JSON/manifest/layout validation, package verification, streaming source, POSIX/VFS source/writer and the ESP-IDF SHA-256 adapter are present in source.
- The maximum streaming scratch capacity is 28,480 bytes on the asserted 32-bit ESP32-C3 ABI. It is computed at compile-time from the manifest/layout buffers, I/O scratch and record-array sizeof values, then guarded by static_assert. It is **not** a runtime heap/stack measurement; target peak usage remains BLOCKED.
- LittleFS volume ownership adapter exists and disables format-on-mount-failure and grow-on-mount. Its host stub test covers registration failure, no ownership claim, idempotency and config flags. A portable read-only boot selection coordinator now maps mount/metadata/face-validation outcomes to either a validated custom slot or the built-in fallback; strict host + ASan/UBSan tests are added. The coordinator is not yet wired to real LittleFS/NVS adapters or `app_main()`, and no physical mount has been tested.
- The portable two-copy metadata store, ESP-IDF NVS backend/session and read-only app_main load are source-implemented. Physical flash persistence and power-cut recovery remain unverified.
- FacePackageStager exists as a staging/publication slice. It does not save active-face metadata or implement complete A/B activation/recovery. Its strict host + ASan/UBSan workflow passed on test-fix commit 019d8d2 (run [46283322346](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46283322346)).
- PackageView and nested views are non-owning. Backing package/source, source context/file descriptor and caller-owned workspaces must remain alive and immutable until every view is no longer used. Workspace reuse invalidates prior views.
- Package Verify tests now cover a header asset_count of 65,535 with an empty asset list in both contiguous and streaming paths, plus safe consumption of non-owning views while source/context/workspace owners are alive. Firmware host strict + ASan/UBSan passed on 019d8d2 (run [46283322347](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46283322347)).
- BLE is configured for ESP-IDF NimBLE (BLE-only, one peripheral connection, preferred MTU 247). The GATT server, WFS v1 command dispatcher, storage adapter connection and runtime-gated on-demand service now exist in source. Firmware CI for the latest integration is pending; no physical BLE test has been performed. Pairing/bonding remains deferred under the lightweight personal-device security policy.
- Rendering R1/R2 is intentionally narrowed to solid background, bundled bitmap text, filled rectangle/circle and RGB565. This is prototype scope only; the product-level pixel-parity requirement remains unchanged.

## Phase 0 storage progress
Host CI for the two-copy state machine, including strict compiler flags and ASan/UBSan, passed on final test commit `1e3cce159cd929e357cf95f8fdbeb02e0523371c` (run [46268319938](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46268319938)). The ESP-IDF 5.3.2 build including the module completed successfully on source commit `1c9070e86d6f5227a2dd04ce6fc846e036a76ae5` (run [46268315338](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46268315338)); this is compile/link evidence only. The two-copy state machine, ESP-IDF NVS backend and session/handle lifecycle helper are implemented and host/CI tested. `app_main()` now calls the session for a read-only metadata load after Arduino initialization; it does not write a default record. Real flash persistence, power-cut behavior and hardware validation remain unimplemented or unverified.


`STORAGE_DESIGN.md` defines the staging, inactive-slot publication, metadata commit and boot-recovery contract. The LittleFS mount adapter exists in `main/storage/littlefs_volume.h/.cpp` and explicitly disables auto-format. Its strict host + ASan/UBSan tests passed in [run 46273339955](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46273339955), covering ownership, idempotency, invalid paths, mount failures and no-auto-format/no-grow flags; no physical mount has been tested. The portable active-face metadata codec exists in `main/storage/active_face_metadata.h/.cpp`; it encodes a versioned 308-byte record and compares generation counters without guessing at the half-range ambiguity. Host strict + ASan/UBSan tests passed in run [46266751543](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46266751543); ESP-IDF 5.3.2 compile/link passed in run [46266494853](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46266494853). The portable two-copy metadata store state machine is now implemented in `main/storage/active_face_metadata_store.*`, with host tests for alternating writes, invalid-copy recovery, backend failures, readback corruption and generation wrap. The ESP-IDF NVS backend adapter is now implemented in `main/storage/nvs_active_face_metadata_backend.*`, with two independent keys in the dedicated `watch_face` namespace. It leaves NVS initialization and handle ownership to the application, distinguishes a missing key from read errors, uses size-query reads, enforces the canonical 308-byte record on writes, calls `nvs_commit()`, and requires a fresh handle after write/commit errors. Strict host + ASan/UBSan tests passed in [run 46269615876](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46269615876). The ESP-IDF 5.3.2 compile/link build passed in [run 46269606456](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46269606456). No physical partition, NVS persistence runtime, LittleFS runtime, full metadata-coupled staging/activation lifecycle, A/B manager or power-loss behavior is implemented or verified.

## Latest NVS backend implementation — HOST + ESP-IDF BUILD PASS

The NVS adapter is source-implemented and registered with `nvs_flash` in the firmware component. Host strict + ASan/UBSan tests passed in [run 46269615876](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46269615876), and the combined two-copy store + NVS adapter integration tests passed in [run 46269967377](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46269967377). Integration cases include alternating copies, corrupt-newest fallback and reopening after an uncertain commit. ESP-IDF 5.3.2 compile/link passed in [run 46269606456](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46269606456). Hardware runtime and flash persistence remain BLOCKED. No NVS initialization, physical flash persistence, power-cut test, or hardware validation is claimed.

## Latest NVS session lifecycle implementation — HOST + ESP-IDF BUILD PASS

Added `main/storage/nvs_metadata_session.h/.cpp`. It owns the NVS namespace handle, calls `nvs_flash_init()` once per session object, opens the `watch_face` namespace, and exposes load/save through the existing two-copy store. It explicitly returns `kRecoveryRequired` for `ESP_ERR_NVS_NO_FREE_PAGES` and `ESP_ERR_NVS_NEW_VERSION_FOUND`; it never automatically erases NVS. If a write/commit error poisons the backend, it closes and reopens the namespace before returning the original store error.

Host tests cover initialization/open lifecycle, retrying namespace open without reinitializing NVS, empty load, alternating saves, and reopen/read after uncertain commit. A follow-up explicitly verifies no `nvs_flash_erase()` call for both no-free-pages and new-version-found statuses. Strict host + ASan/UBSan passed in [run 46272907094](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46272907094); ESP-IDF 5.3.2 compile/link passed in [run 46271821872](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46271821872). The session is now integrated into `app_main()` as a read-only metadata load after Arduino initialization. ESP-IDF 5.3.2 compile/link including this integration passed in [run 46272961497](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46272961497). It does not write a default record or erase NVS. The generated CI partition table currently uses the ESP-IDF default 24 KiB NVS partition and 1 MiB factory app partition; do not treat these as final hardware sizing. Run `esptool --chip esp32c3 -p PORT flash-id` before final flash/partition selection. No physical flash behavior is claimed.

## Phase gates

| Work item | Status | Evidence / exit condition |
|---|---|---|
| P0-A — board, flash and strapping checks | BLOCKED | Requires physical board measurements and boot logs; see HARDWARE_PREFLIGHT.md and HARDWARE_BOOT_CHECKLIST.md. The user asked to be reminded when the flash ID check becomes necessary. |
| P0-A2 — centralized board configuration | IMPLEMENTED / BUILD PASS / HARDWARE PENDING | `main/include/board_config.h` centralizes the provisional ESP32-C3 DevKitM-1 pin map, display dimensions, RGB565 format and candidate SPI clock. Compile-time checks include optional MISO handling, reject duplicate/out-of-range active GPIOs and exclude GPIO12–17 (SPI flash pins). The initial physical SPI bring-up clock is 20 MHz; 40 MHz is deferred to a later benchmark. Latest main-branch CI passed on commit `4889148b87afeb41e2c241a791b12556fdc0270c` (run [46166188622](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46166188622)). Physical strap/reset and wiring checks remain blocked. See BOARD_CONFIGURATION.md. |
| P0-B — ESP-IDF + Arduino framework smoke test | BUILD PASS / HARDWARE INCOMPLETE | Latest main-branch build including centralized board configuration and MISO validation passed on commit `4889148b87afeb41e2c241a791b12556fdc0270c` (run [46166188622](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46166188622)). Actual board boot, M0/M1 runtime heap values and repeated resets remain untested. |
| P0-C — GC9A01/display driver and buffer benchmarks | ISOLATED BUILD PASS / HARDWARE BLOCKED | The isolated `experiment/gc9a01-panel-init` branch pins `espressif/esp_lcd_gc9a01` 2.0.4 and commits its resolved `dependencies.lock`. CI passed for the locked build (run [46168117108](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46168117108)), synchronized board GPIO validation (run [46168427905](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46168427905)) and the panel-init plus 64×64 RGB565 color-transfer probe build (run [46168744280](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46168744280)). The probe remains disabled by default. No physical panel initialization, visible pixels, runtime callback/DMA behavior or timing has been tested. Driver remains a candidate, not selected. See DISPLAY_BENCHMARK.md. |
| P0-D — frontend WFS v1 schema/exporter audit | WFS1 ENVELOPE + MANIFEST + LAYOUT VALIDATORS + PACKAGE VERIFY + STREAMING SOURCE IMPLEMENTED / HOST TESTS + ESP-IDF BUILD EVIDENCE RECORDED / TARGET RUNTIME PENDING | Three exporter-generated golden packages cover text-only, one-image and two-image designs. Firmware source now includes bounded JSON syntax, manifest/assets, layout semantics and Package Verify; the target-facing path uses streaming PackageSource and incremental mbedTLS SHA-256. POSIX/VFS source and staging writer are implemented, including the `O_APPEND` rejection hardening. The direct LittleFS dependency is pinned at `joltwallet/littlefs: 1.23.3` and compile/link evidence is recorded under Gate E.3. Actual LittleFS mount/read/write, target resource measurements, BLE transfer, A/B storage lifecycle, rendering and physical-board behavior remain unverified. See `WFS_V1_AUDIT.md` and `STORAGE_DESIGN.md`. |
| P0-A3 — library and technology audit | IN PROGRESS — SOURCE AUDIT + LOCKED ISOLATED BUILD | Release/manifest checks, exact transitive dependency lock and isolated GC9A01 build evidence are recorded below. The GC9A01 experiment lock and main baseline lock are now committed separately because their manifests differ. The main baseline locked build passed in run [46169467067](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46169467067). No dependency upgrade or display-driver selection has been approved. Hardware benchmarks remain outstanding. |
| P0-E — integration and Phase 0 acceptance | NOT STARTED | Requires P0-A through P0-D evidence and explicit review of unresolved risks. |

## 2026-11-29 source hardening update

The four-file review follow-up has been implemented in source:

- `main/app_main.cpp`: keeps the correct `void initArduino()` API, exercises Arduino's `millis()` API after initialization, labels `vTaskSuspend()` as temporary smoke-test behavior, and documents the future direct-NimBLE memory check against the pinned Arduino-ESP32 3.1.2 behavior without enabling BLE now.
- `main/wfs/wfs1_package_reader.cpp`: CRC32 IEEE now uses a compile-time 256-entry table (no runtime allocation); payload-length comparison is widened to `uint64_t`.
- `main/wfs/wfs1_package_reader.h`: documents that `PackageView` is non-owning and all pointers depend on the caller's input buffer; `asset_count` is explicitly untrusted until manifest validation.
- `main/include/board_config.h`: rejects GPIO12–17 in compile-time pin validation, documents strapping/JTAG/USB/UART/RGB-LED multiplexing, and sets 20 MHz for initial physical bring-up. GPIO2/8/9 remain subject to physical reset-time measurement.

Host tests now compare the table-driven CRC result with an independent bit-by-bit reference over a 4,097-byte deterministic sample, retain the standard `123456789` vector, and check empty/null input behavior.

**Verification update — 2026-11-29:**
- WFS1 C++ host tests: **PASS**, run [46223016665](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46223016665), commit `1d54a785285383dfdf50ef84efaa1820350b0bc7`. This run compiled with C++17, `-Wall -Wextra -Werror -pedantic` and passed all three golden packages, malformed-header cases and new CRC32 reference cases.
- ESP-IDF build of the main source changes: **PASS** on earlier commits, including run [46222874063](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46222874063) at `50bd3bc45c6716a93df339df8f6d5e8460eba010`, and run [46222790895](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46222790895) at `a91453aea87a74d61abcd90236bab666cc027f89).
- Final follow-up ESP-IDF build: **PASS**, run [46222952462](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46222952462) on commit `1ec5a29908c5606a38d7e26fc4b70787b6f30641`. The board-comment-only commit also passed run [46222948206](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46222948206).
- No physical hardware behavior is claimed. Flash JEDEC ID, actual strap levels, 20 MHz signal integrity, runtime `millis()` behavior and BLE integration remain hardware/integration checks. NimBLE is not yet enabled.


### Arduino-ESP32 3.1.2 Bluetooth-memory source check

The pinned 3.1.2 source differs from newer Arduino-ESP32 documentation: `cores/esp32/esp32-hal-bt.c` provides a weak `btInUse()` that returns `true` by default on non-original ESP32 targets when `CONFIG_BT_ENABLED` is set. Therefore the 3.1.2 `initArduino()` path retains BT memory by default unless that policy is overridden. The newer `esp32-hal-alloc-ble-mem.h` marker-header guidance must not be copied blindly into this pinned version; that header is not present at the 3.1.2 path checked. Before a framework upgrade or direct NimBLE integration, re-inspect the exact pinned source, sdkconfig, symbol overrides and final link map.

Source references:
- Arduino-ESP32 3.1.2 init path: https://github.com/espressif/arduino-esp32/blob/3.1.2/cores/esp32/esp32-hal-misc.c
- Arduino-ESP32 3.1.2 default BLE-use policy: https://github.com/espressif/arduino-esp32/blob/3.1.2/cores/esp32/esp32-hal-bt.c

## P0-D Gate A — bounded JSON syntax validation

- **IMPLEMENTED / HOST TEST PASS / GOLDEN PACKAGE INTEGRATION PASS / ESP-IDF BUILD PASS.**
- Added `main/wfs/wfs1_json_validator.h/.cpp`: no heap allocation, no DOM/token array, explicit byte span, maximum nesting depth 8, JSON grammar, UTF-8 and escape/surrogate validation.
- Added `tests/firmware/wfs1_json_validator_test.cpp` for grammar, Unicode, number syntax, trailing data and depth boundary.
- Initial host run [46223301344](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46223301344) passed under C++17 strict warnings.
- Follow-up host run [46223361245](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46223361245) passed with the validator linked into the package-reader tests; manifest spans in all three golden WFS1 packages are syntax-checked.
- Duplicate required-key detection belongs to Gate B: duplicate JSON object names are syntactically legal, but duplicate WFS contract fields must be rejected by the semantic parser.
- Gate B is implemented (see below). Gate C host boundary/adversarial tests are being expanded; target resource measurements remain blocked.


## P0-D Gate C — validator boundary and adversarial hardening (2026-11-29)

Status: **C1 HOST BOUNDARY TESTS PASS / C2 HOST SANITIZERS PASS / C3 TARGET RESOURCE MEASUREMENTS BLOCKED**.

- Expanded `tests/firmware/wfs1_manifest_validator_test.cpp` with exact 8,192-byte manifest acceptance and 8,193-byte rejection; 16 assets with exact scratch capacity and one-record-short scratch; 17-asset rejection; design ID and asset ID lengths 64/65; name lengths 80/81 Unicode code points including a surrogate-pair emoji at the boundary.
- Added 100 repeated failure→success cycles using the same caller-owned workspace. Each failed asset-hash validation must clear `ManifestView` and scratch records; the next valid package must pass using the same workspace.
- Added truncation tests at every non-empty byte prefix of a valid manifest. Each incomplete prefix must fail as JSON syntax.
- Added a CI compile/run step for the manifest suite with AddressSanitizer and UndefinedBehaviorSanitizer (`-fsanitize=address,undefined`); sanitizer execution passed.
- Strict host tests and the sanitizer suite passed on commit `3e68eb285129509dcf361d289c0cfae53be22beb`, run [46235252396](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46235252396). This run includes the boundary cases, repeated workspace reuse and truncation sweep.
- Earlier strict host boundary run [46235109017](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46235109017) passed before the final truncation sweep; sanitizer run [46235143467](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46235143467) passed before the final additional tests. The combined run above is the authoritative result.
- **Still BLOCKED:** ESP32-C3 stack high-water, peak/free heap impact, CPU time at maximum manifest/asset load and actual firmware mbedTLS callback cost. Host sanitizer success is not target-runtime evidence.
- Gate C is not fully closed until target resource measurements are available and the layout validator has its own bounded/adversarial suite. Do not integrate into BLE/storage solely on the basis of host tests.
- Layout audit found that schema-valid root metadata could exceed the firmware parser's depth limit. `web/device-compatibility.js` now checks the exact serialized design nesting and rejects depth >8; depth-8/depth-9 regression test passed in frontend run [46235728467](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46235728467). The firmware layout validator must still enforce the same limit.

## P0-B CI evidence

- GitHub Actions run [46166188622](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46166188622) passed on commit `4889148b87afeb41e2c241a791b12556fdc0270c`.
- Job: `build-esp32c3`. Configure/build step: success.
- Build environment: ESP-IDF 5.3.2 container with Arduino-ESP32 3.1.2 managed component.
- The smoke-test source logs chip model/revision/core count and memory snapshots M0 (before Arduino) and M1 (after Arduino), then suspends app_main's task.
- This is compile/link evidence only. It does not prove the app boots or that heap readings are correct on the physical board.
- The generated build uses ESP-IDF's default 2 MB flash-size setting. This is not a measurement of the user's board. Do not flash until P0-A reads the actual flash JEDEC ID/capacity and the flash-size/partition configuration is reconciled.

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

- Experiment branch: `experiment/gc9a01-panel-init`; kept separate from the production foundation branch.
- Exact direct component pin: `espressif/esp_lcd_gc9a01: 2.0.4`; baseline pair: ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2.
- The probe uses the ESP-IDF `esp_lcd` panel-IO path, explicit 40 MHz candidate SPI clock, queue depth 1 and an 8,192-byte maximum transfer.
- Panel initialization API compile/link check passed on run [46166075525](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46166075525).
- Component Manager's resolved 456-line `dependencies.lock` was captured from successful CI run 46166380011 and committed on the experiment branch in commit `4a6cc448404e3aa9e967722ae20ae91e6a315451`.
- The experiment workflow now runs when `dependencies.lock` changes. A build using the committed lock passed on run [46168117108](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46168117108).
- The experiment branch's board configuration was synchronized with the latest main-branch MISO/duplicate-GPIO validation; build passed on run [46168427905](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46168427905).
- The opt-in probe now includes a 64×64 RGB565 four-quadrant pattern transfer. Its DMA-capable buffer is retained until the completion semaphore is observed; on timeout the probe deliberately retains the buffer and driver resources rather than risking premature release. Compile/link passed on run [46168744280](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46168744280).
- `g_run_display_probe` remains `false`; CI never executes the hardware probe.
- CI build evidence is not hardware evidence. Panel initialization, visible colors, callback execution, timeout behavior, DMA ownership under runtime conditions, SPI stability and throughput are still **NOT TESTED ON HARDWARE**.
- Project-source warnings: none observed in the latest probe build; remaining compiler warnings originate in upstream ESP-IDF/Arduino components.
- The branch remains isolated. Do not merge it wholesale; any future adoption must be a deliberate, minimal port onto the latest foundation branch after physical smoke testing.
- Driver decision: **CANDIDATE ONLY — NOT SELECTED**.

#### Main baseline dependency lock — 2026-11-28

- The root `.gitignore` no longer ignores `dependencies.lock`; the main-branch workflow watches changes to that file and prints the resolved lock after each build.
- Baseline manifest: ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2; no GC9A01 component is included on the main branch.
- The baseline lock was generated by successful CI run [46169245639](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46169245639) and committed as `dependencies.lock` in commit `b0881d5b6de9b8624d1f099a6d4adf0fa224c489`.
- The lock contains 26 resolved component entries, including Arduino component dependencies. Their presence in the lock does not mean every entry is compiled or linked into the final application.
- Build using the committed baseline lock passed in run [46169467067](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46169467067), on commit `b0881d5b6de9b8624d1f099a6d4adf0fa224c489`.

#### Remaining audit work

- Run isolated CI builds for exact framework pairs before changing the baseline. Do not upgrade ESP-IDF and Arduino independently in the same experiment.
- Keep the baseline and GC9A01 experiment lockfiles separate because their manifests differ; both locked builds now pass CI.
- The panel-IO callback contract has been inspected and a conservative compile-time probe path exists; physical callback timing and buffer-lifetime behavior still require hardware validation.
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

- Exact frontend source traceability is now recorded in `WFS_V1_AUDIT.md`, including blob SHAs and line ranges for framing, package construction, upload retry/ACK handling, schema, compatibility checks, device profile, image import and wave behavior.
- The 16-byte WF frame and 64-byte WFS1 package header are distinct. The package payload consists of manifest JSON, layout JSON and RGB565LE image bytes.
- The exporter validates the 240×240 circular profile, applies fallback limits of 16 objects / 16 assets / 16,384 layout-JSON bytes, requires a positive advertised staging capacity, and checks the final header+payload size against it.
- The transport accepts a device-advertised chunk size only when it is an integer in 1..216; each data chunk carries an 8-byte transfer/index prefix. The browser retries the same encoded frame up to 3 attempts and waits 8 seconds per ACK.
- Schema-valid does not mean upload-compatible: the schema exposes more element types and properties than the eight currently accepted by the frontend compatibility validator. The validator's comments refer to a firmware parser, but no C++ parser exists in this repository yet; treat those rules as an intended contract, not verified firmware behavior.
- Elements Water freezes its exported wave configuration when an applied custom background image is active. The current regression test checks the exported object path; the live-preview branch is source-inspected but not pixel-tested.
- Existing frontend regression tests passed on `75c9299` (run `46155235194`); audited frontend/schema/test blobs are byte-identical at the current snapshot. A fresh CI run was not triggered by this documentation-only update.
- CAPABILITIES: strict versioned schema, frontend validator and canonical JSON fixture implemented. Runtime fails closed on malformed responses and uses negotiated limits directly. Updated frontend CI PASS (12/12 tests, run `46213185646`). One-in-flight response correlation remains a protocol constraint to preserve/test.
- Golden packages: text-only, single-image and two-image WFS1 fixtures generated by the actual exporter and checked in; independent header/payload/layout/asset/RGB565LE checks include a second asset at non-zero offset 8. Latest frontend CI passed 18/18 (run `46214696871`). A no-allocation C++ envelope reader is implemented; host tests passed against all fixtures (run `46214942998`) and the ESP-IDF project build passed after integration into CMake (run `46214942919`). JSON semantic parsing, asset-record validation, firmware SHA callback integration, storage integration and renderer remain next. No physical board testing has occurred.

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
- [x] Record the shared bitmap-font asset candidate as `FONT-001`.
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

### Initial long-term idea: FONT-001

- **Concept:** evaluate `lv_font_conv` to produce one compact, versioned bitmap-font asset consumed by both the Web preview and ESP32 firmware.
- **Importance:** HIGH. **Current priority:** LOW. **Status:** IDEA.
- **Potential value:** identical glyph bitmaps and metrics can reduce differences caused by separate browser and firmware font rasterizers.
- **Not selected:** no font binary format, reader, text-layout contract or runtime dependency has been approved. The converter is not a renderer; LVGL is not required just to evaluate its binary output.
- **Earliest sensible research point:** after Phase 0 and the WFS asset contract are stable.
- **Current-phase rule:** do not add `lv_font_conv` or LVGL to firmware, or change the WFS asset format, during Phase 0.

The vision workspace records possible futures. Phase 0 remains governed only by its existing gates and evidence.


## P0-D — manifest validation planning update (2026-11-29)

- [x] Source-inspect the actual `buildWfsPackage()` manifest and RGB565LE asset-table construction; findings recorded in `docs/phase0/WFS_V1_AUDIT.md` section 8.
- [x] Record the exact distinction between package payload SHA-256, layout SHA-256 and per-asset SHA-256, plus asset offsets relative to the concatenated asset region.
- [ ] Implement bounded manifest parsing and semantic validation in C++.
- [ ] Verify layout hash, asset hashes, asset ranges/overlap, header asset count and deduplicated references.
- [ ] Add malformed-manifest/asset fixtures and host tests before wiring this into transfer/storage.

Current reader remains an envelope/integrity reader only. No manifest semantics, JSON layout validation, storage integration or hardware behavior is claimed. Keep Phase 0 hardware checks marked pending until the actual ESP32-C3 is available.


## P0-D — bounded manifest parser design (2026-11-29)

- [x] Compare the current ArduinoJson 7 dynamic-document approach against a forward-only parser for the constrained ESP32-C3 memory budget.
- [x] Record a prototype decision in `docs/phase0/WFS_JSON_PARSER_DECISION.md`: caller-owned bounded scratch, no heap allocation, fixed nesting limit, incremental asset-record validation.
- [ ] Implement the parser and manifest semantic checks.
- [ ] Add malformed-manifest and asset-range fixtures and strict host tests.
- [ ] Integrate the validator with the existing envelope reader only after host tests pass.

This commit is a design decision only. No parser implementation, ESP32 memory measurement or hardware validation is claimed. ArduinoJson remains a fallback candidate if a bounded custom parser proves too complex or fragile.


## P0-D Gate B — bounded WFS1 manifest and asset validation (2026-11-29)

- **IMPLEMENTED / HOST TEST PASS / ESP-IDF BUILD PASS / RUNTIME INTEGRATION PENDING.**
- Added `main/wfs/wfs1_manifest_validator.h/.cpp`. The validator consumes the non-owning `PackageView` produced by the envelope reader and uses the existing JSON syntax validator before extracting the manifest contract.
- No heap allocation, DOM, token array, manifest copy or recursion proportional to input. Top-level parsing and asset-record parsing are forward-only. The generic syntax validator retains its fixed nesting limit of 8.
- The manifest must contain exactly the eight exporter fields: `packageFormatVersion`, `designId`, `name`, `schemaVersion`, `deviceProfileId`, `requiredCapabilities`, `layoutSha256`, and `assets`. Unknown fields and duplicate recognized keys are rejected; ASCII escapes are decoded before key comparison, so escaped duplicate spellings do not bypass detection.
- Asset records must contain exactly eight fields. IDs are unique and restricted to ASCII alphanumeric, underscore and hyphen; media type/encoding are fixed to `image/rgb565` / `rgb565le`; dimensions must be nonzero and within caller-provided limits; `byteLength` must equal `width × height × 2` using widened arithmetic.
- Verifies the layout SHA-256 and each asset SHA-256 using the injected callback. Asset count must match the WFS1 header. Asset ranges must be contiguous in manifest order, start at offset zero, and cover the complete asset-data region without gaps, overlaps or trailing bytes. This matches the current exporter, which advances `assetOffset` by each emitted asset's byte length.
- `ManifestWorkspace` points to caller-owned `ManifestAssetView` storage and declares its capacity. The parser is limited to 16 assets (the current exporter limit) and reports insufficient scratch explicitly. Default limits are 8,192 manifest bytes, 16,384 layout bytes, 240×240 bitmap dimensions, 16 assets and the current device profile; callers may pass negotiated limits.
- Host tests include all three golden packages plus malformed versions/fields, escaped duplicate keys, duplicate capabilities and asset IDs, unsupported media/encoding, wrong profile, invalid dimensions/lengths/offsets, range gaps/overlap, bad layout/asset hashes, header-count mismatch, scratch exhaustion and input-size limits. The test also confirms that two layout objects may refer to the same single manifest asset record.
- Host workflow run [46232466217](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46232466217) passed package-reader, manifest-validator and JSON syntax suites under C++17 strict warnings.
- ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 build including the manifest validator passed on run [46232233451](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46232233451).
- **Not yet done:** wire the validator into transfer/verify/apply flow; add the ESP-IDF SHA-256 callback; parse and validate layout semantics and object-to-asset references; verify required capabilities against actual layout objects; measure target stack/scratch/CPU/heap; storage integration and hardware tests. No physical board behavior is claimed.

## P0-D Gate D — WFS1 layout structural validation (2026-11-29)

- **IMPLEMENTED / HOST STRICT PASS / HOST ASan+UBSan PASS / ESP-IDF BUILD PASS / TARGET MEASUREMENTS BLOCKED.**
- Added `main/wfs/wfs1_layout_validator.h/.cpp`. It consumes the already validated `PackageView` and `ManifestView`; it is not yet called by the transfer or apply flow.
- Enforces the 240×240 circular canvas profile, root required fields, manifest/layout identity agreement (`designId` and `name`), profile match, the eight upload-supported object types, object count and caller-provided scratch capacity.
- Checks unique object IDs, required transforms and supported transform bounds (finite x/y/width/height, rotation 0, opacity 1, top-left anchor), object-level field allowlist, selected type-specific field rules, weather fields and condition capability.
- Image objects must resolve their package `assetId` to a validated manifest asset record. Multiple image objects may reuse one record; every manifest asset must be referenced at least once. The actual capability bitset derived from objects must exactly equal manifest `requiredCapabilities`.
- `LayoutObjectView` stores offsets into the original layout byte span, object type and resolved asset index; no layout strings or full object copies are retained. Caller-owned workspace and package bytes must outlive `LayoutView`.
- Host tests cover valid empty/text/image/weather/digital/date/shape/wave layouts, duplicate IDs and keys, invalid canvas/transforms, unknown fields/types, wrong manifest identity, type-specific required fields, image references/dedup/unused assets, capability mismatches, object/scratch limits and depth rejection.
- Strict host + AddressSanitizer + UndefinedBehaviorSanitizer run [46237199584](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46237199584) passed on source snapshot `e2b3228b0aca2359d044da9decc778c7ec918982`.
- **Boundary still open:** this is the structural gate, not the complete renderer-property schema. Nested `style`, `textStyle`, `handConfig`, `renderHints`, full `waveConfig` ranges and data-format token rules still need exact semantic checks. The validator is not yet connected to a package-level Verify function, mbedTLS callback, BLE, storage or apply path.
- ESP-IDF build run [46237199504](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46237199504) passed for source snapshot `e2b3228b0aca2359d044da9decc778c7ec918982` (compile/link only). No target memory/stack/CPU measurements or physical-board tests are claimed.

**Gate D build result update:** ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 build passed with the layout validator registered in `main/CMakeLists.txt`; run [46237199504](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46237199504), source snapshot `e2b3228b0aca2359d044da9decc778c7ec918982`. This is compile/link evidence only; target runtime resource use and physical behavior remain unverified.

## Gate D.1 — waveConfig semantic validation (2026-11-29)

- **IMPLEMENTED / HOST STRICT PASS / HOST ASan+UBSan PASS / ESP-IDF BUILD PASS.**
- Firmware now parses the waveConfig object instead of merely skipping it.
- Allowlist: `lineCount`, `segments`, `updateMs`, `speed`, `amplitude`, `phase`, `color`, `highlightColor`, `animate`. Unknown and duplicate keys are rejected.
- Numeric boundaries mirror `WfsDeviceCompatibility.errors()`: lineCount 2–12 integer; segments 4–24 integer; updateMs 100–1000 integer; speed 0–4; amplitude 0–2; phase −6.2832..6.2832. Colors must be #RRGGBB; animate must be boolean.
- Host run [46237877269](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46237877269) passed package, manifest, layout and JSON syntax suites, including layout sanitizer execution. ESP-IDF build run [46237811998](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46237811998) passed for source snapshot `a4601c041ce5a3ba7876b41d048e23533e86240f` (compile/link only).
- This closes only waveConfig. Nested style/textStyle/handConfig, data-format tokens and renderHints remain open.



## Gate D.2 — dataBinding format validation (2026-11-29)

- **IMPLEMENTED / HOST STRICT PASS / HOST ASan+UBSan PASS / ESP-IDF BUILD PASS.**
- `parse_data_binding()` now retains the optional format string in bounded caller-local storage instead of discarding it.
- Digital-clock formats are checked against `HH`, `mm`, `ss`; date formats against `YYYY`, `ddd`, `MMM`, `MM`, `DD`. Unknown alphabetic tokens and non-printable/non-ASCII bytes are rejected, matching `WfsDeviceCompatibility.errors()` for these types.
- Other binding types retain the frontend's current permissive format behavior; weather still requires `source=temperature`. Existing type/source pairing checks remain enforced after the complete object is parsed, independent of JSON property order.
- Added host cases for valid digital/date formats, unsupported tokens, escaped format content and weather-format compatibility.
- Host strict + ASan/UBSan run [46238463909](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46238463909) passed all package, manifest, layout and JSON syntax suites.
- ESP-IDF build run [46238346336](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46238346336) passed for source snapshot `0c95ae4320de815b887ad68c0d08f30a902f0ca7` (compile/link only). No target runtime/resource or physical-board result is claimed.


## Gate D.3 — textStyle semantic validation (2026-11-29)

- **IMPLEMENTED / HOST STRICT PASS / HOST ASan+UBSan PASS / ESP-IDF BUILD PASS.**
- Added a bounded field-by-field parser for `textStyle`; unknown/duplicate keys and unsupported properties are rejected rather than skipped.
- Supports the current compatibility subset: safe font families (`system-ui`, `sans-serif`, `inherit`), schema text alignment, font size 0..256 exclusive at zero, weights 400/600, horizontal/vertical scale 0.1..8 and #RRGGBB fill. Unsupported custom font metrics (`fontId`, `width`, `height`) are rejected. Advanced glyph options are accepted only at the exact neutral defaults currently allowed by the frontend (e.g. strokeWidth/backgroundRadius/letterSpacing/rotation/zIndex 0, opacity 1, no stroke/background fill, visible not false).
- Host tests cover supported values, unsafe font, out-of-range size, unsupported weight, unsupported metrics, nonzero letter spacing, malformed fill and duplicate nested keys.
- Host strict + ASan/UBSan run [46239393613](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239393613) passed all current suites. ESP-IDF build run [46239393690](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239393690) passed for source snapshot `5ec6676032ed5945d73587b8f27e828f54a9a645` (compile/link only).
- `handConfig` and `renderHints` remain open; `style` now has an initial semantic parser and is recorded separately below. No package-level Verify/BLE/storage/apply integration or target measurements are claimed.


## Gate D.4 — style semantic validation (2026-11-29)

- **IMPLEMENTED / HOST STRICT PASS / HOST ASan+UBSan PASS / ESP-IDF BUILD PASS.**
- Added bounded `style` parser for fill/stroke colors, strokeWidth, backgroundColor and cornerRadius. Unknown/duplicate fields and malformed colors are rejected. `backgroundColor` is rejected when active, matching the current device compatibility limitation; stroke is shape-only; non-shape fill is rejected unless textStyle.fill is also supplied; nonzero cornerRadius requires `shape=rounded-rect`.
- `strokeWidth` and `cornerRadius` must be integers in the frontend ranges (0–32 and 0–255 respectively). Nonzero `cornerRadius` on other shapes/types is rejected.
- Added valid rounded-rectangle case and negative cases for width/radius limits, background fill, invalid text fill usage, non-shape stroke and corner-radius/type mismatch.
- Host strict + ASan/UBSan run [46239587425](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239587425) passed all current suites. ESP-IDF build run [46239570838](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239570838) passed for source snapshot `9afa92d90db39269903ed85f5e83897b1b4d7161` (compile/link only).
- `handConfig` and `renderHints` remain open. No package-level Verify/BLE/storage/apply integration, target resource measurement or physical-board test is claimed.


## Gate D.5 — renderHints semantic validation (2026-11-29)

- **IMPLEMENTED / HOST STRICT PASS / HOST ASan+UBSan PASS / ESP-IDF BUILD PASS.**
- Added bounded `renderHints` parsing with allowlist: `preferredUpdateMs`, `staticLayer`, `requiresAntialias`, `requiresBitmap`.
- `preferredUpdateMs` must be an integer 100–86,400,000; boolean fields must be booleans; `requiresAntialias=true` and `requiresBitmap=true` are rejected because the current device renderer does not support them. Unknown/duplicate keys are rejected.
- Host run [46239855116](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239855116) passed package-reader, manifest, layout, sanitizer and JSON syntax suites. ESP-IDF build run [46239795781](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239795781) completed successfully.

## Gate D.6 — handConfig semantic validation (2026-11-29)

- **IMPLEMENTED / HOST STRICT PASS / HOST ASan+UBSan PASS / ESP-IDF BUILD PASS.**
- Added nested parser for hour/minute/second hands, center radius/color and ring/tick visibility. Per-hand fields are allowlisted and duplicate/unknown keys rejected.
- Length 0–100, width 0.25–16, tail 0–50, center radius 0.5–12; colors must be #RRGGBB; visibility flags must be booleans. Empty handConfig remains compatible on non-analog objects; non-empty handConfig is analog-clock-only.
- Host run [46239855116](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239855116) passed all current suites, including ASan/UBSan. ESP-IDF build run [46239795781](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46239795781) completed successfully.
- No target runtime measurements or physical-board tests are claimed. Package-level Verify and BLE/storage/apply integration remain future gates.

## Gate D.7 — clock modes and text payload validation (2026-11-29)

- **IMPLEMENTED / HOST STRICT PASS / HOST ASan+UBSan PASS / ESP-IDF BUILD PASS.**
- `clockMode` now accepts only the frontend's `analog`/`digital` pairing for the corresponding clock element; `hybrid` is rejected for the current firmware profile.
- `timeFormat` is restricted to `12h` or `24h`. `showSeconds` and `showAmPm` require booleans and are digital-clock-only. AM/PM true requires 12-hour format; AM/PM false with 12-hour format is rejected, matching the browser compatibility gate.
- `text` is limited to 256 decoded printable ASCII characters. JSON-escaped printable ASCII remains accepted; control escapes and non-ASCII text are rejected.
- Source commit: [9bd4dad](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./commit/9bd4dad0298add9272ad75314db073a478e90ca0). Test commit: [ec47eb1](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./commit/ec47eb1728795ae54aa2e2eb3cb09ba19cee48ad).
- Host strict + ASan/UBSan suites passed in [run 46243093373](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46243093373). ESP-IDF build passed in [run 46243007109](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46243007109), source snapshot `adb42878ef23d58258e39c3c1ce0de1835ae5bd8` (compile/link only). Package Verify and mbedTLS adapter work are recorded under Gate E.


## Gate E — package-level Verify orchestrator (2026-11-29)

- **IMPLEMENTED / HOST STRICT PASS / HOST ASan+UBSan PASS / ESP-IDF BUILD PASS / TARGET MEASUREMENTS BLOCKED.**
- Added `main/wfs/wfs1_package_verify.h/.cpp`. `verify_package()` runs envelope parsing/integrity, manifest/assets validation, then layout validation in that exact order. It returns the first failing stage and preserves the underlying typed error in `PackageVerifyDiagnostics`.
- Output is zeroed before validation and remains empty on failure. The orchestrator performs no heap allocation, no file/storage writes and no package-buffer mutation. Caller supplies separate manifest-asset and layout-object workspaces.
- `PackageVerifyView` contains non-owning views into the input package and caller workspaces; all backing memory must remain alive while the view is consumed.
- Tests run the complete pipeline against all three existing golden packages. Negative tests force envelope, manifest-scratch and layout-scratch failures; assert exact stage/error reporting and cleared output; then reuse the same workspace through failure→failure→success.
- Host strict + ASan/UBSan run [46243093373](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46243093373) passed package-reader, manifest, layout, package-verify and JSON syntax suites. The complete package verifier also passed 768 deterministic byte-mutation cases across the three golden packages under normal and sanitizer builds.
- ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 build [46243007109](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46243007109) passed for source snapshot `adb42878ef23d58258e39c3c1ce0de1835ae5bd8` (compile/link only).
- Added `wfs1_espidf_sha256.cpp` using the pinned mbedTLS 3 `mbedtls_sha256()` API. The earlier `mbedtls_sha256_ret()` attempt failed compilation and was replaced; the corrected adapter now compiles in ESP-IDF CI. `app_main` includes a SHA-256("abc") known-answer smoke test, but that test has **not** been executed on hardware.
- Compile-time ESP32-C3 ABI assertions confirm the maximum manifest-asset and layout-object scratch arrays require **3,392 bytes** total (16 × `ManifestAssetView` plus 128 × `LayoutObjectView`). This excludes the package input buffer, descriptors, and task stack; target peak stack/heap/CPU measurements remain blocked without the board.
- **Still open:** execute the SHA known-answer test on target; measure peak stack, heap delta and CPU time; run coverage-guided fuzzing if practical; connect Verify to transfer gating only after those checks. BLE, storage, apply and physical-board behavior are not implemented or claimed by this gate.


## Gate E.1 — streaming package source and verifier (2026-11-29)

- **IMPLEMENTED / HOST STRICT PASS / HOST ASan+UBSan PASS / ESP-IDF BUILD PASS / FILESYSTEM + TARGET RUNTIME BLOCKED.**
- Added `PackageSource` with a bounded random-access `read_at` callback. `read_package_source()` checks offset/length without overflow and requires the callback to satisfy each read completely. The later POSIX/VFS adapter is documented under Gate E.2; actual LittleFS mount and flash-backed reads remain unverified.
- Added `parse_package_source()`. It reads the 64-byte header, streams the payload SHA-256 through a caller-owned I/O buffer, then reads only the bounded manifest/layout JSON into caller buffers. Image/asset bytes remain in the source and are never copied wholesale into RAM.
- Added `validate_manifest_stream()`. It verifies the layout hash and each asset hash directly from source ranges. The existing layout validator consumes the bounded layout buffer and resolved manifest asset table.
- Added `verify_package_source()` as the target-facing complete pipeline: streamed envelope/integrity → streamed manifest/asset hashes → layout semantics. The old `verify_package()` contiguous-buffer entry point remains for host/reference tests; it must not be used for full-size target packages.
- The mbedTLS range adapter uses incremental `mbedtls_sha256_starts/update/finish` with caller scratch. A one-byte-chunk SHA-256("abc") known-answer test is wired into the temporary `app_main` smoke path. It is compile-verified, not yet executed on the physical board.
- Compile-time ESP32-C3 ABI assertion sets the maximum caller-owned buffers at **28,480 bytes**: 8,192 manifest + 16,384 layout + 512 I/O scratch + 3,392 asset/object records. This excludes package-source storage, descriptors and task stack. The firmware build passed with this assertion.
- Host strict + ASan/UBSan workflow [46244319225](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46244319225) passed source-read boundary tests, streaming reader tests for all three golden packages, existing manifest/layout suites, complete streaming verification, asset/layout hash mismatch cases, workspace reuse, and 768 deterministic package mutations.
- ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 build [46244241620](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46244241620) passed for source snapshot `59dcc1a56f797c300db6f78826980541f519d4e3` (compile/link only).
- **Still open at this gate's original completion point:** execute the SHA known-answer test on hardware; measure actual peak stack/heap/CPU and read latency; integrate Verify as a hard gate after BLE staging. The generic POSIX/VFS adapter was added later under Gate E.2; actual LittleFS mount and flash-backed behavior remain unverified. BLE transfer, storage lifecycle, apply/rollback and physical-board behavior remain unimplemented or unverified.


## Gate E.2 — POSIX VFS file-backed package source (2026-11-29)

- **IMPLEMENTED / HOST STRICT PASS / HOST ASan+UBSan PASS / ESP-IDF BUILD PASS / ACTUAL LITTLEFS RUNTIME BLOCKED.**
- Added `PosixFdPackageSourceContext` and `init_posix_fd_package_source()`. It wraps an already-open regular VFS file descriptor as a `PackageSource`, obtains its length with `fstat`, and uses bounded `pread` loops. `pread` leaves the shared file position unchanged; `EINTR` is retried and EOF/short read fails closed.
- The adapter does not own or close the descriptor. The descriptor and context must remain alive for the entire verification. Concurrent readers are supported because `pread` does not change the shared file position. The backing file must remain immutable; no writer may modify it during verification or while the returned view is used.
- Host tests cover regular-file offset reads, exact tail reads, invalid descriptor/arguments, short reads after truncation, and offsets that cannot be represented by `off_t`. The full streaming verifier was also exercised against a real host temporary file descriptor.
- Host strict + ASan/UBSan run [46244718192](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46244718192) passed the complete suite, including POSIX file-backed streaming verification. Firmware build [46244619863](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46244619863) passed with the adapter registered in the ESP-IDF component (compile/link only).
- **Boundary:** this is a generic POSIX/VFS adapter compatible in principle with an ESP-IDF LittleFS VFS descriptor. No LittleFS partition has been mounted and no physical flash file has been read on the board. Target-specific `pread` behavior and latency remain unverified.

- **Source immutability:** the backing file must not be modified from the start of verification until every returned view is no longer used. The POSIX descriptor must be exclusively owned; the adapter does not provide a lock.

## Gate E.3 — LittleFS dependency pinned and compile-verified (2026-11-29)

- **DEPENDENCY PINNED / ESP-IDF BUILD PASS / MOUNT + PARTITION BLOCKED.**
- Added direct dependency `joltwallet/littlefs: 1.23.3` in `main/idf_component.yml`, added `littlefs` to the main component's `REQUIRES`, and updated `dependencies.lock` so LittleFS is an explicit direct dependency rather than only an Arduino transitive dependency.
- The resolved component manifest requires ESP-IDF >=5.0; the current build uses ESP-IDF 5.3.2. The component and its VFS implementation compiled and linked in [build 46245033985](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46245033985).
- This aligns with the streaming POSIX file-source adapter. The intended storage path is LittleFS through ESP-IDF VFS/POSIX APIs; NVS remains the intended place for small metadata such as active-slot selection.
- **No filesystem mount, partition label, partition size, format operation or storage transaction has been added.** The mount configuration must explicitly keep `format_if_mount_failed=false`; an unexpected mount failure must not erase user data.
- Partition design remains blocked until the board's actual flash capacity is read with `esptool --chip esp32c3 -p PORT flash-id`. The current CI partition layout is only a build default, not evidence of physical flash size.


## Gate E.4 — POSIX staging writer and ACK boundary (2026-11-29)

- **IMPLEMENTED / HOST STRICT PASS / HOST ASan+UBSan PASS / ESP-IDF BUILD PASS / LITTLEFS RUNTIME BLOCKED.**
- Added `PosixFdPackageWriter`. It accepts an already-open empty writable regular file, writes contiguous chunks through `pwrite`, loops over partial writes, retries `EINTR`, rejects gaps/overlaps/oversized chunks, and poisons the writer after an I/O failure.
- `finalize_posix_package_writer()` requires the exact expected byte count, calls `fsync`, and checks the final file size with `fstat`. It does not close the descriptor; the caller must close it and check the close result before reopening the file read-only for Verify.
- **ACK boundary:** send a chunk ACK only after `write_posix_package_chunk()` returns `kOk`, meaning the entire chunk was accepted by the VFS write path. There is deliberately no `fsync` per chunk. This ACK is not a power-loss durability guarantee. The current transfer model does not resume after reboot: if power is lost before finalization, discard the staging file and restart; the active face is untouched. At transfer completion, `fsync` must succeed before Verify is allowed. A future durable-resume protocol would need persistent sequence checkpoints and stronger per-checkpoint sync semantics.
- Host strict + ASan/UBSan run [46246004946](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46246004946) passed writer bounds/state/failure tests and an end-to-end test that writes the multi-image golden package in simulated 216-byte chunks, finalizes it, reopens it read-only and verifies it through `verify_package_source()`.
- ESP-IDF 5.3.2 build [46245814209](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46245814209) passed with the POSIX writer compiled and LittleFS component linked (compile/link only).
- **Still open:** actual LittleFS file creation/write/fsync/close/read on the ESP32-C3, timing and flash wear measurement, staging cleanup after reset, rename/slot commit semantics, and BLE Stop-and-Wait integration. No transfer ACK is sent by runtime code yet.


## Repository audit reconciliation — 2026-11-29

This section is the current status snapshot for the storage/WFS work and supersedes older "not implemented" statements in earlier Phase 0 sections where they conflict.

- WFS1 envelope, bounded JSON, manifest/assets, layout semantics and Package Verify orchestrator are present in source.
- The target-facing streaming path is `verify_package_source()`; the contiguous-buffer path is retained for host/reference use.
- Incremental mbedTLS SHA-256 adapter is registered in the ESP-IDF component.
- Generic POSIX/VFS random-access source uses `pread()`, not `lseek()+read()`. It wraps an already-open regular file descriptor and does not own it.
- POSIX staging writer is present. It requires an empty writable regular file, sequential offsets, exact expected length, `fsync()` on finalization and final-size verification. The caller must close/check close and reopen read-only before Verify.
- LittleFS 1.23.3 is a direct pinned dependency and is linked by the firmware component. This is dependency/build evidence only: no partition, mount, real flash read/write or recovery test exists.
- A/B face-slot manager, persistent active-slot metadata, staging cleanup/recovery and BLE transfer integration are not implemented yet.
- Hardware tests and actual flash-capacity discovery remain blocked.

### Latest writer hardening — CI must be rechecked against current HEAD

The POSIX writer now rejects descriptors opened with `O_APPEND`. Positional writes must honor the caller's exact chunk offset; append-mode descriptors are therefore rejected with `kAppendModeUnsupported`. A dedicated host regression test covers this case. Commits: `b1ad207`, `0a6ba37`, `0be729e`.

Do not mark this latest change PASS until the host strict/sanitizer workflow and ESP-IDF build complete successfully. Previous passing runs `46246004946` and `46245814209` predate this hardening.

### Storage contract still open

- Define the actual LittleFS partition only after physical flash size is read.
- Add mount/init code with `format_if_mount_failed=false`; mount failure must never silently format user data.
- Add storage lifecycle owner: create unique staging file, write, finalize, close, reopen read-only, Verify, then discard or promote.
- Define A/B promotion and crash-consistent metadata commit. Never overwrite the active slot during staging.
- Add reboot/power-cut fault-injection tests at each transition.
- Keep the initial protocol non-resumable unless durable chunk checkpoints are deliberately designed.


## 2026-11-29 — inactive-slot staging implementation slice

**IMPLEMENTED / CI PENDING / HARDWARE BLOCKED:** Added `main/storage/face_package_stager.h/.cpp` and registered it in `main/CMakeLists.txt`.

The new helper resolves A/B and `.part` paths, selects A for first install or the slot opposite the current active slot, writes sequential chunks through the existing POSIX/VFS package writer, finalizes and reopens the staging file read-only, invokes a caller-supplied package verification callback, and renames the verified package into the inactive slot. It does not touch the active slot. A failed verification removes only the temporary file and preserves the previous inactive file too.

Added strict host + ASan/UBSan workflow `.github/workflows/face-staging-tests.yml` and tests in `tests/firmware/face_package_stager_test.cpp`. The workflow result must be checked before marking tests PASS. This implementation is not yet connected to NVS metadata save; metadata remains unchanged by design. LittleFS runtime, rename durability, power-cut behavior and hardware validation remain BLOCKED.


## Rendering parity requirement and repository audit — 2026-11-29

**Product requirement clarified:** The ESP32-C3 must reproduce the Watch Face Studio device preview according to the same rendering rules. The target is identical deterministic 240×240 RGB565 framebuffer output for the exact-match feature subset; approximate layout similarity is not sufficient. See `docs/handbook/RENDERING.md` for the normative contract and staged plan.

**R0 source audit — SOURCE-INSPECTED:**
- Web preview is currently mixed DOM/CSS (`renderCanvas()`), SVG (analog/shape), Canvas 2D (wave) and browser font rendering. It is not a single deterministic shared raster pipeline.
- Web model/schema and WFS1 export exist, but package encoding does not itself define identical rasterization.
- Firmware has package reader, JSON/manifest/layout validation, streaming verify and storage/staging foundations. No design-to-render adapter, firmware rasterizer, GC9A01 watch-face renderer, shared font reader or golden framebuffer parity suite was found in `main/` and `tests/`.
- `main/CMakeLists.txt` has no renderer/display source registration.

**Conclusion:** Current work has not passed through implementation of the rendering system. WFS1, validators, storage and staging are retained as foundations. Rendering is a major remaining workstream, not a completed or nearly completed feature.

**Updated order:** R0 audit (done) → R1 Rendering Specification + editor/schema/exporter/firmware feature matrix → R2 shared C/C++ raster-core feasibility (WASM for Web, native for firmware; adopt only if measured resource/integration costs fit) → R3 primitives/fonts/images/color/alpha → R4 migrate Web device preview → R5 firmware Design Runtime + tile/scanline renderer + GC9A01 → R6 dynamic data, performance and hardware parity tests.

Do not introduce an embedded JavaScript engine solely for parity. If a shared C/C++ core is unsuitable, use separate renderers conforming to one normative spec and golden-image suite. R1–R6 are NOT STARTED; no parity or hardware rendering is claimed. Existing Phase 0 storage/WFS foundations remain valid and need not be discarded.


## 2G. Read-only boot face selection policy — 2026-11-29

Added `main/storage/boot_storage_coordinator.h/.cpp`.

- The coordinator is deliberately read-only. Its backend interface exposes only filesystem mount, metadata load, and face-file validation; it has no format, erase, delete, or metadata-write operation.
- A custom face is selected only after all three stages succeed: LittleFS mount, valid active-face metadata load, and validation of the referenced slot file.
- Mount failure, empty/unavailable/invalid metadata, malformed adapter metadata, or missing/invalid/unreadable face files deterministically select the built-in fallback.
- The output is initialized to fallback before backend calls, and metadata fields are bounds-checked before copying the design ID.
- Host tests cover all decision branches and verify that a mount failure stops before metadata/file access. The workflow runs strict compiler checks plus ASan/UBSan.
- This is a portable policy engine, not yet the application boot path: no concrete backend currently connects it to `mount_littlefs_volume()`, `NvsMetadataSession`, or a face-file verifier; `app_main()` remains the Phase 0 smoke test. Previous-metadata rollback, stale staging cleanup, renderer activation, and physical degraded-mode behavior remain future work.


## Latest storage recovery increment — 2026-11-29

**SOURCE + HOST CI + ESP-IDF BUILD PASS; HARDWARE BLOCKED.**

- `ActiveFaceMetadataStore::load_candidates()` reads the two metadata copies once and returns valid records newest-first using the existing wrap-safe generation comparator. One valid copy returns one candidate; two valid generations return both; identical equal-generation records collapse to one; conflicting equal-generation and half-range ambiguous records fail without guessing.
- `load()` remains available and preserves its prior single-selected-record API by returning the first candidate.
- `NvsMetadataSession::load_candidates()` exposes the ordered records through the existing session-owned NVS handle.
- `BootStorageCoordinator` accepts up to two ordered candidates. If the newest face file is missing or invalid, it tries the previous valid metadata generation. Successful rollback reports `previous_generation_ready`. An I/O error does not trigger rollback because the newest file state is unknown; it selects the built-in fallback.
- Host tests cover newest-first ordering, equal-generation collapse/conflict, ambiguous generation order, NVS session candidate access and rollback to the previous valid face.

Evidence:
- Firmware host strict + ASan/UBSan: PASS — [run 46286974145](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46286974145).
- ESP-IDF 5.3.2 compile/link: PASS — [run 46286385545](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46286385545). This build includes the new metadata candidate API and boot coordinator source, but proves compile/link only.

**Still incomplete:** no concrete backend currently joins LittleFS mount, NVS candidate loading, package verification and the coordinator in `app_main()`. Stale `.part` cleanup, full apply/rollback, visible built-in fallback rendering and physical degraded boot remain unimplemented. The partition label/size must not be guessed; read actual flash capacity with `esptool --chip esp32c3 -p PORT flash-id` before final partition sizing. Physical LittleFS/NVS persistence and power-cut behavior remain BLOCKED.


## Rendering R1 semantics baseline — 2026-11-29

**IN PROGRESS — R1 primitives, text layout, scene composition, bundled font and WFS layout-to-scene adapter implemented; host/ASan + ESP-IDF build PASS; R2 direct and WFS-pipeline native/WASM parity PASS.**

`docs/handbook/RENDERING.md` now defines deterministic R1 rules for:
- 240×240 coordinates, round-half-away-from-zero, half-open rectangle bounds and circular-aperture pixel-center clipping;
- stable object order (ascending integer z-index, source order tie-break), opaque-only objects and identity transforms;
- opaque RGB888 colors, high-bit RGB565 truncation and little-endian golden byte serialization;
- filled axis-aligned rectangles, filled circles and fixed bitmap text;
- WFS Mono 5x7 v1 metrics: printable ASCII U+0020–U+007E, 5×7 glyphs, 6-pixel advance, 8-pixel line height, integer scales 1–4 and explicit alignment.

The C++ raster core now provides caller-owned tile initialization, circular-aperture clipping, RGB888→RGB565 conversion, filled rectangle/circle, 5×7 glyph drawing, multiline ASCII text layout and bounded z-ordered scene composition. The production font is stored as a 665-byte canonical binary and generated into firmware/browser tables; SHA-256 is `e5d8046aa2059f42632c20175d1adae984a83ff8c48494c0108114025ec3441e`. It is converted from Adafruit ST7565-LCD's public-domain 5×7 font data, with no runtime library dependency. The native deterministic R1 scene using this font now has golden SHA-256 `5aaefe361eaf0287fbbe3fe6e9afd376014e87d12400cc3620f4042401e60777` over little-endian RGB565 bytes. Host strict + ASan/UBSan tests passed in [run 46290570869](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46290570869). Native and Emscripten/WASM builds now produce the same production-font golden SHA-256 `5aaefe361eaf0287fbbe3fe6e9afd376014e87d12400cc3620f4042401e60777`; [workflow run 46290719217](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46290719217) PASS. The test prototype produced 5.4 KiB WASM + 8.2 KiB JS glue under Emscripten 3.1.69. This is not the complete browser preview bundle and does not prove ESP32-C3 runtime feasibility. R1 firmware-side WFS layout-to-scene integration is now implemented. The R1 projection uses a caller-supplied optional workspace so generic WFS package verification does not pay the extra per-object RAM cost. Adapter supports opaque filled rectangles/circles and WFS Mono text; unsupported objects are rejected. Web Studio now uses the same generated WFS Mono bitmap asset for compatible text preview. Exporter/validator feature-matrix enforcement, shared shape/clipping/background rendering and full Web Device Preview integration remain pending. R2 Emscripten CI also compiles the WFS validator + adapter and confirms direct and WFS pipeline framebuffers both match golden SHA-256 `5aaefe361eaf0287fbbe3fe6e9afd376014e87d12400cc3620f4042401e60777`; [run 46292563678](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46292563678) PASS. Prototype size: 62 KiB WASM + 8.4 KiB JS glue. Target resource measurements and broader golden scenes remain pending.


## 2026-11-30 — concrete LittleFS/NVS boot backend slice

**SOURCE IMPLEMENTED / INITIAL COMMIT STATUS SUPERSEDED BY CONDITIONAL APP_MAIN WIRING BELOW / ESP-IDF BUILD PENDING / HARDWARE BLOCKED.**

- Added `LittleFsBootStorageBackend` as a concrete implementation of the read-only `BootStorageBackend` boundary. It mounts through the existing `mount_littlefs_volume()` helper (whose configuration keeps `format_if_mount_failed=false`), loads the ordered two-copy metadata candidates through the existing `NvsMetadataSession`, checks the selected A/B path is a non-empty regular file, and delegates complete WFS1 verification to an injected callback.
- Partition label and mount path are constructor inputs rather than guessed constants. This deliberately avoids committing an unverified partition table or assuming flash capacity.
- The verifier callback contract requires read-only complete WFS1 verification and comparison of the verified package identity/digest with the NVS metadata. The adapter does not claim a file is valid merely because it exists.
- Registered the adapter in the ESP-IDF component build.

**At the time of this initial backend commit:** `app_main()` still used the Phase 0 smoke path. This limitation was superseded by the 2026-11-30 configurable boot-selection wiring documented below. The partition label/path remain empty by default; stale `.part` cleanup, storage transaction recovery, fallback-face rendering and physical mount/persistence are still outstanding. The initial backend commit itself had no CI evidence.


### Follow-up: bounded WFS1 verifier callback

- Added `verify_littlefs_boot_face()`: opens the selected slot read-only, wraps it as a random-access POSIX package source, runs the complete streaming WFS1 envelope + manifest + layout validation pipeline, and closes the descriptor before returning.
- Uses static caller-owned bounded buffers (no heap allocation and no large app_main stack allocation). Access to the shared workspace is guarded by `std::atomic_flag`, so concurrent callers fail fast rather than racing on the buffers; the lock is released on both open failure and normal completion.
- The verifier computes the full-file digest in a second bounded streaming pass after WFS1 envelope/manifest/layout validation. The `espidf_sha256_range()` declaration and `PackageRangeHashError::kOk` contract were checked against `wfs1_espidf_sha256.h` and `wfs1_package_source.h`.
- Boot coordinator diagnostics now preserve `kFaceFileIoError` when the previous-generation candidate itself encounters an I/O error; they no longer mask that uncertainty with the newest candidate's earlier missing/invalid status. A regression case was added to `boot_storage_coordinator_test.cpp`.
- Compares the canonical raw manifest design ID with NVS metadata and independently computes SHA-256 over the **entire package file** before comparing it with `package_sha256`. The WFS1 envelope's payload digest remains separately checked by the package verifier.
- Registered the verifier source in the ESP-IDF component.

**Verification status at the time of verifier introduction:** source inspection only; ESP-IDF compile/link, host tests, and hardware execution had not yet been run. The verifier is now conditionally wired into `app_main()` through explicit Kconfig values, which remain empty by default until the actual partition label/table and flash capacity are established. The callback's static workspace adds approximately 28.5 KiB of BSS, which must be included in later target RAM measurements.


### 2026-11-30 — shared boot verifier concurrency hardening

**SOURCE UPDATED / CI PENDING / HARDWARE BLOCKED.**

- Replaced the non-atomic `g_in_use` flag with `std::atomic_flag` acquire/release synchronization. This prevents concurrent boot-verifier calls from corrupting the shared static WFS workspace; a second caller returns `false` while the workspace is occupied.
- Removed the now-unneeded `<cerrno>` include. No package format, metadata, or storage behavior changed.
- The current ESP-IDF build and host test workflows must run against this commit before this change is marked build/test verified. Physical LittleFS access remains blocked.


### 2026-11-30 — boot rollback diagnostic correction

**SOURCE + REGRESSION TEST UPDATED / CI PENDING / HARDWARE BLOCKED.**

- When the newest face is known missing/invalid but validation of the previous-generation candidate encounters an I/O error, the coordinator now reports `kFaceFileIoError`. The old behavior incorrectly surfaced only the newest candidate's earlier failure reason, hiding the uncertainty encountered during rollback.
- The coordinator still selects built-in fallback and does not promote either candidate when an I/O error occurs. A host regression assertion covers the exact two-candidate sequence.
- This is a diagnostic correctness fix; it does not change the rollback acceptance policy or write to storage.


### 2026-11-30 — configurable boot-selection wiring in app_main

**SOURCE IMPLEMENTED / ESP-IDF BUILD PENDING / PARTITION CONFIGURATION EMPTY BY DEFAULT / HARDWARE BLOCKED.**

- Added `main/Kconfig.projbuild` with explicit LittleFS partition-label and VFS mount-path settings. Both default to empty; the firmware does not guess a partition name, mount path, flash size, or partition layout.
- `app_main()` now opens the NVS metadata session once and, only when both settings are explicitly provided, constructs `LittleFsBootStorageBackend`, supplies `verify_littlefs_boot_face()`, and calls `select_boot_face()`.
- When either setting is empty, custom-face selection remains disabled. The startup path reads the ordered metadata candidates for diagnostics only; it does not mount LittleFS or infer a storage location.
- The selected face is currently logged, not rendered. Built-in fallback rendering, custom face activation, runtime ownership and BLE/display startup are not implemented by this slice. The temporary Phase 0 task suspend remains.
- CI must compile both the default (empty configuration) path and, ideally, a configured compile variant before this integration is marked build-verified. Physical partition/mount testing still requires verified flash capacity and a real board.

### 2026-11-30 — boot storage tests, install commit planning, staging recovery and browser R1 preview

**SOURCE IMPLEMENTED / HOST TESTS PASS AT COMMIT 01f2276 / ESP-IDF BUILD PASS AT COMMIT ee425b4 / CONFIGURED LITTLEFS LINK BUILD ADDED AND PENDING / HARDWARE BLOCKED.**

#### Storage and boot

- Added `littlefs_boot_storage_backend_test.cpp` to the firmware host-test workflow. It exercises invalid configuration, no-format mount behavior, empty metadata, valid slot A, missing file, non-regular path rejection, newest-package invalidation and fallback to the previous valid generation. The test uses host stubs and temporary files; it does not prove physical LittleFS behavior.
- Hardened face staging path validation. A caller cannot alter a resolved slot-B path to point at slot A, redirect staging outside the expected directory, or use ambiguous/traversal mount path components.
- Added `recover_stale_face_staging_files()`. It removes only `A.part` and `B.part`, is idempotent, and preserves both published `.wfs` slots. `app_main()` invokes it only after LittleFS has mounted successfully and boot selection has completed. Transfers are currently non-resumable; this policy must be revisited before resumable transfer is introduced.
- Added `FaceInstallPlan` and `commit_published_face_metadata()`. The plan protects the face actually selected at boot, including an older generation selected after rollback, while advancing NVS generation from the newest valid metadata record. It refuses uncertain I/O boot states, binds `kCustomFaceReady` to the newest record and `kPreviousGenerationReady` to the previous record, re-reads metadata before commit, and rejects stale plans.
- Metadata commit is deliberately separate from package publication: caller must first complete staging, package verification and inactive-slot publication, then commit NVS metadata. If NVS commit/readback reports an error after publication, the package is not deleted; the result is treated as uncertain because the new NVS copy may nevertheless have reached flash. Next boot resolves the authoritative state using the dual-copy metadata and package verifier.
- The face install plan/commit host test covers first install, normal install, rollback-slot preservation, invalid/mismatched boot state, malformed metadata, stale plan rejection, successful NVS generation advance and a simulated NVS commit failure that nevertheless persists the new record.

#### RAM and build verification

- `BootVerifierStorage` now has a compile-time `sizeof` assertion against `kWfsV1MaximumPackageVerifyWorkspaceBytes` (28,480 bytes). This is the bounded static workspace; it excludes the atomic guard, other globals, task stacks and transient call frames.
- `firmware-build.yml` now runs `idf.py size-components` and includes a second build with explicit CI-only LittleFS partition-label/mount-path values. The default firmware configuration remains empty and does not guess the actual partition label, mount path, flash size or layout.
- The default build previously succeeded but its empty Kconfig values could allow link-time dead stripping of the optional LittleFS boot path. The configured build was added specifically to force that branch into the linked firmware; do not treat the configured link as verified until its workflow run passes.
- The build's current default partition table reports a 1 MiB smallest app partition and the generated app binary is 0x379a0 bytes (78% free in that app partition). The CI environment is configured for 2 MiB flash; this is not evidence of the physical board's flash capacity. Run `esptool --chip esp32c3 -p PORT flash-id` before finalizing the real partition layout.
- Runtime stack high-water measurement remains hardware-only. The existing `app_main` logging is retained for that future measurement; no claim of measured stack headroom is made here.

#### Browser R1 rendering

- Added a deterministic JavaScript R1 RGB565 framebuffer renderer in `web/rendering-r1-preview.js`, covering the same filled rectangle, filled circle, WFS Mono 5x7 text, aperture clipping, z-order, color conversion and little-endian serialization rules as the C++ renderer.
- The browser renderer's golden framebuffer SHA-256 matches the native and Emscripten/WASM golden hash: `5aaefe361eaf0287fbbe3fe6e9afd376014e87d12400cc3620f4042401e60777`.
- Integrated the framebuffer preview into the legacy object-editor canvas only when `WfsDeviceCompatibility.validateR1Design()` accepts the complete design. Transparent hit targets preserve selection/drag/resize interactions. Unsupported designs continue through the existing preview path rather than being approximated by R1.
- **Important remaining product integration gap:** the active 32-template Template Studio still renders its gallery/customizer through the independent 480×480 template renderer in `web/template-studio.js`. Many templates export raster image assets and use effects/dynamic objects that are explicitly outside the current R1 feature matrix. The new R1 framebuffer is therefore not yet the renderer for the active Template Studio preview, and the current R1 subset cannot reproduce all 32 templates on firmware. This is a renderer-scope decision, not a small wiring omission; see the next design discussion before expanding it.


## Runtime Coordinator integration — 2026-11-30

This addendum supersedes older statements in this file that say the boot coordinator is not wired to app_main or that no application-level degraded-state tests exist.

### Implementation

- Added `main/runtime/runtime_coordinator.h/.cpp`: a small portable lifecycle state machine. It owns no drivers, storage handles, buffers, BLE protocol or dynamic allocation.
- Added explicit lifecycle transitions for boot, platform readiness, storage readiness/degraded state, display readiness/degraded state, running/degraded running, transfer startup/active transfer and shutdown.
- Transfer is denied unless both storage and display report ready. BLE policy is OFF in all states except `TRANSFERRING`; a transfer request alone does not enable BLE. The future BLE adapter must report a successful session start before the coordinator reports BLE enabled.
- Integrated the coordinator into `main/app_main.cpp`. The Phase 0 path now reports platform and storage outcomes, explicitly reports display unavailable because no GC9A01 adapter is registered, enters `RUNNING_DEGRADED`, logs storage/display/BLE status and retains the temporary smoke-test suspend.
- `initialize_active_face_metadata()` now returns whether the configured persistent face-storage path is usable. Without verified LittleFS Kconfig partition/mount settings, it remains degraded and does not guess a partition.
- Added `tests/firmware/runtime_coordinator_test.cpp` covering healthy startup, storage/display failures, transfer gating, BLE state, failed transfer startup, invalid transitions and shutdown.
- Added hardware session instructions at `docs/phase0/HARDWARE_TEST_SESSION_2026-11-30.md`.

### Verification evidence

| Gate | Result | Evidence |
|---|---|---|
| Runtime Coordinator host tests | PASS | Firmware host workflow [run 46340955095](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46340955095) |
| Runtime Coordinator ASan/UBSan | PASS | Same run; both runtime test steps completed successfully |
| ESP-IDF 5.3.2 default build | PASS | Firmware build [run 46340695795](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46340695795) |
| ESP-IDF configured LittleFS boot-selection build | PASS | Same run; separately configured sdkconfig build and size-components completed |
| Physical ESP32-C3 boot/NVS/Flash | BLOCKED | No board log or measured Flash ID has been supplied in this session |
| GC9A01 output / rendering / BLE transfer | INCOMPLETE | Display and BLE adapters are not integrated; the current firmware does not light the panel or run a transfer session |

### Hardware test boundary

The current firmware is suitable for the Phase 0 MCU/boot smoke test only after the actual Flash JEDEC ID/capacity is read and the resolved partition/flash-size configuration is checked. Do not erase Flash or NVS. The current expected runtime log is `running_degraded`, `display=unavailable`, `ble=off`; this is intentional until real adapters exist. Follow the hardware test session document and record observed logs rather than inferring a PASS from CI.



## 2026-11-30 — GC9A01 panel adapter source slice

**SOURCE IMPLEMENTED / DEFAULT + LITTLEFS ESP-IDF BUILDS PASS / HOST REGRESSION PASS / HARDWARE BLOCKED.**

- Added the pinned Espressif `espressif/esp_lcd_gc9a01` 2.0.4 managed component and registered its ESP-IDF dependencies. The default ESP-IDF 5.3.2 build/link step passed in workflow run `46374955797`; the configured LittleFS variant is still running.
- Added `Gc9a01Display` using SPI2, the existing board pin map and 20 MHz SPI mode 0. The component convenience macro is deliberately avoided because it configures 80 MHz.
- Added a bounded tile write API: maximum 32×32 RGB565, a 2,048-byte aligned wire buffer, MSB-first pixel serialization, bounds/stride validation, and no full 240×240 framebuffer. DMA completion is synchronized before the shared transfer buffer can be reused.
- Added `render_scene()` to render a complete R1 scene in successive 32×32 tiles using a second 2,048-byte workspace (4,096 bytes total). The call is explicit and synchronous; no timer or periodic full-screen redraw loop is started.
- `app_main()` now starts a static-lifetime adapter and sends a static `12:00 / WFS R1` diagnostic scene through the tile renderer. Runtime display readiness means panel initialization and SPI transfer completion only; no physical display output is claimed.
- Panel inversion, orientation, RGB/BGR order and module-specific reset behavior remain hardware-validation items. Scene-to-tile iteration and runtime coordinator integration are the next software gates.
- The diagnostic screen remains the fallback during this temporary bring-up path; no backlight/sleep policy exists yet. Use USB power for testing, not unattended battery operation.
- The active-face scene loader re-verifies the package after boot selection and keeps only bounded static JSON/object workspaces; the package file descriptor is closed after the layout has been adapted. Scene text views point into module-owned static layout storage and remain valid until the next load. R1 projection + renderer records add at most 8 KiB static scratch (compile-time bounded), in addition to the existing 28,480-byte streaming verifier workspace.
- CI build run `46376316564`: default and configured-LittleFS ESP-IDF 5.3.2 builds PASS; `libmain.a` DRAM contribution 39,309 bytes (35,136 `.data`, 4,173 `.bss`); app image `0x5FFE0` bytes with `0xA0020` bytes free in the 1 MiB factory partition.
- Host regression run `46376353738`: storage, metadata, boot selection, rendering, WFS adapter and serializer suites PASS, including ASan/UBSan jobs.
- `dependencies.lock` is now synchronized with the manifest and pins `espressif/esp_lcd_gc9a01` 2.0.4; lock content was generated by ESP-IDF Component Manager, not manually fabricated.
- RGB565 serializer host tests and ASan/UBSan passed in workflow run `46374671728`.
- Detailed boundary and verification plan: `docs/phase0/DISPLAY_DRIVER_DESIGN.md`.


## 2026-11-30 — face install transaction orchestration

**SOURCE IMPLEMENTED / HOST REGRESSION PASS / DEFAULT + LITTLEFS ESP-IDF BUILDS PASS / HARDWARE AND BLE INTEGRATION NOT STARTED.**

- Added FaceInstallCoordinator to connect install-plan derivation, package staging, caller-supplied WFS verification, inactive-slot publication and dual-copy NVS metadata commit.
- The coordinator independently checks that the resolved target slot matches the install plan. The commit step re-reads metadata candidates to reject stale plans.
- The coordinator distinguishes failure before publication from metadata-commit failure after publication. It never deletes a published package; uncertain NVS outcomes are resolved by boot-time metadata recovery.
- FacePackageStager now implements a small staging port so the coordinator can be host-tested with a fake port. Host test coverage includes successful orchestration and rejection of a target-slot mismatch.
- Host CI run 46379236107 PASS: the complete regression suite passed, including face-install coordinator success and protected-slot mismatch tests under the normal and ASan/UBSan builds. Firmware CI run 46378699474 passed both default and configured-LittleFS ESP-IDF build steps; the complete workflow passed, including component size reporting: image 0x5FFE0 bytes, 0xA0020 bytes (63%) free in the 1 MiB factory partition, and libmain.a DRAM contribution 39,309 bytes (.data 35,136, .bss 4,173).
- The coordinator is not yet called by BLE transfer or app_main(). WFS verifier callback integration, real LittleFS I/O, power-cut testing, target RAM measurement and physical validation remain open.
- No erase, format, partition flashing or physical hardware test was performed in this implementation step.


## 2026-11-30 — staged package verifier callback

- Added verify_staged_wfs_package(), a concrete FaceInstallCoordinator-compatible callback that validates the complete WFS1 package from a read-only PackageSource, extracts its canonical design ID, and calculates the full package SHA-256.
- Reuses the existing bounded static verifier workspace and serialization guard; no duplicate 28,480-byte workspace is introduced.
- Generation and slot are deliberately not taken from the package. The install transaction assigns them from the boot-selected state and rechecked NVS metadata.
- Host regression run 46380782911 PASS, including successful install orchestration, target-slot mismatch rejection, verifier rejection without publication/NVS mutation, and metadata-commit failure after publication without aborting the published package. The fallback-with-no-valid-custom-face plan now targets slot A, matching the first-install path resolver. ESP-IDF build run 46379669927 PASS for the staged WFS verifier. Build run 46380467217 has passed the default build and is still building the configured LittleFS variant. BLE integration and physical LittleFS verification remain open.


## 2026-11-30 — WFS VERIFY/APPLY transaction boundary

- FacePackageStager now exposes verify_staged() and publish_verified() as separate phases. The staging file remains unpublished after VERIFY; APPLY performs the inactive-slot rename.
- FaceInstallCoordinator exposes verify() and apply(); finish() remains as a convenience wrapper for callers that do not need protocol-level separation.
- The host test now asserts that NVS metadata remains at generation 7 after VERIFY and advances only after APPLY. The fake stager covers both phases; host CI run 46381631233 passed the complete suite.
- ESP-IDF build run 46381536289 is validating the same two-phase code; final completion has not yet been checked.
- Added WFS_BLE_PROTOCOL.md from the Web Studio transport implementation, including exact GATT UUIDs, 16-byte frame header, CRC16, message IDs, capability fields, DATA ACK layout and retry behavior. This is a compatibility specification, not a claim of BLE implementation or hardware validation.


## 2026-11-30 — portable WFS v1 BLE protocol core

- Added a transport-independent WFS frame codec with exact Web-compatible 16-byte header, little-endian fields, CRC-16/CCITT and separate control/data payload limits.
- Centralized the exact WFS v1 and legacy GATT UUIDs from the Web client.
- Added bounded DATA payload parsing, 14-byte DATA ACK encoding and a stop-and-wait receiver with strict transfer ID/index/length checks.
- The receiver caches only the most recent 216-byte chunk so an identical retry is acknowledged without writing the package bytes twice; conflicting duplicate and out-of-order chunks are rejected.
- Host CI run 46382498932 PASS, including normal and ASan/UBSan runs for the new protocol core.
- ESP-IDF build runs for the new transport source are still running. No GATT server, radio initialization, MTU negotiation or hardware BLE transfer is implemented/verified yet.


## 2026-11-30 — WFS BLE transport and storage transaction integration

- Enabled the built-in ESP-IDF NimBLE host/controller configuration. Peripheral and broadcaster roles are enabled; Central/Observer, security and NVS persistence are disabled. The configured firmware build passed in [run 46396641524](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46396641524). This proves configuration/build compatibility only; the radio is not initialized by `app_main()`.
- Added a shared RX sequence guard for Control RX and Data RX. It validates the session ID and contiguous uint16 sequence stream; only an exact byte-for-byte retry of the immediately preceding DATA frame may reuse a sequence number. Host strict + ASan/UBSan passed in [run 46406199963](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46406199963).
- Added `WfsTransferSession`: bounded transfer metadata, stop-and-wait DATA, idempotent chunk retry, complete-package gate before VERIFY, and a separate APPLY transition. Host strict + ASan/UBSan passed in [run 46406609031](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46406609031).
- Added `WfsFaceInstallStorage`, a concrete adapter that connects the transfer session to `FaceInstallCoordinator`, LittleFS free-space checks, inactive A/B slot resolution and the existing NVS metadata session. The adapter verifies the BEGIN design ID and payload SHA-256 against the validated WFS1 manifest/header before allowing APPLY. ESP-IDF 5.3.2 default and configured-LittleFS builds both PASS in [run 46407602027](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46407602027), commit `8b25829dedb0a084516be2dc087f276534ca9325`.
- The GATT server now registers WFS v1 Control/Data RX/TX plus the legacy service, queues RX work away from the NimBLE host task, and provides advertising/connection/MTU callbacks. The WFS dispatcher implements HELLO, CAPABILITIES, STATUS, FACE STATUS, BEGIN, DATA, VERIFY, APPLY and ABORT, and connects to the storage adapter. The advertised upload subset is deliberately limited to R1 text and shape (el=t,s); images are disabled because the current firmware renderer does not yet support image objects. start_watch_ble() / stop_watch_ble() are runtime-gated controls for a future Menu → Connectivity UI; app_main() does not start BLE at boot. Latest ESP-IDF compile is pending.
- No physical flash, NVS erase, LittleFS format, BLE radio start or hardware transfer was performed. Existing published face files and NVS metadata were not modified.


## 2026-11-30 — WFS v1 GATT, command dispatcher and on-demand service

- Added WfsBleGattServer: exact WFS v1 and legacy UUID tables, single-peripheral advertising, bounded RX queue and worker task. Package verification and storage work execute on the worker, not the NimBLE host callback.
- Added WfsProtocolHandler: HELLO/session setup, shared RX sequence validation, duplicate DATA retry handling, capabilities/status responses, and BEGIN/DATA/VERIFY/APPLY/ABORT dispatch. JSON input/output is bounded by the Web client control payload limit.
- Connected the dispatcher to WfsFaceInstallStorage through WfsBleService. The service is inert at construction and only starts when start_watch_ble() is called after the runtime coordinator grants transfer permission. stop_watch_ble() drains the worker, stops NimBLE, and aborts only unfinished staging state. A successful APPLY invokes the existing R1 scene loader/renderer to redraw the newly selected face immediately; the APPLY acknowledgement also reports displayUpdated.
- NimBLE shutdown follows the pinned ESP-IDF 5.3.2 nimble_port_stop() then nimble_port_deinit() lifecycle; startup failure paths do not call nimble_port_stop() before a host task exists.
- Current advertised compatibility is intentionally narrow: text and basic shape only (el=t,s), no image assets. The current renderer accepts filled rectangles/circles and WFS Mono text; the staged-package and boot validators now run the production R1 layout-to-scene adapter and reject anything it cannot render.
- The legacy GATT characteristic is present for Web client connection compatibility, but legacy settings commands are not implemented by this WFS service.
- Verification boundary: the complete GATT + WFS dispatcher + on-demand runtime controls + immediate APPLY redraw passed both default and configured-LittleFS ESP-IDF builds in run 46427138314 (commit 23e97e1). A subsequent tightening that runs the production R1 scene adapter during staged/boot verification is under CI in run 46427438997 (commit 3369359); host tests for that revision passed in run 46427439046. Host regression covers the portable protocol/transfer/storage cores, not NimBLE radio behavior. No radio start, phone connection, ATT MTU negotiation or physical transfer has been tested.

## 2026-12-12 — WFS dispatcher hardening and host regression

This entry supersedes the earlier latest ESP-IDF compile is pending wording above where it conflicts with the verification results recorded here.

- Tightened the WFS control JSON parser to require exactly one complete JSON object followed only by JSON whitespace. Valid-prefix-plus-trailing-garbage payloads are rejected.
- Added tests/firmware/wfs_protocol_handler_test.cpp. It exercises malformed/trailing JSON rejection, valid HELLO and nonzero session creation, whitespace acceptance, CAPABILITIES/STATUS/FACE STATUS responses, shared TX sequence progression, RX sequence-gap rejection without consuming the expected sequence, wrong-session rejection, and the deliberate absence of WFS semantics on the legacy channel.
- The dispatcher host suite compiles with C++17 strict warnings and passes AddressSanitizer + UndefinedBehaviorSanitizer as part of the complete host workflow: [run 48973985339](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/48973985339).
- The ESP-IDF 5.3.2 build for the parser hardening commit is still running in [run 48973631137](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/48973631137). The preceding GATT/dispatcher integration build passed both default and configured-LittleFS variants in [run 46428275727](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46428275727).
- Scope remains deliberately limited to WFS v1 text and basic filled shapes (el=t,s); image upload is disabled. The legacy GATT service exists for Web Bluetooth connection compatibility, but legacy settings commands are not implemented by this WFS service.
- Important integration boundary: start_watch_ble() / stop_watch_ble() exist, but the current app_main() is still the Phase 0 diagnostic smoke test and ends by suspending its task. No watch-side Menu → Connectivity input path calls start_watch_ble() yet. Therefore the radio remains off after boot as required, but the user cannot yet start advertising through a completed on-watch UI.
- CONFIG_BT_NIMBLE_ATT_PREFERRED_MTU=247 is configured and the GATT server records the negotiated MTU. The required 247-byte MTU and 240-byte WFS frames still need a real Web Bluetooth client test; host tests do not prove OS-level MTU negotiation.
- No physical flash, BLE radio start, phone connection, hardware transfer, NVS erase, or LittleFS format was performed. No published A/B face or active metadata was modified.


## 2026-12-13 — single-button runtime menu and explicit BLE control

- Replaced the Phase 0 permanent `vTaskSuspend()` with a low-duty event loop. It samples BOOT every 20 ms and sleeps between samples; no busy wait or periodic display redraw is introduced.
- Added portable button gesture logic with 35 ms debounce and 900 ms long-press recognition. Hold BOOT to open/close Connectivity; tap while the menu is open to start or stop BLE.
- GPIO9 is configured active-low with pull-up only after normal boot. GPIO9 is a strapping/BOOT pin: do not hold BOOT during reset while testing the menu. Download-mode behavior is not changed.
- Added a compact on-panel menu showing BLE OFF/ON and the one-button gestures. Exiting restores the selected WFS face or the diagnostic fallback.
- Added a display mutex so menu redraws and the BLE worker's post-APPLY redraw cannot concurrently use the SPI display adapter.
- BLE remains OFF after boot. Existing runtime gates continue to reject BLE start if storage or display is degraded; a build without configured LittleFS service also rejects start safely.
- Added host tests for debounce, short/long press, menu state and uint32 millisecond rollover; CI runs strict warnings plus ASan/UBSan.
- Verification: host workflow [run 49010746583](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/49010746583) PASS, including button gesture tests under strict warnings and ASan/UBSan. The first ESP-IDF build attempt exposed a GPIO API type mismatch (`int` versus `gpio_num_t`); this was corrected by explicitly casting the configured BOOT pin in commit `0314c58`. The corrected ESP-IDF build [run 49011142256](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/49011142256) subsequently completed PASS for both default and configured-LittleFS variants, including RAM/Flash size reporting. GPIO9 electrical behavior, screen legibility, BLE advertising, phone connection, MTU negotiation and WFS upload still require hardware testing. No flash/NVS erase, LittleFS format or device flashing was performed.


## 2026-12-25 — single-button BLE menu audit and ATT MTU transfer gate

- Reconciled the current branch source: the single-button Connectivity menu is already integrated in `app_main.cpp`; the previous 2026-12-12 note saying there was no watch-side menu is superseded by the 2026-12-13 implementation entry.
- The corrected menu integration build completed successfully in ESP-IDF 5.3.2 for both default and configured-LittleFS variants: [workflow 49011142256](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/49011142256). Button gesture host tests (debounce, short/long press, menu state and uint32 millisecond rollover) passed in [workflow 49010746583](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/49010746583), including strict warnings and ASan/UBSan.
- Added an explicit ATT MTU transfer requirement: the fixed Web sender can transmit a 240-byte WFS frame only when ATT MTU is at least 247. A valid BEGIN is now rejected at the GATT boundary when the negotiated MTU is below 247, before the worker starts a staging transaction. This is intentionally a fail-fast guard; dynamic smaller chunks are not advertised because the current Web client does not request or negotiate them.
- Added portable host assertions for MTU boundaries 23, 242, 246, 247 and 517, plus the 240-byte frame arithmetic. Firmware CI must validate the GATT integration and host CI must validate the helper before this change is marked PASS.
- GPIO9 remains a BOOT/strapping pin. Configure/read it only after normal boot; do not hold BOOT during reset while testing. The physical button electrical levels, menu readability, BLE advertising, negotiated MTU, phone connection and full upload remain hardware/browser tests.
- No physical flash, NVS erase, LittleFS format, BLE radio start or device flashing was performed.


## 2026-12-25 — ATT MTU arithmetic correction

- Source audit found the previous minimum ATT MTU constant was over-restrictive: a 240-byte GATT value requires ATT MTU 243 because a Write Request contributes 3 bytes of ATT overhead. The previous threshold of 247 was the preferred MTU, not the minimum.
- Updated the portable requirement to derive from `kWfsFrameHeaderBytes + kWfsDataPayloadMaximum + 3`, currently 243 bytes. MTUs 243–246 are now accepted; 242 and below are rejected before BEGIN can reserve staging storage. NimBLE's preferred MTU remains 247.
- Updated host boundary assertions and protocol documentation. Host + ASan/UBSan regression passed in [run 51775020997](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/51775020997) on source commit `ad7240f`. The ESP-IDF build is still running in [run 51775020943](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/51775020943). This is not evidence of OS/browser MTU negotiation; phone-side behavior remains a hardware/browser test.
