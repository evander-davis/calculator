#include "calc/calculator.hpp"
#include "calc/statistics.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>

namespace {

struct GuardedDisplay {
    calc::Color before[32];
    calc::Color pixels[calc::kLcdWidth * calc::kLcdHeight];
    calc::Color after[32];
};

GuardedDisplay display;
std::uint32_t now;
std::uint32_t random_state;
int checks = 0;
int failures = 0;
int step = 0;

std::uint32_t clock_millis(void*) { return now; }
std::uint32_t next_random() {
    random_state ^= random_state << 13;
    random_state ^= random_state >> 17;
    random_state ^= random_state << 5;
    return random_state;
}

void check(bool value, const char* message) {
    ++checks;
    if (!value) {
        if (++failures < 20) std::printf("FAIL at key %d: %s\n", step, message);
    }
}

void press(calc::Key key) {
    calc::calc_key_down(key);
    calc::calc_key_up(key);
}

void inspect_state() {
    using namespace calc;
    const std::size_t length = std::strlen(calc_debug_home_expression());
    check(length < kExpressionCapacity, "home expression stays bounded");
    check(calc_debug_home_cursor() >= 0 && calc_debug_home_cursor() <= static_cast<int>(length),
          "home insertion point remains in its expression");
    check(static_cast<unsigned>(calc_screen()) <= static_cast<unsigned>(Screen::Statistics),
          "screen remains valid");
    for (int index = 0; index < kListCount; ++index) {
        const NumericList& list = *calc_debug_list(index);
        check(list.count <= kListCapacity, "list count stays bounded");
        bool finite = true;
        for (unsigned row = 0; row < list.count && row < kListCapacity; ++row) {
            finite = finite && std::isfinite(list.values[row]);
        }
        check(finite, "only finite numbers are committed to lists");
    }
    if (calc_needs_render()) {
        check(calc_millis_until_tick() == 0, "pending changes report an immediate deadline");
        calc_render();
        check(!calc_needs_render(), "render consumes pending changes");
    }
    const auto is_canary = [](Color pixel) { return pixel == 0x5aa5; };
    check(std::all_of(std::begin(display.before), std::end(display.before), is_canary) &&
              std::all_of(std::begin(display.after), std::end(display.after), is_canary),
          "frame rendering stays within the supplied LCD buffer");
    const std::uint32_t deadline = calc_millis_until_tick();
    check(deadline <= 500 || deadline == UINT32_MAX, "idle deadline is a cursor blink or no timer");
}

}  // namespace

int main() {
    using namespace calc;
    std::fill(std::begin(display.before), std::end(display.before), 0x5aa5);
    std::fill(std::begin(display.after), std::end(display.after), 0x5aa5);
    Platform platform{{display.pixels, kLcdWidth, kLcdHeight}, {}, {nullptr, clock_millis}, {}};
    constexpr Key editing[] = {Key::Digit0, Key::Digit1, Key::Digit2, Key::Digit3, Key::Dot,
        Key::Add, Key::Subtract, Key::Multiply, Key::Divide, Key::Power, Key::LParen,
        Key::RParen, Key::Enter, Key::Clear, Key::Delete, Key::Back, Key::Left, Key::Right,
        Key::Up, Key::Down, Key::X, Key::Second, Key::Alpha, Key::Fraction};

    // Repeatable key sequences mix incomplete math templates, screen changes,
    // edits, layers, history, list calculations and clock wrap. Sanitizers
    // cover state arrays that cannot be inspected through the public API.
    for (unsigned run = 0; run < 8; ++run) {
        random_state = 0x84e00001u + run * 0x9e3779b9u;
        now = UINT32_MAX - 1000;
        calc_init(platform);
        for (unsigned event = 0; event < 500; ++event, ++step) {
            const std::uint32_t choice = next_random();
            const Key key = (choice & 3u) != 0
                ? editing[(choice >> 2) % std::size(editing)]
                : static_cast<Key>(1u + (choice >> 2) % static_cast<unsigned>(Key::ExpPower));
            now += next_random() % 700;
            calc_tick();
            press(key);
            inspect_state();
        }
        press(Key::Home);
        press(Key::Clear);
        press(Key::Home);
        press(Key::Clear);
        press(Key::Digit2);
        press(Key::Add);
        press(Key::Digit3);
        check(calc_screen() == Screen::Home && std::strcmp(calc_debug_home_expression(), "2+3") == 0,
              "random interaction remains recoverable to normal calculation");
        inspect_state();
    }
    std::printf("Interaction stress: %d keys, %d checks, %d failures\n", step, checks, failures);
    return failures == 0 ? 0 : 1;
}
