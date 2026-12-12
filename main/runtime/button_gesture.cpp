#include "button_gesture.h"
namespace watch::runtime {
ButtonAction ButtonGesture::update(bool pressed, uint32_t now_ms) {
    if (pressed != raw_pressed_) {
        raw_pressed_=pressed;
        raw_changed_at_ms_=now_ms;
    }
    if (raw_pressed_ != stable_pressed_ &&
        static_cast<uint32_t>(now_ms-raw_changed_at_ms_) >= kDebounceMs) {
        stable_pressed_=raw_pressed_;
        if (stable_pressed_) {
            pressed_at_ms_=now_ms;
            long_press_fired_=false;
        } else if (!long_press_fired_ && menu_open_) {
            return ButtonAction::kToggleConnectivity;
        }
    }
    if (stable_pressed_ && !long_press_fired_ &&
        static_cast<uint32_t>(now_ms-pressed_at_ms_) >= kLongPressMs) {
        long_press_fired_=true;
        menu_open_=!menu_open_;
        return menu_open_ ? ButtonAction::kMenuOpened : ButtonAction::kMenuClosed;
    }
    return ButtonAction::kNone;
}
}
