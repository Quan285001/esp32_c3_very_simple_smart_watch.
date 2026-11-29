# ESP32-C3 Smart Watch

Offline-first Watch Face Studio and a new ESP32-C3 smartwatch firmware, developed from scratch in this repository.

**Current state:** Phase 0 firmware foundation; not a complete watch. WFS1 validation and storage primitives exist, while BLE transfer, rendering and hardware validation remain incomplete.

- **Start here:** [Project Technical Handbook](docs/README.md)
- [Rendering specification](docs/handbook/RENDERING.md) · [AI review brief](docs/handbook/AI_REVIEW_BRIEF.md) · [Current handoff snapshot](docs/PROJECT_HANDOFF_REPORT.md)
- **Firmware:** ESP-IDF 5.3.2 + Arduino-ESP32 3.1.2 managed component. Build with idf.py build after exporting the ESP-IDF environment.
- **Frontend:** static HTML/CSS/JavaScript; open index.html through a local static HTTP server.
- **Hardware:** ESP32-C3 DevKitM-1 + GC9A01 240×240 target. Do not flash or finalize partition sizing before checking the actual board and running esptool --chip esp32c3 -p PORT flash-id.
