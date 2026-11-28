# ESP32-C3 Smart Watch

This repository contains the new ESP32-C3 Smart Watch project and its offline-first Watch Face Studio frontend.

The firmware is being developed **from scratch** here. The previous firmware repository is not a code or architecture dependency.

## Project layout

- index.html, web/ — Watch Face Studio frontend (plain HTML, CSS and JavaScript).
- shared/schemas/ — shared watch-face and device-profile JSON schemas.
- main/ — ESP-IDF firmware application (currently Phase 0 framework prototype).
- docs/phase0/ — hardware checklist and Phase 0 acceptance status.

## Firmware baseline

- Target: ESP32-C3.
- Application/build system: ESP-IDF.
- Arduino framework: Arduino-ESP32 as an ESP-IDF managed component.
- Initial Phase 0 toolchain pin: ESP-IDF 5.3.2; Arduino-ESP32 3.1.2.
- Hardware target: ESP32-C3 DevKitM-1 with GC9A01 240×240 round display.

The framework prototype is not a complete watch firmware. It logs M0/M1 memory snapshots and suspends the smoke-test task after initialization. Display, BLE, storage, watch-face decoding and power-management modules are intentionally not implemented yet.

## Build firmware

Install ESP-IDF 5.3.2 and its supported toolchain, then from the repository root:

    . "$IDF_PATH/export.sh"
    idf.py set-target esp32c3
    idf.py build

The build downloads the pinned Arduino-ESP32 component through the ESP-IDF Component Manager. A matching GitHub Actions workflow builds the ESP32-C3 target on firmware-related changes.

Do not flash a hardware build until the board revision, flash capacity and reset-time strapping behavior have been checked. See docs/phase0/HARDWARE_BOOT_CHECKLIST.md.

## Run the frontend

The frontend remains a static web application. Open index.html with a local static HTTP server (for example, VS Code Live Server). No frontend bundler is required.

## Architecture and verification

The firmware follows the reviewed Architecture & Technical Specification v2.3. Development is gated by Phase 0 measurements and frontend WFS v1 source audit. Every implementation step must include build/test evidence, independent review and regression checks. Hardware-only checks are reported as BLOCKED until physically performed.
