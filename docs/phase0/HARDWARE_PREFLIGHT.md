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
3. Do not unsolder or disconnect the display just to perform this check. Never connect or disconnect display wiring while powered.
3. Save the complete output, including detected flash manufacturer/device and capacity.
4. Do not assume 2 MB or 4 MB from a build default or board listing.
5. Compare the detected capacity with the selected partition table before any firmware flashing.

Expected evidence:
- Chip identified as ESP32-C3.
- Flash ID command completes and reports a capacity.
- No claim about board-level flash capacity is accepted without this output.

## 3. Check boot/strapping pins before attaching the display

ESP32-C3 strapping pins are GPIO2, GPIO8 and GPIO9. Their levels are sampled during reset.

The proposed wiring uses GPIO2 as display DC, so the display module may influence a strapping pin during reset. GPIO9 is also connected to the BOOT button on common DevKit boards.

Record:
- Whether the display is disconnected during a normal cold boot.
- Whether the board boots normally with no external wiring.
- Whether BOOT/Download mode still works using the board's BOOT button.
- Whether attaching the display changes normal boot behavior.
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
   - `M2_AFTER_NVS_METADATA_LOAD` heap snapshot.
   - Runtime coordinator status: expected Phase 0 status is `running_degraded`, with `display=unavailable` and `ble=off` because the GC9A01 and BLE adapters are not integrated yet.
   - `Phase 0 framework + boot-selection smoke test reached M2.`
5. Reset the board at least five times and confirm it reaches M2 every time.
6. Record any boot loops, brownouts, Guru Meditation errors or missing log checkpoints.

The current smoke path performs read-only NVS metadata access and, only when explicit LittleFS Kconfig values are configured, boot face validation and stale staging cleanup. It still does not initialize the GC9A01 display or BLE. Do not interpret the coordinator degraded state as a peripheral failure; those adapters are not present in this build.

## 5. Acceptance record

Fill in only from observed results:

| Check | Result | Evidence |
|---|---|---|
| Board/module identity | NOT TESTED | |
| ESP32-C3 chip identification | NOT TESTED | |
| Flash capacity | PARTIAL — 4 MiB reported by prior device detection; preserve full flash-id output | |
| Cold boot with no display attached | NOT TESTED | |
| BOOT/download mode | NOT TESTED | |
| Cold boot with display attached | NOT TESTED | |
| Five repeated smoke-test boots | NOT TESTED | |
| Serial log M0 and M1 | NOT TESTED | |

Allowed status values: PASS / FAIL / INCOMPLETE / BLOCKED.
A successful GitHub Actions build is a build check only; it does not satisfy any hardware row above.
