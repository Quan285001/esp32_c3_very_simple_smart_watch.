# Project Handoff Snapshot — ESP32-C3 Smart Watch

> **Branch:** firmware/phase0-foundation  
> **Latest implementation commit:** `1e04cc5e1c8518175388827064a01446aaf27164`  
> **Latest ESP-IDF build:** PASS — [run 46340695795](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46340695795)  
> **Latest host + ASan/UBSan suite:** PASS — [run 46340955095](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46340955095).  
> **Latest frontend regression suite:** PASS — [run 46292988594](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46292988594).  
> **Snapshot date:** 2026-11-30  
> **Purpose:** concise transfer status and verification index; not a second architecture handbook.

Read the [Project Technical Handbook](README.md) first. It is the canonical source for architecture, hardware assumptions, technical decisions and system behavior. Detailed rendering requirements live in [Rendering Specification](handbook/RENDERING.md). Review rules live in [AI Review Brief](handbook/AI_REVIEW_BRIEF.md).

Older chronological implementation notes were preserved in [Archived Handoff History](archive/PROJECT_HANDOFF_HISTORY_2026-11-29.md). That archive is historical evidence only; it may contain superseded plans and statuses.

## Current product state

| Area | Status | Boundary |
|---|---|---|
| Watch Face Studio | SOURCE EXISTS | Static HTML/CSS/JS app and WFS1 exporter; browser preview is not a shared deterministic renderer. |
| Firmware foundation | PHASE 0 | ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 managed component; not a complete watch firmware. |
| WFS1 validation | IMPLEMENTED IN SOURCE | Envelope, bounded JSON, manifest/assets, layout and package verification layers exist. |
| Streaming source / hash | IMPLEMENTED IN SOURCE | POSIX/VFS descriptor source and incremental mbedTLS SHA-256 adapter exist. |
| Storage primitives | PARTIAL SOURCE IMPLEMENTATION | LittleFS/NVS read-only boot selection is wired in app_main when explicit partition config is supplied; stale .part cleanup and face-install metadata commit planning exist. Physical persistence and full transfer/apply/rollback remain pending. |
| BLE transfer / apply | NOT IMPLEMENTED END-TO-END | Runtime policy gate exists, but no BLE controller/transport session, ACK path or end-to-end apply/rollback integration exists. |
| Renderer / GC9A01 runtime | PARTIAL R1 CORE | Tile raster primitives, WFS layout-to-scene adapter, RGB565, rectangle/circle, multiline text layout, bundled WFS Mono font and bounded z-ordered scene composer are implemented and host-tested. Native/Emscripten golden output matches byte-for-byte for the narrow R1 fixture. Active Template Studio integration, complete Design Runtime, GC9A01 adapter and target resource measurements remain incomplete. |
| Physical board | BLOCKED | Boot, flash capacity, strapping, panel, BLE, NVS/LittleFS persistence and performance remain unverified. |

## Current source inventory

main/CMakeLists.txt registers the application entry point plus runtime/, wfs/, storage/ and rendering/ foundations. The implemented source groups include:

- main/wfs/: WFS1 package reader, JSON syntax validator, manifest validator, layout validator, package verification orchestrator, generic and POSIX/VFS package sources, POSIX package writer, ESP-IDF mbedTLS SHA-256 adapter.
- main/storage/: LittleFS volume ownership adapter, read-only boot face-selection coordinator, active-face metadata codec, portable two-copy metadata store, ESP-IDF NVS backend/session, FacePackageStager and face-install metadata commit planning.
- main/runtime/: portable lifecycle coordinator with strict state transitions, degraded-state handling and BLE transfer gating.
- main/rendering/: bounded caller-owned tile raster core, text layout, scene composer and generated WFS Mono 5×7 font table. The canonical font bytes are `shared/rendering/wfs-mono-5x7-v1.bin`; the browser representation is `web/rendering-assets.js`.
- tests/firmware/: host suites for validators, package verification/source/writer, metadata/NVS, LittleFS mount ownership, boot selection policy and staging. Exact workflow coverage is defined in `.github/workflows/firmware-host-tests.yml`, `.github/workflows/face-staging-tests.yml` and `.github/workflows/rendering-wasm.yml`.

Source presence is not proof of target runtime. app_main.cpp initializes Arduino, runs SHA/memory checkpoints, and opens NVS metadata read-only. When explicit LittleFS partition-label/mount-path Kconfig values are present, it constructs the concrete boot backend, selects a validated face/fallback and cleans stale staging files after a successful mount. RuntimeCoordinator receives platform/storage/display outcomes. Because the GC9A01 adapter is not integrated, app_main reports display unavailable, enters RUNNING_DEGRADED, keeps the BLE session OFF and suspends the temporary Phase 0 smoke task.

## Rendering progress and evidence

