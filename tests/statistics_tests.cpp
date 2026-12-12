#include "calc/statistics.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>

namespace {
int failures = 0;
void check(bool condition, const char* message) {
    if (!condition) { std::printf("FAIL: %s\n", message); ++failures; }
}
bool close(calc::CalcReal actual, double expected, double tolerance = 1e-5) {
    return std::isfinite(actual) && std::fabs(static_cast<double>(actual) - expected) <= tolerance * (1 + std::fabs(expected));
}
calc::NumericList list(std::initializer_list<calc::CalcReal> values) {
    calc::NumericList result{};
    for (const auto value : values) result.values[result.count++] = value;
    return result;
}
void press(calc::Key key) { calc::calc_key_down(key); calc::calc_key_up(key); }
void enter_digit(int digit) {
    press(static_cast<calc::Key>(static_cast<int>(calc::Key::Digit0) + digit));
    press(calc::Key::Enter);
}
}  // namespace

int main() {
    using namespace calc;
    OneVarStats result{};
    auto data = list({9, 1, 5, 3, 7});
    check(one_variable_stats(data, nullptr, result) == StatsError::None, "unsorted list accepted");
    check(result.count == 5 && close(result.mean, 5) && close(result.sum, 25) && close(result.sum_squares, 165), "known mean and sums");
    check(close(result.population_sd, std::sqrt(8)) && close(result.sample_sd, std::sqrt(10)), "population and sample SD differ correctly");
    check(close(result.minimum, 1) && close(result.q1, 2) && close(result.median, 5) && close(result.q3, 8) && close(result.maximum, 9), "odd quartiles exclude middle observation");
    check(data.values[0] == 9, "statistics does not sort user's list in place");

    data = list({4, 1, 3, 2});
    check(one_variable_stats(data, nullptr, result) == StatsError::None && close(result.q1, 1.5) && close(result.median, 2.5) && close(result.q3, 3.5), "even quartiles");
    data = list({7});
    check(one_variable_stats(data, nullptr, result) == StatsError::None && result.count == 1 && close(result.population_sd, 0) && close(result.q1, 7), "singleton population and quartiles");
    data = list({});
    check(one_variable_stats(data, nullptr, result) == StatsError::Empty, "empty list is visible error");
    data = list({-100, 1, 3, 100});
    auto weights = list({0, 2, 3, 0});
    check(one_variable_stats(data, &weights, result) == StatsError::None && result.count == 5 && close(result.mean, 2.2) && close(result.minimum, 1) && close(result.maximum, 3) && close(result.median, 3), "frequency counts and zero exclusions");
    auto expanded = list({1, 1, 3, 3, 3});
    OneVarStats expanded_result{};
    one_variable_stats(expanded, nullptr, expanded_result);
    check(close(result.sample_sd, expanded_result.sample_sd) && close(result.q1, expanded_result.q1) && close(result.q3, expanded_result.q3), "weighted result equals expanded sample");
    weights.values[0] = calc::CalcReal(0.5);
    check(one_variable_stats(data, &weights, result) == StatsError::InvalidFrequency, "fractional frequency rejected");
    weights.values[0] = -1;
    check(one_variable_stats(data, &weights, result) == StatsError::InvalidFrequency, "negative frequency rejected");
    weights = list({0, 0, 0, 0});
    check(one_variable_stats(data, &weights, result) == StatsError::Empty, "all-zero weights rejected");
    weights = list({1000000, 1, 0, 0});
    check(one_variable_stats(data, &weights, result) == StatsError::InvalidFrequency, "total frequency bounded");
    weights.count = 3;
    check(one_variable_stats(data, &weights, result) == StatsError::SizeMismatch, "frequency length must match");
    data.count = kListCapacity + 1;
    check(one_variable_stats(data, nullptr, result) == StatsError::SizeMismatch, "corrupt list size cannot overrun storage");
    data = list({std::numeric_limits<CalcReal>::infinity()});
    check(one_variable_stats(data, nullptr, result) == StatsError::NonFinite, "infinite data rejected");
    data = list({std::numeric_limits<CalcReal>::max()});
    check(one_variable_stats(data, nullptr, result) == StatsError::Overflow, "unrepresentable sum of squares reports overflow");
    data = list({100001, 100002, 100003, 100004, 100005});
    check(one_variable_stats(data, nullptr, result) == StatsError::None && close(result.sample_sd, std::sqrt(2.5)), "SD stays accurate with large common offset");

    auto x = list({1, 2, 3, 4, 5});
    auto y = list({5, 8, 11, 14, 17});
    TwoVarStats pair{};
    check(two_variable_stats(x, y, nullptr, pair) == StatsError::None && pair.regression_valid && pair.correlation_valid, "paired statistics accepted");
    check(close(pair.slope, 3) && close(pair.intercept, 2) && close(pair.correlation, 1) && close(pair.r_squared, 1), "known linear model");
    check(close(pair.sample_covariance, 7.5) && close(pair.sum_products, 195), "covariance and products");
    y = list({3, 3, 3, 3, 3});
    check(two_variable_stats(x, y, nullptr, pair) == StatsError::None && pair.regression_valid && !pair.correlation_valid && close(pair.slope, 0) && close(pair.intercept, 3), "constant Y has a model but undefined r");
    check(two_variable_stats(y, x, nullptr, pair) == StatsError::None && !pair.regression_valid && !pair.correlation_valid, "constant X reports undefined model");
    y.count = 4;
    check(two_variable_stats(x, y, nullptr, pair) == StatsError::SizeMismatch, "paired lengths must match");
    x = list({1, 3}); y = list({7, 3}); weights = list({2, 3});
    check(two_variable_stats(x, y, &weights, pair) == StatsError::None && close(pair.slope, -2) && close(pair.intercept, 9) && close(pair.correlation, -1), "frequency weighted negative correlation");

    // Exercise the actual handheld key workflow; tests never inject list data.
    static Color framebuffer[kLcdWidth * kLcdHeight]{};
    Platform platform{};
    platform.display = {framebuffer, kLcdWidth, kLcdHeight};
    calc_init(platform);
    press(Key::Stat);
    check(calc_screen() == Screen::Statistics, "STAT opens list editor");
    enter_digit(1); enter_digit(2); enter_digit(3);
    const NumericList* first = calc_debug_list(0);
    check(first != nullptr && first->count == 3 && first->values[2] == 3, "enter values and auto-advance");
    press(Key::Digit1); press(Key::Divide); press(Key::Digit0); press(Key::Enter);
    check(first->count == 3 && calc_debug_stats_status()[0] != '\0', "invalid entry leaves list intact and reports error");
    press(Key::Clear);
    press(Key::Up); press(Key::Delete);
    check(first->count == 2 && first->values[1] == 2, "delete selected cell compacts list");
    enter_digit(3);
    press(Key::Right); // New list clamps to its first available row.
    enter_digit(3); enter_digit(5); enter_digit(7);
    check(calc_debug_list(1)->count == 3 && calc_debug_list(1)->values[0] == 3, "horizontal navigation starts at available row");
    press(Key::Stat); press(Key::Enter);
    check(calc_debug_stats_results() && calc_debug_stats_status()[0] == '\0', "one-var calculation accessible from physical STAT key");
    calc_render();
    press(Key::Down); calc_render();
    press(Key::Stat); press(Key::Enter);
    check(calc_debug_stats_results(), "linear regression workflow");
    press(Key::Enter);
    check(std::strstr(calc_debug_stats_status(), "stored") != nullptr, "explicit Enter stores regression in Y1");
    press(Key::Graph); calc_render();
    check(calc_screen() == Screen::Graph && calc_debug_last_graph_evaluations() > 0, "stored regression plots through normal graph engine");
    press(Key::Stat); press(Key::Stat);
    // Fill a complete fixed-capacity list and prove attempts to append cannot
    // corrupt adjacent lists or the selected row.
    calc_init(platform); press(Key::Stat);
    for (int i = 0; i < kListCapacity; ++i) enter_digit(i % 10);
    check(calc_debug_list(0)->count == kListCapacity, "list capacity reached safely");
    enter_digit(9);
    check(calc_debug_list(0)->count == kListCapacity && calc_debug_list(0)->values[kListCapacity - 1] == 7 &&
          calc_debug_list(1)->count == 0 && calc_debug_stats_status()[0] != '\0', "full list reports capacity without overwriting data");
    calc_render();

    std::printf("Statistics: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
