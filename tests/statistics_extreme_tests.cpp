#include "calc/statistics.hpp"

#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <limits>

namespace {

using calc::CalcReal;
using calc::NumericList;
using calc::StatsError;

int checks = 0;
int failures = 0;
constexpr bool narrow = sizeof(CalcReal) == sizeof(float);
constexpr CalcReal tolerance = narrow ? CalcReal(5e-5) : CalcReal(2e-12);

void check(bool condition, const char* message) {
    ++checks;
    if (!condition) {
        std::printf("FAIL: %s\n", message);
        ++failures;
    }
}

bool relative(CalcReal actual, CalcReal expected) {
    if (expected == 0) return actual == 0;
    return std::isfinite(actual) && actual != 0 && std::fabs(actual / expected - CalcReal(1)) <= tolerance;
}

NumericList list(std::initializer_list<CalcReal> values) {
    NumericList result{};
    for (CalcReal value : values) result.values[result.count++] = value;
    return result;
}

void test_tiny_spreads() {
    const CalcReal scale = narrow ? CalcReal(1e-30) : CalcReal(1e-200);
    auto x = list({scale, 2 * scale, 3 * scale, 4 * scale, 5 * scale});
    auto y = list({5 * scale, 8 * scale, 11 * scale, 14 * scale, 17 * scale});
    calc::TwoVarStats result{};
    check(calc::two_variable_stats(x, y, nullptr, result) == StatsError::None, "tiny paired observations accepted");
    check(relative(result.x.mean, 3 * scale) && relative(result.x.sum, 15 * scale), "tiny mean and sum survive");
    check(relative(result.x.sample_sd, std::sqrt(CalcReal(2.5)) * scale), "tiny sample SD survives squared underflow");
    check(relative(result.x.population_sd, std::sqrt(CalcReal(2)) * scale), "tiny population SD survives squared underflow");
    check(result.x.sum_squares == 0 && result.sample_covariance == 0, "unrepresentable squared quantities may underflow");
    check(result.regression_valid && result.correlation_valid, "underflowed covariance does not invalidate model");
    check(relative(result.slope, 3) && relative(result.intercept, 2 * scale), "tiny observations preserve regression coefficients");
    check(relative(result.correlation, 1) && relative(result.r_squared, 1), "tiny observations preserve correlation");

    const CalcReal large = narrow ? CalcReal(1e15) : CalcReal(1e150);
    const auto cancellation = list({large, scale, -large});
    calc::OneVarStats single{};
    check(calc::one_variable_stats(cancellation, nullptr, single) == StatsError::None, "wide cancelling observations accepted");
    check(single.sum == scale && relative(single.mean, scale / 3), "compensated sum retains small residual after cancellation");
    check(relative(single.sample_sd, large), "wide cancelling sample SD");
}

void test_subnormals() {
    const CalcReal smallest = std::numeric_limits<CalcReal>::denorm_min();
    auto data = list({smallest, smallest});
    calc::OneVarStats one{};
    check(calc::one_variable_stats(data, nullptr, one) == StatsError::None, "minimum subnormal observations accepted");
    check(one.mean == smallest && one.median == smallest && one.q1 == smallest && one.q3 == smallest,
          "mean and quartiles do not halve away minimum subnormals");
    check(one.sum == 2 * smallest && one.sample_sd == 0, "constant subnormal sum and SD");
    data = list({0, 2 * smallest});
    check(calc::one_variable_stats(data, nullptr, one) == StatsError::None && one.mean == smallest && one.population_sd == smallest,
          "representable subnormal population SD survives");
    data = list({0, smallest});
    check(calc::one_variable_stats(data, nullptr, one) == StatsError::None && one.population_sd == 0 && one.sample_sd == smallest,
          "sample SD can survive when population SD rounds to zero");
    calc::TwoVarStats pair{};
    check(calc::two_variable_stats(data, data, nullptr, pair) == StatsError::None && pair.regression_valid && pair.correlation_valid,
          "subnormal differences define a regression");
    check(pair.slope == 1 && pair.intercept == 0 && relative(pair.correlation, 1), "subnormal regression coefficients");

    const int exponent = narrow ? -80 : -545;
    const CalcReal value = std::ldexp(CalcReal(1), exponent);
    data = list({value});
    auto weights = list({1000000});
    const CalcReal squares = std::ldexp(CalcReal(1000000), 2 * exponent);
    check(squares > 0, "weighted subnormal-square fixture is representable");
    check(calc::one_variable_stats(data, &weights, one) == StatsError::None && one.sum_squares == squares,
          "weighted sum of squares survives individual product underflow");
    check(calc::two_variable_stats(data, data, &weights, pair) == StatsError::None && pair.sum_products == squares,
          "weighted product sum survives individual product underflow");
}

void test_offset_and_overflow() {
    const int exponent = narrow ? 40 : 480;
    const CalcReal origin = std::ldexp(CalcReal(1.5), exponent);
    const CalcReal spacing = std::ldexp(CalcReal(1), exponent - std::numeric_limits<CalcReal>::digits + 1);
    const auto clustered = list({origin - 2 * spacing, origin - spacing, origin, origin + spacing, origin + 2 * spacing});
    calc::OneVarStats result{};
    check(calc::one_variable_stats(clustered, nullptr, result) == StatsError::None, "large offset with adjacent representable values");
    check(result.mean == origin && relative(result.sample_sd, spacing * std::sqrt(CalcReal(2.5))),
          "large common offset retains one-ULP spread");

    const int edge_exponent = std::numeric_limits<CalcReal>::max_exponent / 2 - 1;
    const CalcReal edge = std::ldexp(CalcReal(1), edge_exponent);
    const auto extremes = list({-edge, edge});
    check(calc::one_variable_stats(extremes, nullptr, result) == StatsError::None, "large representable sum of squares accepted");
    check(result.sum == 0 && result.sum_squares == std::ldexp(CalcReal(2), 2 * edge_exponent),
          "sum of squares does not overflow its intermediate scale");
    check(relative(result.sample_sd, std::sqrt(CalcReal(2)) * edge), "large representable sample SD");
    const auto weights = list({2, 2});
    check(calc::one_variable_stats(extremes, &weights, result) == StatsError::Overflow,
          "truly unrepresentable sum of squares reports overflow");

    if (narrow) {
        const CalcReal a = std::ldexp(CalcReal(1), -100);
        const CalcReal b = std::ldexp(CalcReal(1), 40);
        const CalcReal delta = std::ldexp(CalcReal(1), 25);
        const auto x = list({-a, -a, a, a});
        const auto y = list({-b, b + delta, -b, b});
        calc::TwoVarStats pair{};
        check(calc::two_variable_stats(x, y, nullptr, pair) == StatsError::None && pair.regression_valid,
              "finite slope survives overflowing ratio of deviation scales");
        check(relative(pair.slope, -std::ldexp(CalcReal(1), 123)), "scaled slope recovers finite coefficient");
    }
}

void test_scale_invariance() {
    const int float_exponents[] = {-140, -100, -40, 0, 30, 60};
    const int double_exponents[] = {-1070, -700, -500, -20, 0, 300, 500};
    const int* exponents = narrow ? float_exponents : double_exponents;
    const int count = narrow ? 6 : 7;
    for (int i = 0; i < count; ++i) {
        const CalcReal a = std::ldexp(CalcReal(1), exponents[i]);
        for (int j = 0; j < count; ++j) {
            const CalcReal b = std::ldexp(CalcReal(1), exponents[j]);
            const auto x = list({-2 * a, -a, 0, a, 2 * a});
            const auto y = list({4 * b, 2 * b, 0, -2 * b, -4 * b});
            const CalcReal slope = std::ldexp(CalcReal(-2), exponents[j] - exponents[i]);
            calc::TwoVarStats pair{};
            const StatsError error = calc::two_variable_stats(x, y, nullptr, pair);
            if (!std::isfinite(slope)) {
                check(error == StatsError::Overflow, "unrepresentable regression coefficient reports overflow");
                continue;
            }
            check(error == StatsError::None && pair.regression_valid && pair.correlation_valid,
                  "scale-invariant regression remains defined");
            check(pair.slope == slope && pair.intercept == 0 && relative(pair.correlation, -1),
                  "independent axis scales preserve exact model");
            check(pair.sample_covariance == std::ldexp(CalcReal(-5), exponents[i] + exponents[j]),
                  "covariance scale applied only at final output");
            check(pair.sum_products == std::ldexp(CalcReal(-20), exponents[i] + exponents[j]),
                  "product sum scale applied only at final output");
            check(pair.x.sample_sd == std::ldexp(std::sqrt(CalcReal(2.5)), exponents[i]),
                  "sample SD remains independent of squared output range");
        }
    }
}

}  // namespace

int main() {
    test_tiny_spreads();
    test_subnormals();
    test_offset_and_overflow();
    test_scale_invariance();
    std::printf("Statistics extreme checks: %d, failures: %d (%s)\n", checks, failures, narrow ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