- R1 native golden scene uses the bundled production WFS Mono 5×7 font. SHA-256 of the little-endian 240×240 RGB565 output: `5aaefe361eaf0287fbbe3fe6e9afd376014e87d12400cc3620f4042401e60777`.
- Font asset SHA-256: `e5d8046aa2059f42632c20175d1adae984a83ff8c48494c0108114025ec3441e`. C++ and browser tables are generated from the same 665-byte canonical binary; CI runs the generator in `--check` mode.
- Native host + ASan/UBSan R1 scene/renderer tests passed in [run 46290570869](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46290570869).
- Native direct-scene and WFS JSON→validator→adapter→renderer paths, plus Emscripten equivalents, all produce SHA-256 `5aaefe361eaf0287fbbe3fe6e9afd376014e87d12400cc3620f4042401e60777`. The narrow prototype including WFS validator + adapter produced 62 KiB `.wasm` + 8.4 KiB JS glue with Emscripten 3.1.69; this is not the full Web preview bundle and says nothing about ESP32 runtime cost.
- R1 normalized object records are allocated only when a caller supplies the optional R1 workspace; generic WFS package verification retains its original compact object-record footprint.

## Important implementation boundaries

- PackageView, ManifestView, LayoutView and PackageVerifyView are non-owning. The original package/backing source, source context/file descriptor, and caller-owned workspace arrays must remain alive and immutable until all returned views are no longer used. Reusing the workspace invalidates previous views.
- The compile-time WFS streaming scratch budget is 28,480 bytes on the asserted 32-bit ESP32-C3 ABI: manifest buffer 8,192 + layout buffer 16,384 + I/O buffer 512 + asset/object record arrays 3,392. This is a sizeof-derived capacity budget with a compile-time assertion, not a runtime heap/stack measurement. It excludes source storage, descriptors, view descriptors and task stack.
- The LittleFS adapter sets format_if_mount_failed=false and grow_on_mount=false. Its host stub test simulates registration failure and verifies the module does not claim ownership. The boot coordinator accepts up to two metadata candidates ordered newest-first and tries the previous generation when the newest face is missing or invalid. app_main now wires this policy to the concrete LittleFS/NVS backend when explicit Kconfig mount settings are provided. Physical LittleFS persistence remains untested.
- The intended mount-failure policy is degraded operation, not reboot or auto-format: preserve the built-in fallback face independently of LittleFS, disable custom-face access and transfer until storage recovery. The read-only selection policy is now host-testable; actual degraded boot and visible fallback rendering remain unimplemented.
- FacePackageStager is a staging/publication primitive. FaceInstallPlan and metadata commit primitives now exist, but full transfer-to-apply orchestration and power-cut recovery are not yet integrated.
- BLE pairing/bonding is not decided. The transport is not implemented. Revisit the minimum acceptable connection authorization when selecting/integrating the BLE stack; do not assume CRC/SHA-256 provides peer authentication.

## Verification status for this snapshot

| Check | Status |
|---|---|
| Firmware host tests + ASan/UBSan | PASS — [run 46340955095](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46340955095), including Runtime Coordinator normal/degraded/transfer/shutdown tests and the existing WFS/storage/rendering suites |
| ESP-IDF 5.3.2 compile/link | PASS — [run 46340695795](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46340695795), including default and separately configured LittleFS boot-selection builds |
| Face staging strict host tests + ASan/UBSan | PASS — [run 46283322346](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46283322346); this run predates the latest metadata-candidate changes, which do not modify staging |
| Physical board / LittleFS / NVS persistence | BLOCKED — board unavailable; no hardware behavior is claimed |
| Runtime lifecycle | PARTIAL IMPLEMENTATION — RuntimeCoordinator is integrated into Phase 0 app_main boot diagnostics; actual display, BLE and full runtime task loop remain incomplete |


## Immediate next work

1. Before flashing on the physical board, run esptool chip-id and flash-id, record the detected Flash capacity, and compare it with the resolved build/partition configuration. Follow the [2026-11-30 hardware test session](phase0/HARDWARE_TEST_SESSION_2026-11-30.md).
2. Complete physical boot/NVS checks and repeated cold boots; record serial logs and board revision. Physical LittleFS persistence remains a separate gate.
3. Implement and host-test a real GC9A01 adapter, then verify GPIO strap/reset behavior and panel output on the board.
4. Integrate the WFS Design Runtime with the R1 renderer and active Template Studio feature constraints; expand only through versioned, measured feature gates.
5. Add explicit user transfer control and BLE Stop-and-Wait only after storage ACK/durability semantics are settled; keep BLE off outside the transfer session.
6. Add power management and target performance measurements after the display/runtime workload is real.

## Related technical records

- [Phase 0 status and CI gates](phase0/PHASE0_STATUS.md)
- [WFS v1 frontend/protocol audit](phase0/WFS_V1_AUDIT.md)
- [Storage design and recovery contract](phase0/STORAGE_DESIGN.md)
- [Board configuration and hardware preflight](phase0/BOARD_CONFIGURATION.md)
- [2026-11-30 hardware test session](phase0/HARDWARE_TEST_SESSION_2026-11-30.md)
- [Runtime Coordinator lifecycle contract](phase0/RUNTIME_COORDINATOR.md)

## Evidence and handoff rules

- Report PASS / FAIL / INCOMPLETE / BLOCKED per gate.
- Include the source commit, workflow run and exact test scope.
- A host test does not prove ESP-IDF integration or hardware behavior.
- An ESP-IDF build proves compile/link only.
- WFS parsing/validation is not rendering or end-to-end synchronization.
- No hardware validation is claimed until a board run has produced evidence.
