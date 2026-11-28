#pragma once

// Central hardware configuration for the ESP32-C3 DevKitM-1 watch prototype.
// Pin values are carried over as provisional references from the legacy
// platformio.ini. Confirm the actual wiring and ESP32-C3 strap levels before
// treating them as electrically approved.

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

// Legacy configuration used 40 MHz. Treat this as a test candidate, not a
// validated maximum for the new ESP-IDF driver and display module.
inline constexpr unsigned int kSpiClockHz = 40'000'000U;
}  // namespace display

namespace buttons {
inline constexpr int kBoot = 9;  // GPIO9 is a strapping / BOOT pin.
}  // namespace buttons

constexpr bool active_gpio_assignments_are_unique() {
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
        if (pins[i] < 0 || pins[i] > 21) {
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

static_assert(active_gpio_assignments_are_unique(),
              "Board GPIO assignments must be valid and unique");

}  // namespace board
