# Project Handoff Snapshot — ESP32-C3 Smart Watch

> **Branch:** `firmware/phase0-foundation`  
> **Snapshot date:** 2026-12-25  
> **Current branch head at verification:** `12ca02a5c9adc180095756f11bf74a45feb7d0a9`  
> **Latest firmware source change:** `ad7240f53de9f1fb7645b05f2011c3fb17c10e24` — exact ATT MTU minimum correction  
> **Frontend regression:** PASS — [run 51791341011](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/51791341011), on branch head `12ca02a`  
> **Host + ASan/UBSan:** PASS — [run 51775020997](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/51775020997), on firmware source commit `ad7240f`  
> **ESP-IDF 5.3.2 build:** PASS — [run 51775020943](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/51775020943), on firmware source commit `ad7240f`  
> **Purpose:** current implementation and verification boundary; not a second architecture handbook.

Read the [Project Technical Handbook](README.md) for architecture and decisions. Detailed rendering requirements live in [Rendering Specification](handbook/RENDERING.md). The [Phase 0 status log](phase0/PHASE0_STATUS.md) is the chronological evidence record.

## Current product state

| Area | Status | Boundary |
|---|---|---|
| Watch Face Studio | SOURCE EXISTS | Offline HTML/CSS/JS editor and WFS1 exporter. Browser preview is not yet the shared deterministic raster core for all features. |
| Firmware foundation | PHASE 0 / R1 | ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 managed component. The firmware is an integrated prototype, not a feature-complete consumer smartwatch. |
| WFS1 validation | IMPLEMENTED | Envelope, bounded JSON, manifest/assets, layout and package verification; bounded streaming and SHA-256. |
| Storage | SOURCE-INTEGRATED | LittleFS mount without auto-format, read-only boot selection, NVS dual-copy metadata, A/B staging, VERIFY/APPLY coordinator and stale `.part` recovery. Physical flash persistence and power-cut behavior remain unverified. |
| BLE / WFS transfer | SOURCE-INTEGRATED | NimBLE GATT, WFS v1 dispatcher, sequence guard, stop-and-wait chunks, VERIFY/APPLY/ABORT, runtime-gated Menu → Connectivity. Phone/browser transfer is not hardware-verified. |
| Display / renderer | SOURCE-INTEGRATED R1 | GC9A01 SPI/DMA adapter, 32×32 RGB565 tile renderer, WFS layout-to-scene adapter, bundled WFS Mono 5×7 font, diagnostic fallback and active-face render path. Supported subset is deliberately limited to solid background, text, filled rectangle and filled circle. |
| Runtime / button | SOURCE-INTEGRATED | Startup lifecycle and degraded states; GPIO9 single-button menu, 35 ms debounce, 900 ms long press, BLE OFF by default. Electrical behavior remains hardware-dependent. |
| Physical board | NOT VERIFIED | Panel orientation/color/inversion, strap levels, button, BLE advertising/MTU, real transfer, NVS/LittleFS persistence, timing and power remain pending. |

## Firmware data path

1. `app_main()` initializes ESP-IDF/Arduino, checks SHA-256 and records heap checkpoints.
2. NVS is opened without automatic erase. LittleFS is mounted using the configured `littlefs` partition and `/littlefs` mount path; mount failure does not format the partition.
3. Boot selection validates up to two metadata candidates and the referenced WFS1 package. If no custom face is valid, the built-in diagnostic scene remains the fallback.
4. GC9A01 initializes over SPI and the renderer sends the diagnostic scene in bounded 32×32 tiles. A validated custom R1 face replaces the diagnostic scene.
5. The device samples BOOT GPIO9 after normal startup. Hold 900 ms to open/close Connectivity; tap inside the menu to start/stop BLE.
6. BLE is initialized only after explicit user input. The WFS v1 service accepts HELLO, capabilities/status, BEGIN, DATA, VERIFY, APPLY and ABORT. The worker performs package/storage operations outside the NimBLE host callback.
7. VERIFY validates but does not publish or change active-face metadata. APPLY publishes to the inactive A/B slot, commits metadata, then attempts to redraw the selected face.

## Current WFS renderer scope

The R1 device-supported subset is intentionally limited to:
- opaque solid background;
- bundled WFS Mono bitmap text;
- filled axis-aligned rectangles;
- filled circles;
- deterministic z-order and circular 240×240 clipping.

