#pragma once

// Central hardware configuration for the ESP32-C3 DevKitM-1 watch prototype.
// Pin values are provisional references from the legacy platformio.ini.
// Confirm actual wiring and reset-time strap levels before electrical approval.
//
// Board resource notes:
// - GPIO2, GPIO8 and GPIO9 are strapping pins. GPIO2 is recommended pulled up
//   due to reset-time glitches; GPIO8/9 also affect boot-mode selection.
// - GPIO8 drives the DevKitM-1 addressable RGB LED.
// - GPIO4..GPIO7 are JTAG signals; this design repurposes GPIO4/6/7.
// - GPIO18/19 are USB D-/D+; GPIO20/21 are UART0 RX/TX.
// - GPIO12..GPIO17 are normally used by SPI0/1 flash and are rejected below.
// These multiplexing notes are not a substitute for checking the exact board
// revision and peripheral configuration.

namespace board {

inline constexpr char kModel[] = "ESP32-C3 DevKitM-1";

namespace display {
inline constexpr int kSclk = 4;
inline constexpr int kMosi = 6;
inline constexpr int kMiso = -1;  // Not connected.
inline constexpr int kCs = 7;
inline constexpr int kDc = 2;     // GPIO2 has strapping implications.
inline constexpr int kReset = 3;

inline constexpr int kWidth = 240;
inline constexpr int kHeight = 240;
inline constexpr int kBitsPerPixel = 16;  // RGB565.

// Start hardware bring-up at 20 MHz to reduce signal-integrity variables.
// Benchmark 40 MHz later; the legacy setting is a candidate, not a guarantee.
inline constexpr unsigned int kSpiClockHz = 20'000'000U;
}  // namespace display

namespace buttons {
inline constexpr int kBoot = 9;  // GPIO9 is a strapping / BOOT pin.
}  // namespace buttons

constexpr bool gpio_is_available_for_board_use(int pin) {
    // GPIO12..GPIO17 are normally connected to the module's SPI flash.
    return pin >= 0 && pin <= 21 && !(pin >= 12 && pin <= 17);
}

constexpr bool active_gpio_assignments_are_valid_and_unique() {
    // -1 means a signal is intentionally not connected (currently MISO).
    constexpr int pins[] = {
        display::kSclk,
        display::kMosi,
        display::kMiso,
        display::kCs,
        display::kDc,
        display::kReset,
        buttons::kBoot,
    };

    for (unsigned int i = 0; i < sizeof(pins) / sizeof(pins[0]); ++i) {
        if (pins[i] == -1) {
            continue;
        }
        if (!gpio_is_available_for_board_use(pins[i])) {
            return false;
        }
        for (unsigned int j = i + 1; j < sizeof(pins) / sizeof(pins[0]); ++j) {
            if (pins[j] != -1 && pins[i] == pins[j]) {
                return false;
            }
        }
    }
    return true;
}

static_assert(active_gpio_assignments_are_valid_and_unique(),
              "Board GPIO assignments must be available and unique");

}  // namespace board
