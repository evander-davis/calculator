#include "calc/statistics.hpp"

#include <cmath>

namespace calc {
namespace {

struct CompensatedSum {
    CalcReal value = 0;
    CalcReal correction = 0;

    void add(CalcReal term) {
        const CalcReal next = value + term;
        correction += std::fabs(value) >= std::fabs(term) ? (value - next) + term : (term - next) + value;
        value = next;
    }

    CalcReal total() const { return value + correction; }
};

CalcReal scaled_product(CalcReal lhs, CalcReal rhs, CalcReal factor) {
    if (lhs == 0 || rhs == 0 || factor == 0) return 0;
    int lhs_exp = 0;
    int rhs_exp = 0;
    int factor_exp = 0;
    const CalcReal fraction = std::frexp(lhs, &lhs_exp) * std::frexp(rhs, &rhs_exp) *
                              std::frexp(factor, &factor_exp);
    return std::ldexp(fraction, lhs_exp + rhs_exp + factor_exp);
}

CalcReal scaled_ratio(CalcReal factor, CalcReal numerator, CalcReal denominator) {
    if (factor == 0 || numerator == 0) return 0;
    int factor_exp = 0;
    int numerator_exp = 0;
    int denominator_exp = 0;
    const CalcReal fraction = std::frexp(factor, &factor_exp) * std::frexp(numerator, &numerator_exp) /
                              std::frexp(denominator, &denominator_exp);
    return std::ldexp(fraction, factor_exp + numerator_exp - denominator_exp);
}

CalcReal binary_scale(CalcReal magnitude) {
    if (magnitude == 0) return 0;
    int exponent = 0;
    std::frexp(magnitude, &exponent);
    return std::ldexp(CalcReal(1), exponent - 1);
}

StatsError validate(const NumericList& data, const NumericList* frequencies,
                    std::uint32_t& count) {
    count = 0;
    if (data.count > kListCapacity || (frequencies != nullptr &&
        (frequencies->count != data.count || frequencies->count > kListCapacity))) {
        return StatsError::SizeMismatch;
    }
    for (int i = 0; i < data.count; ++i) {
        const CalcReal weight = frequencies == nullptr ? CalcReal(1) : frequencies->values[i];
        if (!std::isfinite(weight) || weight < 0 || weight > kMaxStatFrequency ||
            std::floor(weight) != weight || count > kMaxStatFrequency - static_cast<std::uint32_t>(weight)) {
            return StatsError::InvalidFrequency;
        }
        if (!std::isfinite(data.values[i])) return StatsError::NonFinite;
        count += static_cast<std::uint32_t>(weight);
    }
    return count == 0 ? StatsError::Empty : StatsError::None;
}

std::uint32_t frequency(const NumericList* frequencies, int index) {
    return frequencies == nullptr ? 1u : static_cast<std::uint32_t>(frequencies->values[index]);
}

CalcReal ranked_value(const NumericList& data, const NumericList* frequencies,
                      const std::uint16_t* order, std::uint32_t rank) {
    std::uint32_t seen = 0;
    for (int i = 0; i < data.count; ++i) {
        seen += frequency(frequencies, order[i]);
        if (seen > rank) return data.values[order[i]];
    }
    return 0; // All callers supply a rank below the validated total frequency.
}

CalcReal median_range(const NumericList& data, const NumericList* frequencies,
                      const std::uint16_t* order, std::uint32_t start, std::uint32_t size) {
    const CalcReal upper = ranked_value(data, frequencies, order, start + size / 2);
    if ((size & 1u) != 0) return upper;
    const CalcReal lower = ranked_value(data, frequencies, order, start + size / 2 - 1);
    // Accepted data has a representable sum of squares, so this sum cannot
    // overflow. Halving each input first would erase minimum subnormals.
    return (lower + upper) / 2;
}

}  // namespace

StatsError one_variable_stats(const NumericList& data, const NumericList* frequencies,
                             OneVarStats& result) {
    result = {};
    StatsError error = validate(data, frequencies, result.count);
    if (error != StatsError::None) return error;

    CompensatedSum sum;
    int first = 0;
    while (frequency(frequencies, first) == 0) ++first;
    const CalcReal origin = data.values[first];
    const CalcReal n = static_cast<CalcReal>(result.count);
    CalcReal value_scale = 0;
    CalcReal origin_scale = 0;
    std::uint16_t order[kListCapacity]{};
    for (int i = 0; i < data.count; ++i) {
        order[i] = static_cast<std::uint16_t>(i);
        const CalcReal w = static_cast<CalcReal>(frequency(frequencies, i));
        if (w == 0) continue;
        const CalcReal value = data.values[i];
        sum.add(w * value);
        value_scale = std::fmax(value_scale, std::fabs(value));
        origin_scale = std::fmax(origin_scale, std::fabs(value - origin));
    }
    result.sum = sum.total();
    value_scale = binary_scale(value_scale);
    CompensatedSum squares;
    if (value_scale != 0) {
        for (int i = 0; i < data.count; ++i) {
            const CalcReal w = static_cast<CalcReal>(frequency(frequencies, i));
            if (w == 0) continue;
            const CalcReal normalized = data.values[i] / value_scale;
            squares.add(w * normalized * normalized);
        }
    }
    result.sum_squares = scaled_product(value_scale, value_scale, squares.total());
    if (!std::isfinite(result.sum) || !std::isfinite(result.sum_squares)) return StatsError::Overflow;

    result.mean = result.sum / n;
    if (origin_scale == 0) {
        result.mean = origin;
    } else if (origin_scale <= std::fabs(origin) / 2) {
        // Center clustered data before averaging to retain a small spread on
        // a large common offset. For broad/cancelling data the compensated
        // raw sum is more accurate than subtracting that offset afterward.
        CompensatedSum centered;
        origin_scale = binary_scale(origin_scale);
        for (int i = 0; i < data.count; ++i) {
            const CalcReal w = static_cast<CalcReal>(frequency(frequencies, i));
            if (w == 0) continue;
            centered.add(((data.values[i] - origin) / origin_scale) * w);
        }
        result.mean = std::fma(centered.total() / n, origin_scale, origin);
    }

    CalcReal deviation_scale = 0;
    for (int i = 0; i < data.count; ++i) {
        if (frequency(frequencies, i) != 0) {
            deviation_scale = std::fmax(deviation_scale, std::fabs(data.values[i] - result.mean));
        }
    }
    CompensatedSum variance;
    CompensatedSum residual;
    deviation_scale = binary_scale(deviation_scale);
    if (deviation_scale != 0) {
        for (int i = 0; i < data.count; ++i) {
            const CalcReal w = static_cast<CalcReal>(frequency(frequencies, i));
            if (w == 0) continue;
            const CalcReal delta = (data.values[i] - result.mean) / deviation_scale;
            variance.add(w * delta * delta);
            residual.add(w * delta);
        }
    }
    // Correct the scaled two-pass variance for rounding in the mean. Keep
    // its scale separate until after sqrt: tiny but representable deviations
    // must not disappear merely because their squared values underflow.
    CalcReal m2 = std::fma(-residual.total(), residual.total() / n, variance.total());
    if (m2 < 0) m2 = 0;
    result.population_sd = deviation_scale * std::sqrt(m2 / n);
    result.sample_sd = result.count > 1 ? deviation_scale * std::sqrt(m2 / (n - 1)) : 0;
    if (!std::isfinite(result.mean) || !std::isfinite(result.population_sd) ||
        !std::isfinite(result.sample_sd)) return StatsError::Overflow;

    // Stable insertion sort of indices needs only 256 bytes of scratch space.
    for (int i = 1; i < data.count; ++i) {
        const std::uint16_t value = order[i];
        int j = i;
        while (j > 0 && data.values[order[j - 1]] > data.values[value]) {
            order[j] = order[j - 1];
            --j;
        }
        order[j] = value;
    }
    result.minimum = ranked_value(data, frequencies, order, 0);
    result.maximum = ranked_value(data, frequencies, order, result.count - 1);
    result.median = median_range(data, frequencies, order, 0, result.count);
    if (result.count == 1) {
        result.q1 = result.q3 = result.median;
    } else {
        const std::uint32_t half = result.count / 2;
        result.q1 = median_range(data, frequencies, order, 0, half);
        result.q3 = median_range(data, frequencies, order, result.count - half, half);
    }
    return StatsError::None;
}

StatsError two_variable_stats(const NumericList& x, const NumericList& y,
                             const NumericList* frequencies, TwoVarStats& result) {
    result = {};
    if (x.count != y.count) return StatsError::SizeMismatch;
    StatsError error = one_variable_stats(x, frequencies, result.x);
    if (error != StatsError::None) return error;
    error = one_variable_stats(y, frequencies, result.y);
    if (error != StatsError::None) return error;
    CalcReal x_scale = 0;
    CalcReal y_scale = 0;
    CalcReal x_value_scale = 0;
    CalcReal y_value_scale = 0;
    for (int i = 0; i < x.count; ++i) {
        if (frequency(frequencies, i) == 0) continue;
        x_scale = std::fmax(x_scale, std::fabs(x.values[i] - result.x.mean));
        y_scale = std::fmax(y_scale, std::fabs(y.values[i] - result.y.mean));
        x_value_scale = std::fmax(x_value_scale, std::fabs(x.values[i]));
        y_value_scale = std::fmax(y_value_scale, std::fabs(y.values[i]));
    }
    x_scale = binary_scale(x_scale);
    y_scale = binary_scale(y_scale);
    x_value_scale = binary_scale(x_value_scale);
    y_value_scale = binary_scale(y_value_scale);
    CompensatedSum products;
    CompensatedSum cross;
    CompensatedSum xx;
    CompensatedSum yy;
    CompensatedSum dx_sum;
    CompensatedSum dy_sum;
    for (int i = 0; i < x.count; ++i) {
        const CalcReal w = static_cast<CalcReal>(frequency(frequencies, i));
        if (w == 0) continue;
        const CalcReal dx = x_scale == 0 ? 0 : (x.values[i] - result.x.mean) / x_scale;
        const CalcReal dy = y_scale == 0 ? 0 : (y.values[i] - result.y.mean) / y_scale;
        if (x_value_scale != 0 && y_value_scale != 0) {
            products.add(w * (x.values[i] / x_value_scale) * (y.values[i] / y_value_scale));
        }
        cross.add(w * dx * dy);
        xx.add(w * dx * dx);
        yy.add(w * dy * dy);
        dx_sum.add(w * dx);
        dy_sum.add(w * dy);
    }
    const CalcReal n = static_cast<CalcReal>(result.x.count);
    const CalcReal sxx = std::fmax(CalcReal(0), std::fma(-dx_sum.total(), dx_sum.total() / n, xx.total()));
    const CalcReal syy = std::fmax(CalcReal(0), std::fma(-dy_sum.total(), dy_sum.total() / n, yy.total()));
    const CalcReal sxy = std::fma(-dx_sum.total(), dy_sum.total() / n, cross.total());
    result.sum_products = scaled_product(x_value_scale, y_value_scale, products.total());
    result.sample_covariance = result.x.count > 1 ? scaled_product(x_scale, y_scale, sxy / (n - 1)) : 0;
    if (!std::isfinite(result.sum_products) || !std::isfinite(result.sample_covariance)) return StatsError::Overflow;
    result.regression_valid = result.x.count > 1 && sxx > 0;
    result.correlation_valid = result.regression_valid && syy > 0;
    if (result.regression_valid) {
        result.slope = scaled_ratio(sxy / sxx, y_scale, x_scale);
        result.intercept = std::fma(-result.slope, result.x.mean, result.y.mean);
        if (!std::isfinite(result.slope) || !std::isfinite(result.intercept)) return StatsError::Overflow;
    }
    if (result.correlation_valid) {
        result.correlation = (sxy / std::sqrt(sxx)) / std::sqrt(syy);
        if (result.correlation > 1) result.correlation = 1;
        if (result.correlation < -1) result.correlation = -1;
        result.r_squared = result.correlation * result.correlation;
    }
    return StatsError::None;
}

const char* stats_error_text(StatsError error) {
    switch (error) {
        case StatsError::None: return "";
        case StatsError::Empty: return "List has no observations";
        case StatsError::SizeMismatch: return "Lists must have equal length";
        case StatsError::InvalidFrequency: return "Frequency: whole counts, 0..1e6";
        case StatsError::NonFinite: return "Use finite real values";
        case StatsError::Overflow: return "Data exceeds numeric range";
    }
    return "Statistics error";
}

}  // namespace calc
