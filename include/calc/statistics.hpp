#pragma once

#include "calc/calculator.hpp"

namespace calc {

constexpr int kListCount = 6;
constexpr int kListCapacity = 128;
constexpr std::uint32_t kMaxStatFrequency = 1000000;

struct NumericList {
    CalcReal values[kListCapacity];
    std::uint16_t count;
};

enum class StatsError : std::uint8_t {
    None,
    Empty,
    SizeMismatch,
    InvalidFrequency,
    NonFinite,
    Overflow
};

struct OneVarStats {
    std::uint32_t count;
    CalcReal mean;
    CalcReal sum;
    CalcReal sum_squares;
    CalcReal sample_sd;
    CalcReal population_sd;
    CalcReal minimum;
    CalcReal q1;
    CalcReal median;
    CalcReal q3;
    CalcReal maximum;
};

struct TwoVarStats {
    OneVarStats x;
    OneVarStats y;
    CalcReal sum_products;
    CalcReal sample_covariance;
    CalcReal slope;
    CalcReal intercept;
    CalcReal correlation;
    CalcReal r_squared;
    bool regression_valid;
    bool correlation_valid;
};

// Frequencies are optional nonnegative integer counts. Quartiles exclude the
// median for odd sample sizes, matching the calculator's list statistics.
// Runtime storage and execution are bounded by kListCapacity, not frequency.
StatsError one_variable_stats(const NumericList& data, const NumericList* frequencies,
                             OneVarStats& result);
StatsError two_variable_stats(const NumericList& x, const NumericList& y,
                             const NumericList* frequencies, TwoVarStats& result);
const char* stats_error_text(StatsError error);

const NumericList* calc_debug_list(int index);
const char* calc_debug_stats_status();
bool calc_debug_stats_results();

}  // namespace calc
