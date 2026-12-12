#include "calc/number_format.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace {

using calc::CalcReal;
int g_checks = 0;
int g_failures = 0;

void check(bool condition, const char* description) {
    ++g_checks;
    if (!condition) {
        if (g_failures < 30) std::printf("FAIL: %s\n", description);
        ++g_failures;
    }
}

void expect(CalcReal value, int precision, const char* expected) {
    char actual[calc::kNumberBufferCapacity]{};
    const bool ok = calc::format_number(value, actual, sizeof(actual), precision);
    check(ok && std::strcmp(actual, expected) == 0, expected);
    if ((!ok || std::strcmp(actual, expected) != 0) && g_failures < 30) {
        std::printf("  %.17g at %d digits produced %s\n", static_cast<double>(value), precision, actual);
    }
}

void check_oracle(CalcReal value, int precision) {
    char expected[64]{};
    char actual[calc::kNumberBufferCapacity]{};
    // Standard host printf is an independent rounding oracle. Normalize only
    // our documented exponent spelling and the display of negative zero.
    std::snprintf(expected, sizeof(expected), "%.*G", precision, static_cast<double>(value));
    if (value == CalcReal(0)) {
        std::strcpy(expected, "0");
    } else if (char* exponent = std::strchr(expected, 'E')) {
        const int number = std::atoi(exponent + 1);
        std::snprintf(exponent + 1, sizeof(expected) - static_cast<std::size_t>(exponent + 1 - expected), "%d", number);
    }
    const bool ok = calc::format_number(value, actual, sizeof(actual), precision);
    check(ok && std::strcmp(actual, expected) == 0, "host %G oracle");
    if ((!ok || std::strcmp(actual, expected) != 0) && g_failures < 30) {
        std::printf("  %.17g at %d digits: %s, expected %s\n", static_cast<double>(value), precision, actual, expected);
    }
}

void check_round_trip(CalcReal value) {
    char text[calc::kNumberBufferCapacity]{};
    check(calc::format_number(value, text, sizeof(text)), "round-trip formatting succeeds");
    char* end = nullptr;
    const CalcReal host = sizeof(CalcReal) == sizeof(float) ? static_cast<CalcReal>(std::strtof(text, &end))
                                                          : static_cast<CalcReal>(std::strtod(text, &end));
    check(end != nullptr && *end == '\0' && host == value, "host exact round trip");
    calc::EvalContext context{};
    calc::eval_context_init(context);
    const calc::EvalResult result = calc::evaluate_expression(text, context);
    check(result.ok && result.value == value && result.imag == 0, "evaluator exact round trip");
    if ((!result.ok || result.value != value) && g_failures < 30) {
        std::printf("  %.17g -> %s -> %.17g (%s)\n", static_cast<double>(value), text,
                    static_cast<double>(result.value), calc::eval_error_text(result.error));
    }
}

void test_boundaries() {
    constexpr int precision = std::numeric_limits<CalcReal>::max_digits10;
    constexpr bool narrow = sizeof(CalcReal) == sizeof(float);
    expect(CalcReal(0), precision, "0");
    expect(CalcReal(-0.0), precision, "0");
    expect(CalcReal(2.5), 1, "2");
    expect(CalcReal(3.5), 1, "4");
    expect(CalcReal(-2.5), 1, "-2");
    expect(CalcReal(1.25), 2, "1.2");
    expect(CalcReal(1.75), 2, "1.8");
    expect(CalcReal(1.125), 3, "1.12");
    expect(CalcReal(1.375), 3, "1.38");
    expect(CalcReal(9.5), 1, "1E1");
    expect(CalcReal(99.5), 2, "1E2");
    expect(CalcReal(999.5), 3, "1E3");
    expect(CalcReal(0.00009999), 1, "0.0001");
    expect(CalcReal(0.000009999), 1, "1E-5");
    expect(CalcReal(9.999), 3, "10");
    expect(CalcReal(12000), 5, "12000");
    expect(CalcReal(12000), 4, "1.2E4");
    expect(std::numeric_limits<CalcReal>::max(), precision,
           narrow ? "3.40282347E38" : "1.7976931348623157E308");
    expect(std::numeric_limits<CalcReal>::min(), precision,
           narrow ? "1.17549435E-38" : "2.2250738585072014E-308");
    expect(std::numeric_limits<CalcReal>::denorm_min(), precision,
           narrow ? "1.40129846E-45" : "4.9406564584124654E-324");

    const CalcReal values[] = {
        CalcReal(0), CalcReal(-0.0), CalcReal(1), CalcReal(-1), CalcReal(0.1), CalcReal(-0.1),
        CalcReal(0.125), CalcReal(1.5), CalcReal(9.5), CalcReal(99.5), CalcReal(999.5),
        std::numeric_limits<CalcReal>::max(), -std::numeric_limits<CalcReal>::max(),
        std::numeric_limits<CalcReal>::min(), -std::numeric_limits<CalcReal>::min(),
        std::numeric_limits<CalcReal>::denorm_min(), -std::numeric_limits<CalcReal>::denorm_min(),
        std::nextafter(std::numeric_limits<CalcReal>::min(), CalcReal(0)),
        std::nextafter(CalcReal(1), CalcReal(0)), std::nextafter(CalcReal(1), CalcReal(2)),
    };
    for (CalcReal value : values) {
        for (int digits = 1; digits <= precision; ++digits) check_oracle(value, digits);
        check_round_trip(value);
    }

    // Exercise both neighbors of each power of ten, particularly carries that
    // switch %G between fixed and scientific notation at a rounded exponent.
    const int minimum_exponent = narrow ? -45 : -324;
    const int maximum_exponent = narrow ? 38 : 308;
    for (int exponent = minimum_exponent; exponent <= maximum_exponent; ++exponent) {
        char power[32]{};
        std::snprintf(power, sizeof(power), "1e%d", exponent);
        const CalcReal middle = narrow ? static_cast<CalcReal>(std::strtof(power, nullptr))
                                       : static_cast<CalcReal>(std::strtod(power, nullptr));
        const CalcReal neighbors[] = {
            std::nextafter(middle, CalcReal(0)), middle,
            std::nextafter(middle, std::numeric_limits<CalcReal>::infinity()),
        };
        for (CalcReal value : neighbors) {
            for (int digits = 1; digits <= precision; ++digits) {
                check_oracle(value, digits);
                check_oracle(-value, digits);
            }
        }
    }
}

