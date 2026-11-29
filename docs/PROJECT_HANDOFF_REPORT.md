# Project Handoff Snapshot — ESP32-C3 Smart Watch

> **Branch:** firmware/phase0-foundation  
> **Previous full host-test baseline:** 019d8d2cadfa19c3839cb7b5352a64a098d4bdb9  
> **Boot-selection policy slice:** added on this branch after that baseline; latest coordinator test update `4c4fabf08f614466a2fe745a07fe65fbd9381190  
> **Snapshot date:** 2026-11-29  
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
| Storage primitives | PARTIAL SOURCE IMPLEMENTATION | LittleFS mount adapter, two-copy metadata store/NVS session, face-package staging and read-only boot selection policy exist; real boot wiring and full recovery/apply are pending. |
| BLE transfer / apply | NOT IMPLEMENTED END-TO-END | No active transfer manager, runtime ACK path or metadata-coupled apply/rollback. |
| Renderer / GC9A01 runtime | NOT IMPLEMENTED | No design runtime, scene rasterizer, panel drawing path or golden framebuffer parity suite. |
| Physical board | BLOCKED | Boot, flash capacity, strapping, panel, BLE, NVS/LittleFS persistence and performance remain unverified. |

## Current source inventory

main/CMakeLists.txt registers the application entry point plus the wfs/ and storage/ foundations. The implemented source groups include:

- main/wfs/: WFS1 package reader, JSON syntax validator, manifest validator, layout validator, package verification orchestrator, generic and POSIX/VFS package sources, POSIX package writer, ESP-IDF mbedTLS SHA-256 adapter.
- main/storage/: LittleFS volume ownership adapter, read-only boot face-selection coordinator, active-face metadata codec, portable two-copy metadata store, ESP-IDF NVS backend/session and FacePackageStager.
- tests/firmware/: host suites for validators, package verification/source/writer, metadata/NVS, LittleFS mount ownership, boot selection policy and staging. Exact workflow coverage is defined in .github/workflows/firmware-host-tests.yml and .github/workflows/face-staging-tests.yml.

Source presence is not proof of target runtime. app_main.cpp currently initializes Arduino, runs SHA/memory smoke checks, opens NVS metadata read-only and suspends the temporary smoke-test task. It does not mount LittleFS, render a face, initialize the panel or run BLE.

## Important implementation boundaries

- PackageView, ManifestView, LayoutView and PackageVerifyView are non-owning. The original package/backing source, source context/file descriptor, and caller-owned workspace arrays must remain alive and immutable until all returned views are no longer used. Reusing the workspace invalidates previous views.
- The compile-time WFS streaming scratch budget is 28,480 bytes on the asserted 32-bit ESP32-C3 ABI: manifest buffer 8,192 + layout buffer 16,384 + I/O buffer 512 + asset/object record arrays 3,392. This is a sizeof-derived capacity budget with a compile-time assertion, not a runtime heap/stack measurement. It excludes source storage, descriptors, view descriptors and task stack.
- The LittleFS adapter sets format_if_mount_failed=false and grow_on_mount=false. Its host stub test simulates registration failure and verifies the module does not claim ownership. The new read-only boot coordinator selects fallback on mount/metadata/face validation failures, but is not yet wired to the real LittleFS/NVS adapters or app_main(); no physical filesystem test exists yet.
- The intended mount-failure policy is degraded operation, not reboot or auto-format: preserve the built-in fallback face independently of LittleFS, disable custom-face access and transfer until storage recovery. The read-only selection policy is now host-testable; actual degraded boot and visible fallback rendering remain unimplemented.
- FacePackageStager is a staging/publication primitive only. It does not commit active-face metadata or implement full slot recovery.
- BLE pairing/bonding is not decided. The transport is not implemented. Revisit the minimum acceptable connection authorization when selecting/integrating the BLE stack; do not assume CRC/SHA-256 provides peer authentication.

## Verification status for this snapshot

| Check | Status |
|---|---|
| Source inventory / API review | SOURCE-INSPECTED |
| Firmware host tests + ASan/UBSan | PASS — run [46283322347](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46283322347), including 65,535 asset-count rejection and non-owning view lifetime scope tests |
| Face staging strict host tests + ASan/UBSan | PASS — run [46283322346](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46283322346) |
| ESP-IDF 5.3.2 compile/link after ownership-contract changes | PASS — run [46283005704](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46283005704); test-only follow-up does not change firmware objects |
| Boot selection policy host gate | ADDED — result not yet confirmed | Strict compiler + ASan/UBSan steps are in the firmware host workflow; no successful run is claimed for this new slice yet. |\n| Hardware tests | BLOCKED — board unavailable |

Do not copy old workflow PASS claims forward without checking the exact commit/run. Use GitHub Actions and the current source commit for fresh evidence.

## Immediate next work

1. Connect the new boot selection coordinator to concrete LittleFS/NVS adapters and app_main(); implement the no-reboot degraded path and independent built-in fallback renderer, then add application-level failure tests.
2. Complete the recoverable inactive-slot → metadata commit → apply/rollback lifecycle without modifying the active face before verification.
3. Implement BLE only after storage/ACK boundaries are clear; decide pairing/bonding from the selected stack's actual cost and capabilities.
4. Start Rendering R1 with the narrow exact-match subset: solid background, bundled bitmap-font text, filled rectangle/circle and RGB565; proceed to R2 only after semantics are explicit.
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
