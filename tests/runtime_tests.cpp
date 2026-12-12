#include "calc/calculator.hpp"

#include <cstdio>
#include <limits>

namespace {
std::uint32_t now;
std::uint32_t clock_millis(void*) { return now; }
int failures = 0;
void check(bool condition, const char* text) {
    if (!condition) { ++failures; std::printf("FAIL: %s\n", text); }
}
void press(calc::Key key) { calc::calc_key_down(key); calc::calc_key_up(key); }
}

int main() {
    using namespace calc;
    static Color pixels[kLcdWidth * kLcdHeight]{};
    Platform platform{{pixels, kLcdWidth, kLcdHeight}, {}, {nullptr, clock_millis}, {}};
    now = 0;
    calc_init(platform);
    check(calc_millis_until_tick() == 0, "initial render due immediately");
    calc_render();
    check(calc_millis_until_tick() == 500, "home sleeps until cursor deadline");
    now = 499;
    check(calc_millis_until_tick() == 1 && !calc_needs_render(), "idle does not redraw before deadline");
    now = 500;
    check(calc_millis_until_tick() == 0, "visible cursor deadline wakes host");
    calc_tick();
    check(calc_needs_render(), "cursor tick marks framebuffer dirty");
    calc_render();
    now = 750;
    press(Key::Digit1);
    calc_render();
    check(calc_millis_until_tick() == 500, "input restarts a visible cursor interval");
    press(Key::Graph);
    calc_render();
    check(calc_millis_until_tick() == UINT32_MAX, "static graph has no scheduled wakeup");
    press(Key::Math);
    calc_render();
    check(calc_millis_until_tick() == UINT32_MAX, "static menu can sleep indefinitely");
    press(Key::Stat);
    calc_render();
    check(calc_millis_until_tick() == UINT32_MAX, "list selection does not require cursor redraws");
    press(Key::Digit2);
    calc_render();
    check(calc_millis_until_tick() == 500, "active list entry schedules cursor deadline");
    press(Key::Clear);
    calc_render();
    check(calc_millis_until_tick() == UINT32_MAX, "canceling entry removes its timer");
    now = std::numeric_limits<std::uint32_t>::max() - 100;
    press(Key::Home);
    calc_render();
    now = 99;
    check(calc_millis_until_tick() == 300, "monotonic clock wrap is handled correctly");
    now = 399;
    calc_tick();
    check(calc_needs_render(), "blink still wakes after clock wrap");
    std::printf("Runtime deadlines: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
