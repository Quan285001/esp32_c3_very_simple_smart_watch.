# Project Handoff Snapshot — ESP32-C3 Smart Watch

> **Branch:** firmware/phase0-foundation  
> **Latest implementation commit:** `ec3abf6168de90e31815e77d577a1bb8610a7531`  
> **Latest ESP-IDF build:** PASS — [run 46292361535](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46292361535)  
> **Latest host + ASan/UBSan suite:** PASS — [run 46292818126](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46292818126).  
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
| Storage primitives | PARTIAL SOURCE IMPLEMENTATION | LittleFS mount adapter, two-copy metadata store/NVS session, ordered metadata candidates, previous-generation face fallback policy and face-package staging exist; concrete boot wiring, stale-part recovery and apply/rollback integration are pending. |
| BLE transfer / apply | NOT IMPLEMENTED END-TO-END | No active transfer manager, runtime ACK path or metadata-coupled apply/rollback. |
| Renderer / GC9A01 runtime | PARTIAL R1 CORE | Tile raster primitives, RGB565, rectangle/circle, multiline text layout, bundled WFS Mono font, bounded z-ordered scene composer and native golden framebuffer are implemented and host-tested. Native/Emscripten builds produce byte-identical production-font RGB565 golden output. WFS layout adapter, feature-matrix enforcement, Web preview integration, ESP32-C3 resource measurements and GC9A01 adapter remain incomplete. |
| Physical board | BLOCKED | Boot, flash capacity, strapping, panel, BLE, NVS/LittleFS persistence and performance remain unverified. |

## Current source inventory

main/CMakeLists.txt registers the application entry point plus the wfs/ and storage/ foundations. The implemented source groups include:

- main/wfs/: WFS1 package reader, JSON syntax validator, manifest validator, layout validator, package verification orchestrator, generic and POSIX/VFS package sources, POSIX package writer, ESP-IDF mbedTLS SHA-256 adapter.
- main/storage/: LittleFS volume ownership adapter, read-only boot face-selection coordinator, active-face metadata codec, portable two-copy metadata store, ESP-IDF NVS backend/session and FacePackageStager.
- main/rendering/: bounded caller-owned tile raster core, text layout, scene composer and generated WFS Mono 5×7 font table. The canonical font bytes are `shared/rendering/wfs-mono-5x7-v1.bin`; the browser representation is `web/rendering-assets.js`.
- tests/firmware/: host suites for validators, package verification/source/writer, metadata/NVS, LittleFS mount ownership, boot selection policy and staging. Exact workflow coverage is defined in `.github/workflows/firmware-host-tests.yml`, `.github/workflows/face-staging-tests.yml` and `.github/workflows/rendering-wasm.yml`.

Source presence is not proof of target runtime. app_main.cpp currently initializes Arduino, runs SHA/memory smoke checks, opens NVS metadata read-only and suspends the temporary smoke-test task. It does not mount LittleFS, render a face, initialize the panel or run BLE.

## Rendering progress and evidence

- R1 native golden scene uses the bundled production WFS Mono 5×7 font. SHA-256 of the little-endian 240×240 RGB565 output: `5aaefe361eaf0287fbbe3fe6e9afd376014e87d12400cc3620f4042401e60777`.
- Font asset SHA-256: `e5d8046aa2059f42632c20175d1adae984a83ff8c48494c0108114025ec3441e`. C++ and browser tables are generated from the same 665-byte canonical binary; CI runs the generator in `--check` mode.
- Native host + ASan/UBSan R1 scene/renderer tests passed in [run 46290570869](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46290570869).
- Native direct-scene and WFS JSON→validator→adapter→renderer paths, plus Emscripten equivalents, all produce SHA-256 `5aaefe361eaf0287fbbe3fe6e9afd376014e87d12400cc3620f4042401e60777`. The narrow prototype including WFS validator + adapter produced 62 KiB `.wasm` + 8.4 KiB JS glue with Emscripten 3.1.69; this is not the full Web preview bundle and says nothing about ESP32 runtime cost.
- R1 normalized object records are allocated only when a caller supplies the optional R1 workspace; generic WFS package verification retains its original compact object-record footprint.

