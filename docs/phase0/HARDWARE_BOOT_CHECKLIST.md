# Phase 0 — Hardware boot and strapping checklist

Status: **BLOCKED — requires the physical ESP32-C3 DevKitM-1 and GC9A01 module.**

This checklist intentionally does not claim that any pin has been electrically verified.

## Known project wiring proposal

| Signal | ESP32-C3 GPIO | Current use |
|---|---:|---|
| TFT SCLK | GPIO4 | GC9A01 SPI clock |
| TFT MOSI | GPIO6 | GC9A01 SPI data |
| TFT CS | GPIO7 | GC9A01 chip select |
| TFT DC | GPIO2 | GC9A01 data/command |
| TFT RST | GPIO3 | GC9A01 reset |
| BOOT button | GPIO9 | Download-mode selection |
| MISO | — | Not connected |

GPIO2, GPIO8 and GPIO9 are strapping-related pins on ESP32-C3. GPIO8 is included in the inspection even though this project does not currently assign it to a peripheral.

## Before connecting the display

- [ ] Identify the exact DevKitM-1/module revision and ESP32-C3 module marking.
- [ ] Identify the exact GC9A01 breakout board and its pull-up/pull-down circuitry.
- [ ] Confirm the board schematic and pin mapping; do not infer electrical behavior from GPIO names alone.
- [ ] Measure or observe GPIO2, GPIO8 and GPIO9 levels during power-on reset with the TFT disconnected.
- [ ] Repeat with the TFT connected and powered from the intended supply.
- [ ] Confirm the display module does not force a strapping pin to an unintended level during reset.
- [ ] Verify BOOT-button behavior and successful entry into ROM download mode.
- [ ] Repeat cold power-on and EN reset tests; capture serial boot logs.
- [ ] Record the instrument, probe point, observed level, board revision and test conditions.

## Flash and boot prerequisites

The first CI build used ESP-IDF's default 2 MB flash-size configuration because the actual module flash capacity has not yet been measured. This is not a board specification. Do not copy the CI-generated flash command to the physical watch until the flash JEDEC ID has been read and the flash-size/partition configuration has been set accordingly.

- [ ] Read the actual flash JEDEC ID/capacity using esptool.py flash_id.
- [ ] Record the detected flash size; do not select a partition table or flash-size setting by assumption.
- [ ] Confirm the boot log reports ESP32-C3 and the expected silicon revision.
- [ ] Confirm normal boot works repeatedly with and without the display connected.

## NVS metadata boot smoke test — added 2026-11-29

The current firmware calls `NvsMetadataSession::begin()` after Arduino initialization and performs a read-only load of the active-face metadata. It does not create a default metadata record and does not erase NVS.

Before flashing this build, first identify the actual flash capacity:

```sh
esptool --chip esp32c3 -p PORT flash-id
```

Replace `PORT` with the serial port used by the board. Do not assume the generated CI partition table is the final layout. The current CI build generated ESP-IDF's default table with a 24 KiB NVS partition and a 1 MiB factory application partition; this is provisional.

After flashing and opening the serial monitor, record which of these outcomes appears:

- `No active-face metadata record exists yet.` — NVS init/open succeeded and both metadata keys were absent. This is expected on a clean device.
- `Active-face metadata loaded: generation=... slot=... design_id=...` — a valid record was found and selected.
- `NVS metadata unavailable: recovery required; flash was NOT erased.` — stop here; do not erase NVS or reflash with a different partition table until the cause is understood.
- `NVS metadata session could not start: ...` or `Active-face metadata load failed: ...` — capture the complete log and report it; do not interpret this as an empty store.

Repeat a normal reboot and confirm the same metadata selection is reported. This first smoke test is read-only; it does not yet test metadata writes, commit behavior, flash wear or power-loss recovery.

## Acceptance criteria

P0-A passes only when the board revision, flash capacity, reset-time strap levels, BOOT/download-mode behavior and repeated cold-boot behavior are recorded with physical measurements/logs.

A successful host build does not satisfy P0-A. Do not flash display-driver experiments until the reset/strap interaction has been checked.
