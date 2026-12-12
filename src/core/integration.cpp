#include "calc/integration.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace calc {
namespace {

// Keep post-sample arithmetic frames out of the recursive evaluator callback
// path, including under size optimization and link-time optimization.
#if defined(_MSC_VER)
#define CALC_INTEGRATION_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define CALC_INTEGRATION_NOINLINE __attribute__((noinline))
#else
#define CALC_INTEGRATION_NOINLINE
#endif

// Formula references: NIST DLMF3.5 and the original QUADPACK dqk15/dqage
// descriptions at netlib.org/quadpack. This driver and its scaled arithmetic
// are purpose-built for finite CalcReal callbacks and fixed shared storage.
constexpr double kNodes[8] = {
    .991455371120812639206854697526329, .949107912342758524526189684047851,
    .864864423359769072789712788640926, .741531185599394439863864773280788,
    .586087235467691130294144838258730, .405845151377397166906606412076961,
    .207784955007898467600689403773245, 0
};
constexpr double kKronrod[8] = {
    .022935322010529224963732008058970, .063092092629978553290700663189204,
    .104790010322250183839876322541518, .140653259715525918745189590510238,
    .169004726639267902826583426598550, .190350578064785409913256402421014,
    .204432940075298892414161999234649, .209482141084727828012999174891714
};
constexpr double kGauss[4] = {
    .129484966168869693270611432679082, .279705391489276667901467771423780,
    .381830050505118944950369775488975, .417959183673469387755102040816327
};
constexpr unsigned kOwners = 12;
// Accumulation is binary64 even when callback inputs/results are binary32.
// Keep a sample-rounding allowance without applying the much larger binary32
// QUADPACK arithmetic allowance to operations performed in binary64.
constexpr double kRoundoff = std::max(50 * std::numeric_limits<double>::epsilon(),
                                    4 * double(std::numeric_limits<CalcReal>::epsilon()));

struct Panel {
    CalcReal lower, upper;
    double area, error, absolute;
    int exponent;
    unsigned char owner;
};
struct Frame {
    double samples[15];
    unsigned count;
    bool active;
};
Panel g_panels[kIntegrationPanelCapacity]{};
Frame g_frames[kOwners]{};

struct Lease {
    unsigned char owner = 0;
    Lease() {
        for (unsigned i = 0; i < kOwners; ++i) {
            if (!g_frames[i].active) {
                g_frames[i].active = true;
                g_frames[i].count = 0;
                owner = static_cast<unsigned char>(i + 1);
                break;
            }
        }
    }
    ~Lease() {
        if (owner == 0) return;
        for (auto& panel : g_panels) if (panel.owner == owner) panel.owner = 0;
        g_frames[owner - 1].active = false;
    }
    int allocate(CalcReal lower, CalcReal upper) const {
        for (unsigned i = 0; i < kIntegrationPanelCapacity; ++i) {
            if (g_panels[i].owner == 0) {
                g_panels[i] = {lower, upper, 0, 0, 0, 0, owner};
                return static_cast<int>(i);
            }
        }
        return -1;
    }
};

struct Compensated {
    double sum = 0, correction = 0;
    void add(double value) {
        const double next = sum + value;
        correction += std::fabs(sum) >= std::fabs(value) ? (sum - next) + value : (value - next) + sum;
        sum = next;
    }
    double value() const { return sum + correction; }
};

struct Scaled {
    double fraction;
    int exponent;
};

Scaled normalized(double fraction, int exponent = 0) {
    if (fraction == 0) return {0, 0};
    int shift = 0;
    const double mantissa = std::frexp(fraction, &shift);
    return {mantissa, exponent + shift};
}

bool less_equal(Scaled lhs, Scaled rhs) {
    if (lhs.fraction == 0) return true;
    if (rhs.fraction == 0) return false;
    return lhs.exponent < rhs.exponent || (lhs.exponent == rhs.exponent && lhs.fraction <= rhs.fraction);
}

Scaled product(Scaled value, Scaled factor) {
    return normalized(value.fraction * factor.fraction, value.exponent + factor.exponent);
}

Scaled add(Scaled lhs, Scaled rhs) {
    if (lhs.fraction == 0) return rhs;
    if (rhs.fraction == 0) return lhs;
    const int exponent = std::max(lhs.exponent, rhs.exponent);
    return normalized(std::ldexp(lhs.fraction, lhs.exponent - exponent) +
                      std::ldexp(rhs.fraction, rhs.exponent - exponent), exponent);
}

Scaled rounding_error(Scaled value, CalcReal rounded) {
    const Scaled difference = add(value, normalized(-double(rounded)));
    return {std::fabs(difference.fraction), difference.exponent};
}

EvalResult failed(EvalError error) { return {false, 0, 0, error, 0}; }
EvalResult success(CalcReal value) { return {true, value, 0, EvalError::None, -1}; }

struct Interval {
    double middle, half;
    int exponent;
};

Interval scaled_interval(CalcReal lower, CalcReal upper) {
    int exponent = 0;
    std::frexp(std::max(std::fabs(double(lower)), std::fabs(double(upper))), &exponent);
    const double a = std::ldexp(double(lower), -exponent), b = std::ldexp(double(upper), -exponent);
    return {(a + b) / 2, (b - a) / 2, exponent};
}

CalcReal point(const Panel& panel, const Interval& interval, double node) {
    const double value = std::ldexp(std::fma(interval.half, node, interval.middle), interval.exponent);
    return static_cast<CalcReal>(std::max(double(panel.lower), std::min(double(panel.upper), value)));
}

CALC_INTEGRATION_NOINLINE EvalResult finish_panel(Panel& panel, Frame& frame, const Interval& interval,
                                                  int sample_exponent, bool constant, bool collapsed) {
    if (collapsed && !constant) return failed(EvalError::NoConvergence);
    if (sample_exponent == std::numeric_limits<int>::min()) {
        panel.area = panel.error = panel.absolute = 0;
        panel.exponent = 0;
        return success(0);
    }
    for (auto& value : frame.samples) value = std::ldexp(value, -sample_exponent);
    Compensated kronrod{}, gauss{}, absolute{};
    for (unsigned i = 0; i < 15; ++i) {
        const unsigned index = i == 14 ? 7 : i / 2;
        kronrod.add(kKronrod[index] * frame.samples[i]);
        absolute.add(kKronrod[index] * std::fabs(frame.samples[i]));
        if (i == 14) gauss.add(kGauss[3] * frame.samples[i]);
        else if ((index % 2) == 1) gauss.add(kGauss[index / 2] * frame.samples[i]);
    }
    const double estimate = constant ? 2 * frame.samples[0] : kronrod.value();
    const double magnitude = constant ? std::fabs(estimate) : absolute.value();
    Compensated variation{};
    for (unsigned i = 0; i < 15; ++i)
        variation.add(kKronrod[i == 14 ? 7 : i / 2] * std::fabs(frame.samples[i] - estimate / 2));
    const double deviation = variation.value();
    double error = constant ? 0 : std::fabs(estimate - gauss.value());
    if (deviation > 0 && error > 0) {
        const double ratio = std::min(1.0, 200 * (error / deviation));
        error = deviation * ratio * std::sqrt(ratio);
    }
    error = std::max(error, kRoundoff * magnitude);
    panel.area = interval.half * estimate;
    panel.error = interval.half * error;
    panel.absolute = interval.half * magnitude;
    panel.exponent = interval.exponent + sample_exponent;
    return success(0);
}

EvalResult evaluate_panel(Panel& panel, Frame& frame, EvalResult (*sample)(CalcReal, void*), void* user,
                           bool (*consume_work)(unsigned)) {
    const Interval interval = scaled_interval(panel.lower, panel.upper);
    int sample_exponent = std::numeric_limits<int>::min();
    bool constant = true, collapsed = false;
    CalcReal previous_left = panel.lower, previous_right = panel.upper;
    for (unsigned i = 0; i < 15; ++i) {
        if (frame.count >= kIntegrationSampleLimit) return failed(EvalError::NoConvergence);
        if (consume_work != nullptr && !consume_work(1)) return failed(EvalError::WorkLimit);
        ++frame.count;
        const double node = i == 14 ? 0 : (i % 2 == 0 ? -kNodes[i / 2] : kNodes[i / 2]);
        CalcReal x = point(panel, interval, node);
        if (!(x > panel.lower && x < panel.upper)) {
            collapsed = true;
            const CalcReal interior = std::nextafter(x, x == panel.lower ? panel.upper : panel.lower);
            if (interior > panel.lower && interior < panel.upper) x = interior;
        }
        if (i == 14) collapsed |= !(x > previous_left && x < previous_right);
        else if (i % 2 == 0) { collapsed |= !(x > previous_left); previous_left = x; }
        else { collapsed |= !(x < previous_right); previous_right = x; }
        const EvalResult value = sample(x, user);
        // With no interior representable point, equal finite samples can
        // still resolve a constant panel. Callback errors, including budget
        // and depth failures, keep their exact identity on this fallback.
        if (!value.ok) return value;
        if (value.imag != CalcReal(0)) return failed(EvalError::Domain);
        if (!std::isfinite(value.value)) return failed(EvalError::Overflow);
        frame.samples[i] = value.value;
        if (i != 0 && value.value != frame.samples[0]) constant = false;
        if (value.value != CalcReal(0)) {
            int exponent = 0;
            std::frexp(double(value.value), &exponent);
            sample_exponent = std::max(sample_exponent, exponent);
        }
    }
    return finish_panel(panel, frame, interval, sample_exponent, constant, collapsed);
}

struct Totals {
    Scaled area, error, absolute;
    int worst;
};

Totals totals(unsigned char owner) {
    int exponent = std::numeric_limits<int>::min(), worst = -1;
    Scaled largest_error{0, 0};
    for (unsigned i = 0; i < kIntegrationPanelCapacity; ++i) {
        const Panel& panel = g_panels[i];
        if (panel.owner != owner) continue;
        if (panel.absolute != 0) exponent = std::max(exponent, panel.exponent);
        const Scaled error = normalized(panel.error, panel.exponent);
        if (worst < 0 || !less_equal(error, largest_error)) {
            largest_error = error;
            worst = static_cast<int>(i);
        }
    }
    if (exponent == std::numeric_limits<int>::min()) return {{0, 0}, {0, 0}, {0, 0}, worst};
    Compensated area{}, error{}, absolute{};
    for (const auto& panel : g_panels) {
        if (panel.owner != owner || panel.absolute == 0) continue;
        const int shift = panel.exponent - exponent;
        area.add(std::ldexp(panel.area, shift));
        error.add(std::ldexp(panel.error, shift));
        absolute.add(std::ldexp(panel.absolute, shift));
    }
    return {normalized(area.value(), exponent), normalized(error.value(), exponent),
            normalized(absolute.value(), exponent), worst};
}

// Returns true only when another pair of panels needs sampling. Neither this
// helper nor finish_panel calls the evaluator or changes its work budget.
CALC_INTEGRATION_NOINLINE bool prepare_refinement(const Lease& lease, const Scaled& requested, bool reverse,
                                                  int& left, int& right, EvalResult& result) {
    const Totals sum = totals(lease.owner);
    const Scaled area_magnitude{std::fabs(sum.area.fraction), sum.area.exponent};
    const Scaled relative = product(area_magnitude, requested);
    const Scaled target = less_equal(requested, relative) ? relative : requested;
    if (less_equal(sum.error, target)) {
        const double value = std::ldexp(reverse ? -sum.area.fraction : sum.area.fraction, sum.area.exponent);
        const CalcReal rounded = static_cast<CalcReal>(value);
        if (!std::isfinite(rounded)) result = failed(EvalError::Overflow);
        else {
            // The callback type and final result may be narrower than the
            // accumulator. Do not silently discard an explicit tight request
            // when the correctly rounded result cannot meet it.
            const Scaled rounded_error = rounding_error(sum.area, reverse ? -rounded : rounded);
            result = less_equal(add(sum.error, rounded_error), target) ?
                     success(rounded) : failed(EvalError::NoConvergence);
        }
        return false;
    }
    // Roundoff and exhausted representable nodes cannot be repaired by
    // more samples. Error estimates still are not certificates against
    // arbitrary narrow features missed by every sampled abscissa.
    if (!less_equal(product(sum.absolute, normalized(kRoundoff)), target)) {
        result = failed(EvalError::NoConvergence);
        return false;
    }
    Panel& parent = g_panels[sum.worst];
    const Interval interval = scaled_interval(parent.lower, parent.upper);
    const CalcReal middle = point(parent, interval, 0);
    if (!(middle > parent.lower && middle < parent.upper)) {
        result = failed(EvalError::NoConvergence);
        return false;
    }
    right = lease.allocate(middle, parent.upper);
    if (right < 0) {
        result = failed(EvalError::NoConvergence);
        return false;
    }
    parent.upper = middle;
    left = sum.worst;
    return true;
}

#undef CALC_INTEGRATION_NOINLINE

}  // namespace