## Important implementation boundaries

- PackageView, ManifestView, LayoutView and PackageVerifyView are non-owning. The original package/backing source, source context/file descriptor, and caller-owned workspace arrays must remain alive and immutable until all returned views are no longer used. Reusing the workspace invalidates previous views.
- The compile-time WFS streaming scratch budget is 28,480 bytes on the asserted 32-bit ESP32-C3 ABI: manifest buffer 8,192 + layout buffer 16,384 + I/O buffer 512 + asset/object record arrays 3,392. This is a sizeof-derived capacity budget with a compile-time assertion, not a runtime heap/stack measurement. It excludes source storage, descriptors, view descriptors and task stack.
- The LittleFS adapter sets format_if_mount_failed=false and grow_on_mount=false. Its host stub test simulates registration failure and verifies the module does not claim ownership. The boot coordinator now accepts up to two metadata candidates ordered newest-first and tries the previous generation when the newest face is missing or invalid. It is still not wired to concrete LittleFS/NVS adapters or app_main(); no physical filesystem test exists yet.
- The intended mount-failure policy is degraded operation, not reboot or auto-format: preserve the built-in fallback face independently of LittleFS, disable custom-face access and transfer until storage recovery. The read-only selection policy is now host-testable; actual degraded boot and visible fallback rendering remain unimplemented.
- FacePackageStager is a staging/publication primitive only. It does not commit active-face metadata or implement full slot recovery.
- BLE pairing/bonding is not decided. The transport is not implemented. Revisit the minimum acceptable connection authorization when selecting/integrating the BLE stack; do not assume CRC/SHA-256 provides peer authentication.

## Verification status for this snapshot

| Check | Status |
|---|---|
| Firmware host tests + ASan/UBSan | PASS — [run 46287528361](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46287528361), including the new tile raster and bitmap-glyph tests plus all existing WFS/storage suites |
| ESP-IDF 5.3.2 compile/link | PENDING — [run 46287519906](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46287519906); compile/link only when completed |
| Face staging strict host tests + ASan/UBSan | PASS — [run 46283322346](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46283322346); this run predates the latest metadata-candidate changes, which do not modify staging |
| Physical board / LittleFS / NVS persistence | BLOCKED — board unavailable; no hardware behavior is claimed |
| Full boot integration / display renderer / BLE transfer | INCOMPLETE — coordinator is portable policy code, not yet wired to app_main or a concrete boot backend |


## Immediate next work

1. Continue storage application integration, but do not finalize the LittleFS partition label/size or wire a mount path until the board flash capacity is read with flash-id.
2. Define stale staging-file recovery and the complete inactive-slot → metadata commit → apply/rollback lifecycle; preserve the active face on every failure.
3. Finish R1: add/hash-pin the font glyph table, deterministic text layout and scene composition, enforce the shared device feature matrix in exporter/firmware validation, and add golden framebuffer fixtures. Then begin the bounded native/WASM feasibility prototype.
4. Implement BLE Stop-and-Wait only after storage ACK/durability semantics and renderer input contracts are clear.
5. When the board is available, run flash-id before final partition sizing, then perform hardware boot, NVS/LittleFS, panel and resource measurements.

## Related technical records

- [Phase 0 status and CI gates](phase0/PHASE0_STATUS.md)
- [WFS v1 frontend/protocol audit](phase0/WFS_V1_AUDIT.md)
- [Storage design and recovery contract](phase0/STORAGE_DESIGN.md)
- [Board configuration and hardware preflight](phase0/BOARD_CONFIGURATION.md)

## Evidence and handoff rules

- Report PASS / FAIL / INCOMPLETE / BLOCKED per gate.
- Include the source commit, workflow run and exact test scope.
- A host test does not prove ESP-IDF integration or hardware behavior.
- An ESP-IDF build proves compile/link only.
- WFS parsing/validation is not rendering or end-to-end synchronization.
- No hardware validation is claimed until a board run has produced evidence.
