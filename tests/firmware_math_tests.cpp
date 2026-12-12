#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

namespace {

int g_checks = 0;
int g_failures = 0;
int g_hardware_calls = 0;
int g_software_calls = 0;

std::uint64_t bits(double value) {
    std::uint64_t result;
    std::memcpy(&result, &value, sizeof(result));
    return result;
}

double from_bits(std::uint64_t value) {
    double result;
    std::memcpy(&result, &value, sizeof(result));
    return result;
}

void check(bool condition, const char* description) {
    ++g_checks;
    if (!condition) {
        if (g_failures < 20) std::printf("FAIL: %s\n", description);
        ++g_failures;
    }
}

bool same(double actual, double expected) {
    return (std::isnan(actual) && std::isnan(expected)) || bits(actual) == bits(expected);
}

double flush(double value) {
    return std::fpclassify(value) == FP_SUBNORMAL ? std::copysign(0.0, value) : value;
}

// This is a model of the datasheet's DCP contract, not a hardware simulator:
// normal operations round correctly; subnormal operands and results flush.
// Testing the actual wrapper against this model catches a missing fallback.
double hardware(double lhs, double rhs, char operation) {
    ++g_hardware_calls;
    lhs = flush(lhs);
    rhs = flush(rhs);
    switch (operation) {
        case '+': return flush(lhs + rhs);
        case '-': return flush(lhs - rhs);
        case 'r': return flush(rhs - lhs);
        case '*': return flush(lhs * rhs);
        default: return flush(lhs / rhs);
    }
}

}  // namespace

extern "C" {

double calc_dcp___aeabi_dadd(double a, double b) { return hardware(a, b, '+'); }
double calc_dcp___aeabi_dsub(double a, double b) { return hardware(a, b, '-'); }
double calc_dcp___aeabi_drsub(double a, double b) { return hardware(a, b, 'r'); }
double calc_dcp___aeabi_dmul(double a, double b) { return hardware(a, b, '*'); }
double calc_dcp___aeabi_ddiv(double a, double b) { return hardware(a, b, '/'); }
double calc_dcp_sqrt(double value) { ++g_hardware_calls; return flush(std::sqrt(flush(value))); }
double __real___aeabi_dadd(double a, double b) { ++g_software_calls; return a + b; }
double __real___aeabi_dsub(double a, double b) { ++g_software_calls; return a - b; }
double __real___aeabi_drsub(double a, double b) { ++g_software_calls; return b - a; }
double __real___aeabi_dmul(double a, double b) { ++g_software_calls; return a * b; }
double __real___aeabi_ddiv(double a, double b) { ++g_software_calls; return a / b; }
double __real_sqrt(double value) { ++g_software_calls; return std::sqrt(value); }
double __wrap___aeabi_dadd(double, double);
double __wrap___aeabi_dsub(double, double);
double __wrap___aeabi_drsub(double, double);
double __wrap___aeabi_dmul(double, double);
double __wrap___aeabi_ddiv(double, double);
double __wrap_sqrt(double);

}  // extern "C"

