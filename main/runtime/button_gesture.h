#pragma once
#include <cstdint>
namespace watch::runtime {
enum class ButtonAction : uint8_t { kNone=0, kMenuOpened, kMenuClosed, kToggleConnectivity };
// Hold for 900 ms to open/close the menu; tap in the menu to toggle BLE.
// update() accepts monotonic milliseconds; unsigned subtraction handles rollover.
class ButtonGesture final {
public:
    static constexpr uint32_t kDebounceMs=35U;
    static constexpr uint32_t kLongPressMs=900U;
    ButtonAction update(bool pressed, uint32_t now_ms);
    bool menu_open() const { return menu_open_; }
private:
    bool raw_pressed_=false;
    bool stable_pressed_=false;
    bool long_press_fired_=false;
    bool menu_open_=false;
    uint32_t raw_changed_at_ms_=0U;
    uint32_t pressed_at_ms_=0U;
};
}
