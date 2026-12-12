# P0-A — Hardware preflight checklist

Status: **BLOCKED — requires the physical ESP32-C3 DevKitM-1.**
This document prepares the checks; it is not evidence that the board has been tested.

Target hardware:
- ESP32-C3 DevKitM-1
- GC9A01 round display, 240×240
- Proposed display wiring: SCLK GPIO4, MOSI GPIO6, CS GPIO7, DC GPIO2, RST GPIO3
- BOOT button: GPIO9
- Display MISO is not used.

## 1. Safety and baseline

- Keep the existing soldered display wiring in place; this procedure does not require desoldering or reworking it.
- Do not connect or disconnect display wires while the board is powered.
- Do not run flash erase commands.
- Record the exact board revision and any markings on the module.
- Record the USB-to-serial device/port seen by the computer.
- If USB detection or boot fails, stop and diagnose the assembled board without removing the display wiring.

## 2. Confirm the chip and flash

With the assembled board connected by USB, keep the soldered display wiring in place:

1. Run `esptool --chip esp32c3 -p PORT chip-id` (replace PORT with the actual serial port).
2. Run `esptool --chip esp32c3 -p PORT flash-id`.
3. Save the complete output, including detected flash manufacturer/device and capacity.
4. Compare the detected capacity with the selected partition table before any firmware flashing.
5. Do not unsolder or disconnect the display just to perform this check. Never connect or disconnect display wiring while powered.

Expected evidence:
- Chip identified as ESP32-C3.
- Flash ID command completes and reports a capacity.
- No claim about board-level flash capacity is accepted without this output.

## 3. Check boot/strapping pins with the display attached

ESP32-C3 strapping pins are GPIO2, GPIO8 and GPIO9. Their levels are sampled during reset.

The proposed wiring uses GPIO2 as display DC, so the display module may influence a strapping pin during reset. GPIO9 is also connected to the BOOT button on common DevKit boards.

Record:
- Whether the assembled board completes a normal cold boot with the display attached.
- Whether BOOT/Download mode still works using the board's BOOT button with the current wiring.
- Whether GPIO2/GPIO8/GPIO9 reset-time levels appear consistent across repeated boots.
- If a multimeter or oscilloscope is available, measure GPIO2/GPIO8/GPIO9 levels during reset only with a safe, high-impedance setup; do not short pins or inject 5 V.

Do not permanently approve GPIO2 for DC until cold boot and download-mode tests pass with the display connected. If it fails, reassess the DC pin assignment rather than adding an unverified pull resistor.

## 4. Firmware smoke test

Only after flash capacity is recorded and the build's partition configuration is checked:

1. Build the current `firmware/phase0-foundation` branch.
2. Flash only the Phase 0 smoke-test firmware.
3. Open the serial monitor at the configured baud rate.
4. Capture the boot log showing:
   - ESP32-C3 chip model/revision/core count.
   - `M0_BEFORE_ARDUINO` heap snapshot.
   - `M1_AFTER_ARDUINO` heap snapshot.
   - Arduino API smoke test result.
   - `M2_AFTER_NVS_METADATA_LOAD` and `M3_AFTER_DISPLAY_INIT` heap snapshots.
   - GC9A01 SPI/panel initialization and bounded 32×32 diagnostic-scene transfer logs.
   - Runtime coordinator status: storage may remain degraded until LittleFS is deliberately provisioned; display reports ready only when the driver init and tile transfers return success; BLE remains off.
   - The expected diagnostic screen contains `12:00` and `WFS R1`. A successful SPI transaction alone does not prove visible panel output.
   - `Phase 0 framework + boot-selection + GC9A01 diagnostic path reached M3.`
5. Reset the board at least five times and confirm it reaches M2 every time.
6. Record any boot loops, brownouts, Guru Meditation errors or missing log checkpoints.

The current smoke/bring-up path performs read-only NVS metadata access and, only when explicit LittleFS Kconfig values are configured, boot face validation and stale staging cleanup. It initializes the GC9A01 panel and renders the selected R1 face or diagnostic fallback. A one-button Connectivity menu is now wired to the BOOT button: hold for 900 ms to open/close the menu, then tap to start/stop BLE. BLE remains off after boot and is rejected when storage or display is degraded. GPIO9 is a strapping pin; do not hold BOOT during reset when testing the menu. Advertising, phone connection, negotiated MTU and transfer still require physical validation. The diagnostic display remains on in this bring-up build because no backlight/sleep policy is wired yet. Use USB power for this test and do not treat this temporary behavior as the final battery policy. A transport-ready log is not a substitute for checking the physical screen.

## 5. Acceptance record

Fill in only from observed results:

| Check | Result | Evidence |
|---|---|---|
| Board/module identity | NOT TESTED | |
| ESP32-C3 chip identification | NOT TESTED | |
| Flash capacity | PARTIAL — 4 MiB reported by prior device detection; preserve full flash-id output | |
| Cold boot with existing display wiring | NOT TESTED | |
| BOOT/download mode with existing wiring | NOT TESTED | |
| Five repeated smoke-test boots | NOT TESTED | |
| GC9A01 diagnostic screen visible | NOT TESTED | |
| Serial log M0, M1, M2 and M3 | NOT TESTED | |

Allowed status values: PASS / FAIL / INCOMPLETE / BLOCKED.
A successful GitHub Actions build is a build check only; it does not satisfy any hardware row above.