namespace {

void pair(double lhs, double rhs) {
    check(same(__wrap___aeabi_dadd(lhs, rhs), lhs + rhs), "addition matches IEEE result");
    check(same(__wrap___aeabi_dsub(lhs, rhs), lhs - rhs), "subtraction matches IEEE result");
    check(same(__wrap___aeabi_drsub(lhs, rhs), rhs - lhs), "reverse subtraction matches IEEE result");
    check(same(__wrap___aeabi_dmul(lhs, rhs), lhs * rhs), "multiplication matches IEEE result");
    check(same(__wrap___aeabi_ddiv(lhs, rhs), lhs / rhs), "division matches IEEE result");
}

void test_dispatch() {
    const double tiny = std::numeric_limits<double>::denorm_min();
    const double minimum = std::numeric_limits<double>::min();
    g_hardware_calls = g_software_calls = 0;
    check(__wrap___aeabi_dadd(1.0, 2.0) == 3.0 && g_hardware_calls == 1 && g_software_calls == 0,
          "ordinary addition uses DCP");
    g_hardware_calls = g_software_calls = 0;
    check(__wrap___aeabi_ddiv(minimum, 2.0) == minimum / 2.0 && g_hardware_calls == 1 && g_software_calls == 1,
          "normal input producing tiny output falls back");
    g_hardware_calls = g_software_calls = 0;
    check(__wrap___aeabi_dsub(std::nextafter(minimum, 1.0), minimum) == tiny &&
          g_hardware_calls == 1 && g_software_calls == 1, "normal cancellation preserves smallest subnormal");
    g_hardware_calls = g_software_calls = 0;
    check(__wrap___aeabi_dmul(tiny, 2.0) == tiny * 2.0 && g_hardware_calls == 0 && g_software_calls == 1,
          "subnormal input bypasses DCP");
    g_hardware_calls = g_software_calls = 0;
    check(same(__wrap___aeabi_dadd(-0.0, -0.0), -0.0) && g_hardware_calls == 0 && g_software_calls == 1,
          "signed zeros bypass DCP");
    g_hardware_calls = g_software_calls = 0;
    check(__wrap_sqrt(4.0) == 2.0 && g_hardware_calls == 1 && g_software_calls == 0,
          "positive normal sqrt uses DCP");
    g_hardware_calls = g_software_calls = 0;
    check(same(__wrap_sqrt(tiny), std::sqrt(tiny)) && g_hardware_calls == 0 && g_software_calls == 1,
          "subnormal sqrt bypasses DCP");
    g_hardware_calls = g_software_calls = 0;
    check(__wrap___aeabi_dmul(minimum, std::nextafter(1.0, 0.0)) == minimum &&
          g_hardware_calls == 1, "rounding from below min-normal reaches min-normal");
}

void test_boundaries() {
    const double tiny = std::numeric_limits<double>::denorm_min();
    const double minimum = std::numeric_limits<double>::min();
    const double maximum = std::numeric_limits<double>::max();
    const double infinity = std::numeric_limits<double>::infinity();
    const double values[] = {
        0.0, -0.0, tiny, -tiny, tiny * 2.0, tiny * 3.0, tiny * 4.0,
        std::nextafter(minimum, 0.0), minimum, -minimum, std::nextafter(minimum, 1.0),
        0.5, -0.5, 1.0, -1.0, std::nextafter(1.0, 0.0), std::nextafter(1.0, 2.0),
        2.0, -2.0, maximum, -maximum, infinity, -infinity, std::numeric_limits<double>::quiet_NaN(),
    };
    for (double lhs : values) {
        for (double rhs : values) pair(lhs, rhs);
        check(same(__wrap_sqrt(lhs), std::sqrt(lhs)), "sqrt boundary matches IEEE result");
    }
    for (int exponent = -1074; exponent <= 1023; ++exponent) {
        const double value = std::ldexp(1.0, exponent);
        pair(value, std::nextafter(value, 0.0));
        pair(value, -std::nextafter(value, 0.0));
        pair(value, std::nextafter(value, infinity));
        pair(value, -std::nextafter(value, infinity));
        pair(value, 2.0);
        pair(value, 0.5);
        check(same(__wrap_sqrt(value), std::sqrt(value)), "sqrt at binary power matches IEEE result");
    }
}

void test_random_patterns() {
    std::uint64_t random = 0xd1b54a32d192ed03ull;
    for (int sample = 0; sample < 100000; ++sample) {
        random ^= random >> 12;
        random ^= random << 25;
        random ^= random >> 27;
        const double lhs = from_bits(random * 2685821657736338717ull);
        random ^= random >> 12;
        random ^= random << 25;
        random ^= random >> 27;
        const double rhs = from_bits(random * 2685821657736338717ull);
        pair(lhs, rhs);
        check(same(__wrap_sqrt(lhs), std::sqrt(lhs)), "sqrt random pattern matches IEEE result");
    }
}

}  // namespace

int main() {
    test_dispatch();
    test_boundaries();
    test_random_patterns();
    std::printf("Firmware math dispatch: %d checks, %d failures.\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