void test_capacity_and_errors() {
    const CalcReal value = -std::numeric_limits<CalcReal>::max();
    char expected[calc::kNumberBufferCapacity]{};
    calc::format_number(value, expected, sizeof(expected));
    const std::size_t required = std::strlen(expected) + 1;
    for (std::size_t capacity = 0; capacity <= sizeof(expected); ++capacity) {
        char guarded[calc::kNumberBufferCapacity + 2];
        std::memset(guarded, '#', sizeof(guarded));
        const bool ok = calc::format_number(value, guarded + 1, capacity);
        check(ok == (capacity >= required), "capacity result");
        check(guarded[0] == '#' && guarded[capacity + 1] == '#', "capacity guards");
        check(capacity == 0 || (ok ? std::strcmp(guarded + 1, expected) == 0 : guarded[1] == '\0'),
              "insufficient capacity leaves no partial number");
    }
    check(!calc::format_number(CalcReal(1), nullptr, 0), "null output");
    char output[32] = "old";
    const int invalid_precisions[] = {-1, 0, std::numeric_limits<CalcReal>::max_digits10 + 1};
    for (int precision : invalid_precisions) {
        check(!calc::format_number(CalcReal(1), output, sizeof(output), precision) && output[0] == '\0',
              "invalid precision");
    }
    const CalcReal invalid[] = {
        std::numeric_limits<CalcReal>::infinity(), -std::numeric_limits<CalcReal>::infinity(),
        std::numeric_limits<CalcReal>::quiet_NaN(),
    };
    for (CalcReal number : invalid) {
        check(!calc::format_number(number, output, sizeof(output)) && output[0] == '\0', "nonfinite value");
    }
}

void test_random_finite_patterns() {
    std::uint64_t random = 0x4d595df4d0f33173ull;
    int finite_samples = 0;
    while (finite_samples < 10000) {
        random ^= random >> 12;
        random ^= random << 25;
        random ^= random >> 27;
        const std::uint64_t bits = random * 2685821657736338717ull;
        CalcReal value;
        if (sizeof(CalcReal) == sizeof(float)) {
            const std::uint32_t narrow = static_cast<std::uint32_t>(bits >> 32);
            float number;
            std::memcpy(&number, &narrow, sizeof(number));
            value = static_cast<CalcReal>(number);
        } else {
            double number;
            std::memcpy(&number, &bits, sizeof(number));
            value = static_cast<CalcReal>(number);
        }
        if (!std::isfinite(value)) continue;
        ++finite_samples;
        const int precision = 1 + static_cast<int>(bits % std::numeric_limits<CalcReal>::max_digits10);
        check_oracle(value, precision);
        check_oracle(value, std::numeric_limits<CalcReal>::max_digits10);
        check_round_trip(value);
    }
}

}  // namespace

int main() {
    test_boundaries();
    test_capacity_and_errors();
    test_random_finite_patterns();
    std::printf("Number formatting: %d checks, %d failures (%s).\n", g_checks, g_failures,
                sizeof(CalcReal) == sizeof(float) ? "float" : "double");
    return g_failures == 0 ? 0 : 1;
}