Image assets, analog hands, arcs, wave effects, arbitrary browser fonts, alpha, rotation and antialiasing are not supported by this firmware subset. The Web packager advertises only the R1-compatible text/shape elements. Do not claim full Web preview pixel parity outside this subset.

## Storage and first-boot boundary

The partition table reserves:
- NVS: 24 KiB at `0x9000`;
- PHY init: 4 KiB at `0xF000`;
- factory app: 1 MiB at `0x10000`;
- LittleFS: 3008 KiB at `0x110000`.

LittleFS is configured with `format_if_mount_failed=false` and `grow_on_mount=false`. A blank/unformatted LittleFS partition will fail to mount; in that state custom-face transfer is disabled. The normal `idf.py flash` operation writes the bootloader, partition table and application image, not a provisioned LittleFS image. Do not erase NVS or format LittleFS as an unreviewed workaround. A first-time provisioning policy must be explicitly approved and documented before formatting is enabled or performed.

## Verification status

| Check | Status | Evidence |
|---|---|---|
| Firmware host regression + ASan/UBSan | PASS | [run 51775020997](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/51775020997) |
| Frontend syntax + regression tests | PASS | [run 51791341011](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/51791341011); includes the R1-profile exporter compatibility gate |
| ESP-IDF 5.3.2 default + configured-LittleFS build | PASS | [run 51775020943](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/51775020943) |
| Previous firmware build baseline | PASS | [run 51771517480](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/51771517480) |
| Previous host baseline | PASS | [run 51771517479](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/51771517479) |
| Physical GC9A01 output and reset/strap behavior | BLOCKED | Requires the actual board and display |
| LittleFS mount/write/rename and NVS persistence | BLOCKED | Requires physical flash testing and an approved first-boot provisioning plan |
| BLE phone connection, negotiated MTU and WFS transfer | BLOCKED | Requires Web Bluetooth + physical board |
| Power, battery life, sleep and long-run reliability | NOT IMPLEMENTED / NOT MEASURED | Later runtime gate |

## Resource and safety boundaries

- WFS package verification uses a compile-time bounded 28,480-byte streaming workspace on the asserted 32-bit ESP32-C3 ABI; this is not a runtime peak stack/heap measurement.
- R1 scene projection scratch is statically bounded to 8 KiB.
- The GC9A01 driver uses a 32×32 RGB565 tile and a 2 KiB serialized DMA buffer; no full-screen framebuffer is allocated.
- The active published A/B slot is not deleted by a failed transfer. Staging uses a non-resumable `.part` file. Metadata is committed only after package verification and inactive-slot publication.
- BLE is off after boot. Pairing/bonding and stronger device authentication are deferred by the lightweight personal-device security policy; CRC/SHA-256 are integrity checks, not peer authentication.
- No physical flash, NVS erase, LittleFS format or hardware BLE start is claimed by CI.

## Next gates

1. Resolve the first-boot LittleFS provisioning policy without risking existing user data.
2. Flash the board once after source/CI closure; capture complete boot log and inspect visible panel output.
3. Test BOOT menu, BLE advertising, negotiated ATT MTU, phone connection and one WFS transfer through VERIFY/APPLY.
4. Verify reboot persistence and A/B recovery; then measure rendering latency, heap/stack high-water marks and power.

## Related technical records

- [Project Technical Handbook](README.md)
- [Phase 0 status and CI gates](phase0/PHASE0_STATUS.md)
- [WFS v1 protocol](phase0/WFS_BLE_PROTOCOL.md)
- [Storage design and recovery contract](phase0/STORAGE_DESIGN.md)
- [Board configuration and hardware preflight](phase0/BOARD_CONFIGURATION.md)
- [Hardware boot checklist](phase0/HARDWARE_BOOT_CHECKLIST.md)
- [Rendering specification](handbook/RENDERING.md)

## Evidence and handoff rules

- Report PASS / FAIL / INCOMPLETE / BLOCKED per gate.
- Include source commit, workflow run and exact test scope.
- Host tests do not prove ESP-IDF integration or hardware behavior.
- An ESP-IDF build proves compile/link only.
- WFS validation is not full rendering parity or end-to-end hardware synchronization.
- Never claim physical behavior without board logs or observable test evidence.
