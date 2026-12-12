#include "button_gesture.h"
#include <cassert>
#include <cstdint>
using watch::runtime::ButtonAction;
using watch::runtime::ButtonGesture;
namespace {
void press(ButtonGesture& b,uint32_t t) {
    assert(b.update(true,t)==ButtonAction::kNone);
    assert(b.update(true,t+35U)==ButtonAction::kNone);
}
void release(ButtonGesture& b,uint32_t t) {
    assert(b.update(false,t)==ButtonAction::kNone);
}
void test_long_press_opens_and_closes() {
    ButtonGesture b; press(b,10U);
    assert(b.update(true,944U)==ButtonAction::kNone);
    assert(b.update(true,945U)==ButtonAction::kMenuOpened);
    assert(b.menu_open()); release(b,1000U);
    assert(b.update(false,1035U)==ButtonAction::kNone);
    press(b,1200U);
    assert(b.update(true,2134U)==ButtonAction::kNone);
    assert(b.update(true,2135U)==ButtonAction::kMenuClosed);
    assert(!b.menu_open());
}
void test_short_press_toggles_only_in_menu() {
    ButtonGesture b; press(b,0U);
    assert(b.update(true,935U)==ButtonAction::kMenuOpened);
    release(b,1000U); assert(b.update(false,1035U)==ButtonAction::kNone);
    press(b,1200U); release(b,1300U);
    assert(b.update(false,1335U)==ButtonAction::kToggleConnectivity);
    assert(b.menu_open());
    ButtonGesture outside; press(outside,50U); release(outside,100U);
    assert(outside.update(false,135U)==ButtonAction::kNone);
}
void test_debounce_and_millisecond_rollover() {
    ButtonGesture b;
    assert(b.update(true,0xFFFFFFF0U)==ButtonAction::kNone);
    assert(b.update(false,0xFFFFFFF8U)==ButtonAction::kNone);
    assert(b.update(false,0x0000001BU)==ButtonAction::kNone);
    assert(!b.menu_open());
    press(b,100U);
    assert(b.update(true,1034U)==ButtonAction::kNone);
    assert(b.update(true,1035U)==ButtonAction::kMenuOpened);
}
}
int main() {
    test_long_press_opens_and_closes();
    test_short_press_toggles_only_in_menu();
    test_debounce_and_millisecond_rollover();
    return 0;
}
