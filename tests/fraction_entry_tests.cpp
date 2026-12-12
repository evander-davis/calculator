#include "calc/calculator.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace {

int failures = 0;
calc::Color pixels[calc::kLcdWidth * calc::kLcdHeight]{};
calc::Platform platform{};

void check(bool condition, const char* message) {
    if (!condition) {
        ++failures;
        std::printf("FAIL: %s [expression=%s, cursor=%d]\n", message,
                    calc::calc_debug_home_expression(), calc::calc_debug_home_cursor());
    }
}

void press(calc::Key key) {
    calc::calc_key_down(key);
    calc::calc_key_up(key);
}

void keys(std::initializer_list<calc::Key> sequence) {
    for (const calc::Key key : sequence) press(key);
}

bool expression_is(const char* expected) {
    return std::strcmp(calc::calc_debug_home_expression(), expected) == 0;
}

void value_is(double expected, const char* message) {
    calc::EvalContext context{};
    calc::eval_context_init(context);
    const calc::EvalResult result = calc::evaluate_expression(calc::calc_debug_home_expression(), context);
    const double tolerance = sizeof(calc::CalcReal) == sizeof(float) ? 1e-5 : 1e-10;
    check(result.ok && std::fabs(static_cast<double>(result.value) - expected) <= tolerance * (1 + std::fabs(expected)) &&
          std::fabs(static_cast<double>(result.imag)) <= tolerance, message);
}

void reset() {
    calc::calc_init(platform);
}

}  // namespace

