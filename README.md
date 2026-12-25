# ESP32-C3 Smart Watch

Offline-first Watch Face Studio and a new ESP32-C3 smartwatch firmware, developed from scratch in this repository.

**Current state:** Phase 0 firmware foundation; not yet a complete watch. Source integration includes WFS1 validation, A/B staged storage, BLE GATT transfer, an R1 scene renderer and the GC9A01 SPI/DMA display path. Physical BLE transfer, visual orientation, refresh performance and persistence are not yet accepted. The latest board boot reached M3, but LittleFS mount failed (`Corrupted dir pair`, `-84`), so custom-face installation is currently unavailable.

- **Start here:** [Project Technical Handbook](docs/README.md)
- [Rendering specification](docs/handbook/RENDERING.md) · [AI review brief](docs/handbook/AI_REVIEW_BRIEF.md) · [Current handoff snapshot](docs/PROJECT_HANDOFF_REPORT.md)
- **Firmware:** ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 managed component. Build with idf.py build after exporting the ESP-IDF environment.
- **Frontend:** the Web Watch Face Studio is in `index.html` and `web/`; it has a 32-template gallery, live browser preview, background/image customization and WFS1 export controls. Run it through a local static HTTP server (for example `py -m http.server 8000`) and open `http://localhost:8000`. Browser-to-watch upload still depends on the firmware BLE and LittleFS paths being operational.
- **Hardware:** ESP32-C3 DevKitM-1 + GC9A01 240×240 target. Do not flash or finalize partition sizing before checking the actual board and running esptool --chip esp32c3 -p PORT flash-id.
