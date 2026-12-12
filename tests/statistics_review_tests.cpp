#include "calc/statistics.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

namespace {
using namespace calc;
int failures = 0;
int checks = 0;
Color pixels[kLcdWidth * kLcdHeight]{};
Color comparison[kLcdWidth * kLcdHeight]{};
std::uint32_t now = 0;
std::uint32_t clock_millis(void*) { return now; }
Platform platform{{pixels, kLcdWidth, kLcdHeight}, {}, {nullptr, clock_millis}, {}};

void check(bool condition, const char* description) {
    ++checks;
    if (!condition) { ++failures; std::printf("FAIL: %s\n", description); }
}
void press(Key key) { calc_key_down(key); calc_key_up(key); }
void repeat(Key key, int count) { for (int i = 0; i < count; ++i) press(key); }
void reset() { now = 0; calc_init(platform); }
void type(const char* text) {
    for (const char* p = text; *p != '\0'; ++p) {
        if (*p >= '0' && *p <= '9') {
            press(static_cast<Key>(static_cast<int>(Key::Digit0) + *p - '0'));
        } else {
            switch (*p) {
                case '.': press(Key::Dot); break;
                case '+': press(Key::Add); break;
                case '-': press(Key::Negate); break;
                case '*': press(Key::Multiply); break;
                case '/': press(Key::Divide); break;
                case '(': press(Key::LParen); break;
                case ')': press(Key::RParen); break;
                case 'e': case 'E': press(Key::ConstE); break;
                case 'i': press(Key::Imaginary); break;
                case 'X': press(Key::X); break;
                default: check(false, "test expression uses supported physical keys"); break;
            }
        }
    }
}
void enter(const char* text) { type(text); press(Key::Enter); }
bool value_is(int list, int row, CalcReal value) {
    const NumericList* data = calc_debug_list(list);
    return data != nullptr && row < data->count && data->values[row] == value;
}
bool text_region_is(int x, int y, const char* expected, Color fg = 0xf800, Color bg = 0xffff) {
    Display reference{comparison, kLcdWidth, kLcdHeight};
    clear(reference, bg);
    draw_text(reference, x, y, expected, fg, bg);
    const int width = static_cast<int>(std::strlen(expected)) * 8;
    for (int yy = y; yy < y + 10; ++yy) {
        for (int xx = x; xx < x + width; ++xx) {
            if (pixels[yy * kLcdWidth + xx] != comparison[yy * kLcdWidth + xx]) return false;
        }
    }
    return true;
}
bool result_is(int row, const char* expected) {
    const int x = kLcdWidth - 14 - static_cast<int>(std::strlen(expected)) * 8;
    const Color bg = row % 2 == 0 ? rgb565(242, 245, 250) : 0xffff;
    return text_region_is(x, 58 + row * 18, expected, 0x0000, bg);
}
bool cursor_blinks_in_editor() {
    calc_render();
    std::memcpy(comparison, pixels, sizeof(pixels));
    now += 500;
    calc_tick();
    calc_render();
    for (int y = 187; y < 218; ++y) {
        for (int x = 66; x < kLcdWidth; ++x) {
            if (pixels[y * kLcdWidth + x] != comparison[y * kLcdWidth + x]) return true;
        }
    }
    return false;
}
void window_row(int row, const char* value) {
    press(Key::Window);
    repeat(Key::Up, 7);
    repeat(Key::Down, row);
    press(Key::Clear);
    type(value);
    press(Key::Enter);
}
void y1(const char* expression) { press(Key::YEquals); press(Key::Clear); type(expression); }

void entry_and_recovery() {
    reset();
    enter("7+1");
    type("42");
    press(Key::Stat);
    enter("1/7");
    const CalcReal saved = calc_debug_list(0)->values[0];
    press(Key::Pi); press(Key::Enter);
    press(Key::Ans); press(Key::Enter);
    check(value_is(0, 2, 8), "list entry can use Ans without changing home expression");
    check(std::strcmp(calc_debug_home_expression(), "42") == 0, "opening and editing lists preserves pending home work");
    repeat(Key::Up, 3); press(Key::Enter); press(Key::Enter);
    check(value_is(0, 0, saved), "editing and saving an existing cell preserves full precision");
    const CalcReal saved_pi = calc_debug_list(0)->values[1];
    enter("2i");
    check(value_is(0, 1, saved_pi) && std::strstr(calc_debug_stats_status(), "real") != nullptr,
          "complex replacement reports error and preserves existing data");
    press(Key::Clear);
    enter("1/0");
    check(value_is(0, 1, saved_pi) && calc_debug_stats_status()[0] != '\0', "division by zero leaves edited cell intact");
    press(Key::Delete); enter("2");
    check(value_is(0, 1, CalcReal(0.5)) && calc_debug_stats_status()[0] == '\0', "invalid expression is editable and recoverable");
    type("6*7"); press(Key::Home); press(Key::Stat); press(Key::Enter);
    check(value_is(0, 2, 42), "pending list expression survives leaving and reopening Statistics");
    press(Key::Math); press(Key::Right); press(Key::Digit1);
    type("-3)"); press(Key::Enter);
    check(value_is(0, 3, 3), "Math menu inserts into the selected list cell");
    press(Key::Math); press(Key::Clear);
    check(calc_screen() == Screen::Statistics, "canceling Math returns to list editor");
    repeat(Key::Up, 2); press(Key::Delete);
    check(calc_debug_list(0)->count == 3 && value_is(0, 2, 3), "middle deletion compacts following cells");
    repeat(Key::Up, 20); press(Key::Delete);
    check(calc_debug_list(0)->count == 2 && value_is(0, 0, CalcReal(0.5)), "first-cell deletion preserves order");
    repeat(Key::Down, 20); press(Key::Delete);
    check(calc_debug_list(0)->count == 2, "deleting the append row does not remove data");
    press(Key::Clear);
    check(calc_screen() == Screen::Home && std::strcmp(calc_debug_home_expression(), "42") == 0,
          "CLEAR from idle list editor returns to preserved home expression");
}

void list_navigation_and_bounds() {
    reset(); press(Key::Stat);
    for (int list = 0; list < kListCount; ++list) {
        const char text[] = {static_cast<char>('1' + list), '\0'};
        enter(text);
        press(Key::Right);
    }
    repeat(Key::Right, 20); enter("9");
    check(calc_debug_list(5)->count == 2 && value_is(5, 1, 9), "right edge stays in L6 without accessing a seventh list");
    repeat(Key::Left, 20); enter("8");
    check(calc_debug_list(0)->count == 2 && value_is(0, 1, 8), "left edge stays in L1 and clamps the selected row");
    for (int list = 0; list < kListCount; ++list) check(value_is(list, 0, CalcReal(list + 1)), "horizontal navigation preserves every list");
    check(calc_debug_list(-1) == nullptr && calc_debug_list(kListCount) == nullptr, "out-of-range debug list requests are rejected");
    reset(); press(Key::Stat);
    for (int i = 0; i < kListCapacity; ++i) enter("1");
    enter("9");
    check(calc_debug_list(0)->count == kListCapacity && calc_debug_list(1)->count == 0, "full list entry never overruns fixed storage");
    check(value_is(0, kListCapacity - 1, 1), "continued entry after filling a list does not silently overwrite the last observation");
    calc_render();
}

void frequency_and_regression() {
    reset(); press(Key::Stat); enter("3"); enter("9");
    press(Key::Stat); press(Key::Down); press(Key::Digit2); press(Key::Enter);
    check(!calc_debug_stats_results() && std::strstr(calc_debug_stats_status(), "length") != nullptr,
          "frequency length mismatch remains on a recoverable setup screen");
    press(Key::Clear); press(Key::Right); enter("2"); enter("3");
    press(Key::Stat); press(Key::Enter); calc_render();
    check(calc_debug_stats_results(), "frequency setup survives correcting the list");
    check(result_is(0, "5") && result_is(1, "6.6"), "weighted results display total frequency and mean");
    press(Key::Clear); press(Key::Down); press(Key::Digit0); press(Key::Enter); calc_render();
    check(result_is(0, "2") && result_is(1, "6"), "zero in frequency selector restores one observation per value");
    press(Key::Down); repeat(Key::Down, 20); press(Key::Up); calc_render();
    check(result_is(0, "2"), "result page navigation stays within its real edges");
    reset(); y1("7"); press(Key::Stat); enter("1"); enter("1");
    press(Key::Right); enter("2"); enter("3"); press(Key::Stat); press(Key::Stat); press(Key::Enter);
    check(calc_debug_stats_results(), "constant X produces summaries with an undefined regression");
    press(Key::Enter);
    check(std::strstr(calc_debug_stats_status(), "varying") != nullptr, "undefined regression refuses storage with an explanation");
    press(Key::Table); calc_render();
    check(text_region_is(68, 40, "7"), "failed model storage preserves the prior Y1 expression");
    reset(); y1("7"); press(Key::Stat); enter("0"); enter("3");
    press(Key::Right); enter("1"); enter("2"); press(Key::Stat); press(Key::Stat); press(Key::Enter);
    press(Key::Table); calc_render();
    check(text_region_is(68, 40, "7"), "viewing a valid regression never silently replaces Y1");
    press(Key::Stat); press(Key::Enter); press(Key::Table); calc_render();
    check(text_region_is(68, 40, "1"), "explicit model storage replaces Y1 with the computed intercept");
    if (sizeof(CalcReal) == sizeof(double)) {
        reset(); press(Key::Stat); enter("1000000000"); enter("1000000003");
        press(Key::Right); enter("1"); enter("5"); press(Key::Stat); press(Key::Stat); press(Key::Enter);
        press(Key::Enter); window_row(4, "1000000000"); press(Key::Table); calc_render();
        check(text_region_is(68, 40, "1"), "stored model retains coefficient precision when slope and intercept nearly cancel");
    }
}

void editor_visibility() {
    reset(); press(Key::Stat);
    repeat(Key::Digit1, 50);
    check(cursor_blinks_in_editor(), "long list expression retains a visible insertion cursor");
    check(text_region_is(4, 190, "L1(1)", 0x001f), "scrolled expression does not overwrite the selected-cell label");
    press(Key::Math); press(Key::Right); press(Key::Digit1);
    check(cursor_blinks_in_editor(), "Math insertion preserves list editor cursor visibility");
    press(Key::Clear); enter("5");
    check(value_is(0, 0, 5), "long uncommitted input can be canceled without damaging the cell");
}

void small_table_values_and_short_fields() {
    reset(); y1("X/1e-12"); window_row(5, "1e-12"); press(Key::Table); calc_render();
    check(text_region_is(68, 57, "1"), "small automatic table increments are evaluated without replacement or rounding");
    window_row(4, "1e-12"); press(Key::Table); calc_render();
    check(text_region_is(68, 40, "1"), "small automatic table starting values remain exact enough for evaluation");
    window_row(6, ""); press(Key::Right); press(Key::Table); type("2e-12"); calc_render();
    check(text_region_is(68, 40, "2"), "manual table evaluates the entered small value rather than its rounded display");
    reset(); press(Key::Window); press(Key::Clear); repeat(Key::Digit9, 100); repeat(Key::Delete, 100); type("-2");
    repeat(Key::Down, 4); press(Key::Clear); type("3"); press(Key::Table); calc_render();
    check(text_region_is(4, 40, "3", 0x0000, 0xe71c), "overlong window input can be deleted and does not corrupt neighboring fields");
    reset(); press(Key::Math); press(Key::LetterC); repeat(Key::Down, 2); repeat(Key::Digit9, 100);
    repeat(Key::Delete, 100); type("-2"); calc_render(); press(Key::Clear);
    check(calc_screen() == Screen::Home, "overlong solver field remains bounded and recoverable");
    reset(); y1("X"); press(Key::Graph); press(Key::Trace); repeat(Key::Digit9, 100);
    repeat(Key::Delete, 100); press(Key::Clear); press(Key::Home); calc_render();
    check(calc_screen() == Screen::Home, "overlong trace entry remains bounded and recoverable");
}

void numeric_boundary_review() {
    const CalcReal least = std::numeric_limits<CalcReal>::denorm_min();
    NumericList x{{least, 3 * least, 5 * least}, 3};
    NumericList y{{2 * least, 6 * least, 10 * least}, 3};
    OneVarStats one{};
    check(one_variable_stats(x, nullptr, one) == StatsError::None && one.mean == 3 * least &&
              one.sample_sd == 2 * least && one.median == 3 * least,
          "subnormal input retains representable mean, standard deviation and median");
    TwoVarStats two{};
    check(two_variable_stats(x, y, nullptr, two) == StatsError::None && two.regression_valid &&
              std::fabs(two.slope - 2) < CalcReal(1e-6) && std::fabs(two.correlation - 1) < CalcReal(1e-6),
          "subnormal paired values retain a valid slope and correlation");
    const CalcReal epsilon = std::numeric_limits<CalcReal>::epsilon();
    x = NumericList{{1 + epsilon, 1 + 2 * epsilon, 1 + 3 * epsilon}, 3};
    check(one_variable_stats(x, nullptr, one) == StatsError::None && one.mean == 1 + 2 * epsilon &&
              one.sample_sd == epsilon, "adjacent representable values keep their small spread");
    x = NumericList{{1, 3}, 2};
    NumericList frequency{{500000, 500000}, 2};
    check(one_variable_stats(x, &frequency, one) == StatsError::None && one.count == 1000000 &&
              one.mean == 2 && one.population_sd == 1 && one.median == 2 && one.q1 == 1 && one.q3 == 3,
          "maximum total frequency is computed without expanding observations");
    x = NumericList{{CalcReal(1e10), 1, CalcReal(-1e10)}, 3};
    check(one_variable_stats(x, nullptr, one) == StatsError::None && one.sum == 1 && one.mean == CalcReal(1) / 3,
          "compensated accumulation preserves a small value amid cancellation");
}
}  // namespace

int main() {
    entry_and_recovery();
    list_navigation_and_bounds();
    frequency_and_regression();
    editor_visibility();
    small_table_values_and_short_fields();
    numeric_boundary_review();
    std::printf("Statistics independent review: %d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
