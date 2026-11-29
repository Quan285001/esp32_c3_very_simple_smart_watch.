# Board configuration plan

Status: IMPLEMENTED IN SOURCE / CI BUILD PASS / HARDWARE VALIDATION PENDING.

## Purpose

Replace the pin-configuration role the user previously handled in PlatformIO's platformio.ini. The project remains ESP-IDF + Arduino Component; a PlatformIO file is not required just to define GPIO assignments.

## Single source of truth

Implemented file:

main/include/board_config.h

This header will centralize compile-time hardware configuration:

- Board model/revision identifier.
- GPIO assignments for the GC9A01 display (SCLK, MOSI, CS, DC, RESET).
- Button GPIO assignments.
- Display dimensions and pixel format.
- SPI host, target clock and other bus parameters when those values are finalized.
- Compile-time checks for invalid or conflicting pin assignments where practical.

Example of the intended style (illustrative only; not yet approved as final hardware configuration):

    #pragma once

    namespace board {
    namespace display {
    constexpr int kSclk = 4;
    constexpr int kMosi = 6;
    constexpr int kCs = 7;
    constexpr int kDc = 2;
    constexpr int kReset = 3;
    constexpr int kWidth = 240;
    constexpr int kHeight = 240;
    }  // namespace display

    namespace buttons {
    constexpr int kBoot = 9;
    }  // namespace buttons
    }  // namespace board

The example pin values are provisional. GPIO2, GPIO8 and GPIO9 have ESP32-C3 strapping implications; the final map must be reconciled with the actual DevKitM-1 schematic and reset-time measurements before it is treated as authoritative.

## Legacy hardware reference

The user's previous hardware/pin configuration is recorded in the legacy repository:

- Source: https://github.com/Quan285001/esp32_very_simple_smart_watch./blob/main/platformio.ini
- Environment: `env:c3_clock`
- Board: `esp32-c3-devkitm-1`
- Display: GC9A01, 240×240
- Display GPIO mapping: SCLK=4, MOSI=6, CS=7, DC=2, RST=3; MISO=-1 (unused)
- Button: BOOT_BTN=9
- Previous SPI clock setting: 40 MHz

These values are the starting hardware reference for this new repository. They are not all final electrical approvals: GPIO2 and GPIO9 still require the strapping/reset checks described above, and the display module's actual wiring must be confirmed before hardware acceptance.

Do not copy the old PlatformIO build configuration wholesale. The old framework, TFT_eSPI-specific macros, patch script, library list, partition setting and upload settings are not automatically part of the new ESP-IDF project. In particular, 40 MHz is a previous configuration value to test, not a proven optimum for the new driver.

## Current implementation and verification

- `main/include/board_config.h` defines the ESP32-C3 DevKitM-1 identity, provisional display/button GPIOs, 240×240 geometry, RGB565 format and 20 MHz initial bring-up SPI clock.
- The active pin assignments are checked at compile time for duplicate pins, GPIO range and GPIO12–17 (reserved for SPI0/1 flash connections).
- `main/app_main.cpp` includes this header and logs the board configuration during startup.
- CI build passed on commit `04c7d43b4fbedde4c17db756323f0b01d20d44b3`: [GitHub Actions run 46163297377](https://github.com/Quan285001/esp32_c3_very_simple_smart_watch./actions/runs/46163297377).
- This proves the header is included and compiles in the current build. It does not prove the physical pin wiring, reset-time strap levels, display operation or that 20 MHz is electrically stable.

## Rules

1. No feature module may hard-code a board GPIO number.
2. Driver initialization receives pin assignments from this header/configuration layer.
3. Keep hardware configuration separate from runtime logic and device state.
4. If a second board revision is introduced, use an explicit board configuration selection rather than scattered conditional pin definitions.
5. Do not put application behavior, BLE policy, display rendering logic or transfer state machines in this header.
6. Keep hardware-dependent values marked provisional until physical preflight is complete.

## Acceptance criteria

- Header is included by the relevant component without circular dependencies.
- A source audit finds no duplicate GPIO definitions outside the board configuration layer, except documented test fixtures or driver-local signal aliases.
- Compile-time validation catches obvious invalid pin collisions where feasible.
- CI build passes after integration.
- Physical boot/strapping validation is recorded separately; a successful compile does not prove the pin map is electrically safe.


## Board resource and bring-up notes — updated 2026-11-29

The compile-time GPIO validator now rejects GPIO12–GPIO17, which ESP-IDF documents as normally used for SPI0/1 flash and not recommended for other use. It also rejects duplicate active assignments and values outside GPIO0–GPIO21. It intentionally does **not** reject every multiplexed peripheral pin because those conflicts depend on the selected debug/communication configuration.

| GPIO group | ESP32-C3 / DevKitM-1 role | Project implication |
|---|---|---|
| GPIO2, GPIO8, GPIO9 | Strapping pins | GPIO2 is recommended pulled up due to reset-time glitches. GPIO9 participates in boot/download selection. GPIO8 participates in boot strapping and drives the board RGB LED. Measure reset-time levels with the display connected. |
| GPIO4–GPIO7 | JTAG signals / general GPIO mux | GPIO4, GPIO6 and GPIO7 are repurposed for display SPI/CS. Hardware JTAG debugging on these pins conflicts with the display. |
| GPIO8 | Addressable RGB LED on DevKitM-1 | Avoid treating it as an unoccupied general-purpose pin. |
| GPIO12–GPIO17 | Normally SPI0/1 flash signals | Excluded by compile-time validation. |
| GPIO18/GPIO19 | USB D-/D+ / USB Serial-JTAG | Reconfiguring them as ordinary GPIO disables the USB function. |
| GPIO20/GPIO21 | UART0 RX/TX | May be occupied by serial logging/programming; any reassignment must be deliberate. |

For the first physical display bring-up, `board::display::kSpiClockHz` is now **20 MHz**. The previous 40 MHz value remains a later benchmark candidate, not a validated operating point. Increase only after stable initialization and repeated transfer tests at 20 MHz.

Official references:
- ESP32-C3 strapping, flash and USB pin restrictions: https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32c3/api-reference/peripherals/gpio.html
- ESP32-C3-DevKitM-1 pinout and GPIO8 RGB LED: https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32c3/esp32-c3-devkitm-1/user_guide.html
- ESP32-C3 boot-mode strap requirements: https://docs.espressif.com/projects/esptool/en/latest/esp32c3/advanced-topics/boot-mode-selection.html

These are source-level board notes, not electrical validation. Hardware acceptance remains BLOCKED until the actual board revision and reset-time levels are measured.