int main() {
    using calc::Key;
    platform.display = {pixels, calc::kLcdWidth, calc::kLcdHeight};
    reset();
    keys({Key::Digit1, Key::Fraction});
    check(expression_is("(1)/()") && calc::calc_debug_home_cursor() == 5,
          "one n/d places the previous number above an empty denominator");
    press(Key::Digit2);
    check(expression_is("(1)/(2)"), "one n/d two requires no navigation key");
    value_is(0.5, "one n/d two evaluates to one half");
    calc::LayoutDebugInfo layout{};
    check(calc::calc_debug_layout_expression(calc::calc_debug_home_expression(), layout) && layout.fraction_count == 1,
          "wrapped numerator uses the normal fraction layout");
    press(Key::Enter);
    check(expression_is(""), "the handheld fraction sequence evaluates successfully");

    reset();
    keys({Key::Fraction, Key::Digit1, Key::Down, Key::Digit2});
    check(expression_is("(1)/(2)"), "empty fraction still starts in the numerator");
    value_is(0.5, "traditional template-first entry remains valid");

    reset();
    keys({Key::Digit2, Key::Divide, Key::Fraction, Key::Digit3, Key::Down, Key::Digit4});
    check(expression_is("2/((3)/(4))"), "a blank fraction after division is grouped as the whole divisor");
    value_is(8.0 / 3.0, "two divided by three quarters evaluates as its displayed fraction");
    check(calc::calc_debug_layout_expression(calc::calc_debug_home_expression(), layout) && layout.fraction_count == 1,
          "a grouped divisor still renders as one fraction");

    reset();
    keys({Key::Negate, Key::Digit3, Key::Fraction, Key::Digit4});
    check(expression_is("(-3)/(4)"), "unary minus stays with its numerator");
    value_is(-0.75, "negative operand preserves its value");

    reset();
    keys({Key::Digit2, Key::Square, Key::Fraction, Key::Digit4});
    check(expression_is("(2^(2))/(4)"), "a completed power is the numerator");
    value_is(1, "powered numerator evaluates correctly");

    reset();
    keys({Key::Sqrt, Key::Digit4, Key::RParen, Key::Fraction, Key::Digit2});
    check(expression_is("(sqrt(4))/(2)"), "a closed function is moved intact");
    value_is(1, "function numerator evaluates correctly");

    reset();
    keys({Key::Sqrt, Key::Digit4, Key::Right, Key::Fraction, Key::Digit2});
    check(expression_is("(sqrt(4))/(2)"), "an automatic closing parenthesis is also part of its function");
    value_is(1, "automatic function closure keeps the same value");

    struct Fixture {
        const char* before;
        int cursor;
        const char* after;
        double value;
    };
    const Fixture fixtures[] = {
        {"12.5", 4, "(12.5)/()", 3.125},
        {"1+2", 3, "1+(2)/()", 1.5},
        {"1-2", 3, "1-(2)/()", 0.5},
        {"3*2", 3, "3*(2)/()", 1.5},
        {"3/2", 3, "(3/2)/()", 0.375},
        {"3/(1)/(2)", 9, "(3/(1)/(2))/()", 0.375},
        {"2*3/(1)/(2)", 11, "2*(3/(1)/(2))/()", 0.75},
        {"1--2", 4, "1-(-2)/()", 1.5},
        {"1e-3", 4, "(1e-3)/()", 0.00025},
        {"1.25e+2", 7, "(1.25e+2)/()", 31.25},
        {"2^3^2", 5, "(2^3^2)/()", 128},
        {"2^-3", 4, "(2^-3)/()", 0.03125},
        {"-2^2", 4, "(-2^2)/()", -1},
        {"(2+6)", 5, "((2+6))/()", 2},
        {"root(3)(8)", 10, "(root(3)(8))/()", 0.5},
        {"(1)/(2)", 7, "((1)/(2))/()", 0.125},
        {"2pi", 3, "(2pi)/()", 1.5707963267948966},
        {"5!", 2, "(5!)/()", 30},
        {"2+3*4", 3, "2+(3)/()*4", 5},
        {"sin(2)", 5, "sin((2)/())", 0.479425538604203},
        {"(2)/(3)", 2, "((2)/())/(3)", 1.0 / 6.0},
        {"(2)/(3)", 6, "(2)/((3)/())", 8.0 / 3.0},
        {"2^(3)", 4, "2^((3)/())", 1.681792830507429},
    };
    for (const Fixture& fixture : fixtures) {
        reset();
        calc::calc_debug_set_home_expression(fixture.before, fixture.cursor);
        press(Key::Fraction);
        check(expression_is(fixture.after), fixture.before);
        const int cursor = calc::calc_debug_home_cursor();
        check(cursor > 0 && calc::calc_debug_home_expression()[cursor - 1] == '(' &&
              calc::calc_debug_home_expression()[cursor] == ')', "the cursor is inside the new empty denominator");
        press(Key::Digit4);
        value_is(fixture.value, fixture.before);
        calc::calc_render();
    }
    for (const char* quotient : {"3/2", "3/(1)/(2)", "2*3/(1)/(2)"}) {
        reset();
        calc::EvalContext context{};
        calc::eval_context_init(context);
        const calc::EvalResult original = calc::evaluate_expression(quotient, context);
        calc::calc_debug_set_home_expression(quotient, static_cast<int>(std::strlen(quotient)));
        keys({Key::Fraction, Key::Digit1});
        check(original.ok, "identity fixture is a valid quotient");
        value_is(original.value, "adding denominator one preserves a preceding quotient's value");
    }

    reset();
    calc::calc_debug_set_home_expression("2+", 2);
    press(Key::Fraction);
    check(expression_is("2+()/()") && calc::calc_debug_home_cursor() == 3,
          "an operator edge inserts a blank numerator without capturing the operator");
    reset();
    calc::calc_debug_set_home_expression("sqrt()", 5);
    press(Key::Fraction);
    check(expression_is("sqrt(()/())") && calc::calc_debug_home_cursor() == 6,
          "an empty function argument inserts a blank fraction");
    reset();
    calc::calc_debug_set_home_expression("12+3", 0);
    press(Key::Fraction);
    check(expression_is("()/()12+3") && calc::calc_debug_home_cursor() == 1,
          "beginning-of-expression insertion never captures following text");
    reset();
    calc::calc_debug_set_home_expression("1+2)", 4);
    press(Key::Fraction);
    check(expression_is("1+2)()/()"), "an unmatched closing parenthesis does not capture unrelated text");

    for (const int length : {90, 91, 95}) {
        reset();
        char full[calc::kExpressionCapacity]{};
        std::memset(full, '1', static_cast<std::size_t>(length));
        calc::calc_debug_set_home_expression(full, length);
        press(Key::Fraction);
        if (length == 90) {
            check(std::strlen(calc::calc_debug_home_expression()) == 95 && calc::calc_debug_home_cursor() == 94,
                  "the exact remaining capacity accepts the whole fraction");
        } else {
            check(expression_is(full) && calc::calc_debug_home_cursor() == length,
                  "insufficient capacity leaves both expression and cursor unchanged");
        }
    }
    reset();
    char almost_full[calc::kExpressionCapacity]{};
    std::memset(almost_full, '1', 90);
    almost_full[90] = '+';
    calc::calc_debug_set_home_expression(almost_full, 91);
    press(Key::Fraction);
    check(expression_is(almost_full) && calc::calc_debug_home_cursor() == 91,
          "empty-template capacity failure is also transactional");
    for (const int length : {88, 89, 90, 91, 95}) {
        reset();
        char full[calc::kExpressionCapacity]{};
        std::memset(full, '1', static_cast<std::size_t>(length));
        full[length - 1] = '/';
        calc::calc_debug_set_home_expression(full, length);
        press(Key::Fraction);
        if (length == 88) {
            check(std::strlen(calc::calc_debug_home_expression()) == 95 && calc::calc_debug_home_cursor() == 90,
                  "the grouped blank form accepts exactly seven free bytes");
        } else {
            check(expression_is(full) && calc::calc_debug_home_cursor() == length,
                  "the grouped blank form checks all seven bytes before any insertion");
        }
    }

    std::printf("Fraction entry: %d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
