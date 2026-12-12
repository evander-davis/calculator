#include "calc/calculator.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;
calc::Color pixels[calc::kLcdWidth * calc::kLcdHeight]{};

void check(bool condition, const char* description) {
    if (!condition) {
        std::printf("FAIL: %s (displayed %s)\n", description, calc::calc_debug_home_expression());
        ++failures;
    }
}

void press(calc::Key key) {
    calc::calc_key_down(key);
    calc::calc_key_up(key);
}

void enter(const char* expression) {
    calc::calc_debug_set_home_expression(expression, static_cast<int>(std::strlen(expression)));
}

const char* history_result(const char* expression) {
    enter(expression);
    press(calc::Key::Enter);
    press(calc::Key::Up);
    press(calc::Key::Enter);
    return calc::calc_debug_home_expression();
}

void expect_result(const char* expression, const char* expected, const char* description) {
    check(std::strcmp(history_result(expression), expected) == 0, description);
}

void expect_toggle(const char* expression, const char* expected, const char* description) {
    enter(expression);
    press(calc::Key::FracDecimal);
    check(std::strcmp(calc::calc_debug_home_expression(), expected) == 0, description);
}

}  // namespace

int main() {
    calc::Platform platform{};
    platform.display = {pixels, calc::kLcdWidth, calc::kLcdHeight};
    calc::calc_init(platform);
    constexpr bool narrow = sizeof(calc::CalcReal) == sizeof(float);

    expect_result("1e-8", "1E-8", "small nonzero values remain visible");
    expect_result("1e-20", "1E-20", "very small nonzero values remain visible");
    expect_result("-1e-20", "-1E-20", "negative small values retain their sign");
    expect_result("1e30", "1E30", "large values use compact exponents");
    expect_result("-0", "0", "negative zero is displayed as zero");
    expect_result("1/7", narrow ? "0.1428571" : "0.1428571429", "answers round to significant digits");
    expect_result(narrow ? "9999999.6" : "9999999999.6", narrow ? "1E7" : "1E10",
                  "rounding carries into scientific exponent");
    expect_result("-0.5i", "-0.5i", "imaginary coefficient keeps its sign and magnitude");
    expect_result("1e-20i", "1E-20i", "tiny imaginary component is not suppressed");
    expect_result("1e-20+2e-20i", "1E-20+2E-20i", "both tiny complex components survive");
    expect_result("1e30-2e30i", "1E30-2E30i", "large complex coefficients avoid integer conversion");

    if (!narrow) {
        const char* displayed = history_result("1.234567891e-200-2.345678912e-200i");
        calc::EvalContext context{};
        calc::eval_context_init(context);
        const calc::EvalResult result = calc::evaluate_expression(displayed, context);
        check(result.ok && std::fabs(result.value / 1.234567891e-200 - 1.0) < 1e-9 &&
                  std::fabs(result.imag / -2.345678912e-200 - 1.0) < 1e-9,
              "long complex history result is complete and reusable");
    }

    expect_toggle("sin(pi/4)", "(sqrt(2))/(2)", "trig radical has squarefree radicand");
    press(calc::Key::FracDecimal);
    press(calc::Key::FracDecimal);
    check(std::strcmp(calc::calc_debug_home_expression(), "(sqrt(2))/(2)") == 0,
          "radical decimal round trip returns canonical radical");
    expect_toggle("cos(pi/4)", "(sqrt(2))/(2)", "equivalent trig functions format identically");
    expect_toggle("-sin(pi/4)", "-(sqrt(2))/(2)", "negative radical retains canonical form");
    expect_toggle("0.5", "(1)/(2)", "simple fraction conversion");
    expect_toggle("0", "0", "zero converts without an invalid fraction");
    expect_toggle("1e-20", "1E-20", "fraction toggle never replaces small nonzero value with zero");
    expect_toggle("1e30", "1E30", "fraction toggle rejects unrepresentable numerator");
    expect_toggle("-1e30", "-1E30", "negative fraction conversion stays in integer bounds");
    expect_toggle("16777215", "16777215", "fraction conversion preserves exact large integer");
    if (!narrow) {
        expect_toggle("9007199254740991", "9007199254740991", "largest exact double integer is not rounded upward");
        expect_toggle("pi", "3.141592654", "unmatched irrational falls back to accurate decimal");
    }

    press(calc::Key::Mode);
    press(calc::Key::Down);
    press(calc::Key::Right);
    press(calc::Key::Home);
    check(calc::calc_debug_fraction_output(), "fraction output mode enabled");
    expect_result("1e-20", "1E-20", "fraction mode preserves unrepresentable small fraction");
    expect_result("1e30", "1E30", "fraction mode safely formats large result");
    expect_result("sqrt(18)/6", "(sqrt(2))/(2)", "fraction mode simplifies equivalent radicals");
    expect_result("1e-20+2e-20i", "1E-20+2E-20i", "fraction mode preserves tiny complex values");

    if (failures == 0) {
        std::printf("All formatting tests passed\n");
    }
    return failures == 0 ? 0 : 1;
}