EvalResult integrate_finite(EvalResult (*sample)(CalcReal, void*), void* user,
                            CalcReal lower, CalcReal upper, CalcReal tolerance,
                            bool (*consume_work)(unsigned)) {
    if (sample == nullptr || !std::isfinite(lower) || !std::isfinite(upper) ||
        !std::isfinite(tolerance) || !(tolerance > CalcReal(0))) return failed(EvalError::Domain);
    if (lower == upper) return success(0);
    const bool reverse = lower > upper;
    if (reverse) std::swap(lower, upper);
    const Lease lease;
    if (lease.owner == 0) return failed(EvalError::NoConvergence);
    const int first = lease.allocate(lower, upper);
    if (first < 0) return failed(EvalError::NoConvergence);
    Frame& frame = g_frames[lease.owner - 1];
    EvalResult result = evaluate_panel(g_panels[first], frame, sample, user, consume_work);
    if (!result.ok) return result;
    const Scaled requested = normalized(tolerance);
    while (true) {
        if (consume_work != nullptr && !consume_work(kIntegrationPanelCapacity)) return failed(EvalError::WorkLimit);
        int left = -1, right = -1;
        if (!prepare_refinement(lease, requested, reverse, left, right, result)) return result;
        result = evaluate_panel(g_panels[left], frame, sample, user, consume_work);
        if (!result.ok) return result;
        result = evaluate_panel(g_panels[right], frame, sample, user, consume_work);
        if (!result.ok) return result;
    }
}

}  // namespace calc
