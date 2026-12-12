#include "calc/differentiation.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace calc {
namespace {

// These boundaries keep temporary arithmetic frames out of the recursive
// callback path even with size optimization or link-time optimization.
#if defined(_MSC_VER)
#define CALC_DERIVATIVE_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define CALC_DERIVATIVE_NOINLINE __attribute__((noinline))
#else
#define CALC_DERIVATIVE_NOINLINE
#endif

// Differentiated quadratic interpolation and Richardson extrapolation are
// standard finite-difference formulas (NIST DLMF3.4). Actual rounded nodes,
// power-of-two scaling, fixed storage and the diagnostic policy are local.
constexpr unsigned kOwners = 12;
constexpr double kTolerance = sizeof(CalcReal) == sizeof(float) ? 1e-3 : 1e-8;
constexpr double kSampleRoundoff = double(std::numeric_limits<CalcReal>::epsilon()) / 2;
constexpr double kArithmeticRoundoff = 16 * std::numeric_limits<double>::epsilon();
constexpr double kOffGrid = .577350269189625764509148780501957;

struct Scaled { double fraction = 0; int exponent = 0; };

Scaled normalized(double fraction, int exponent = 0) {
    if (fraction == 0) return {};
    int shift = 0;
    const double value = std::frexp(fraction, &shift);
    return {value, exponent + shift};
}
Scaled negative(Scaled a) { return {-a.fraction, a.exponent}; }
Scaled magnitude(Scaled a) { return {std::fabs(a.fraction), a.exponent}; }
Scaled add(Scaled a, Scaled b) {
    if (a.fraction == 0) return b;
    if (b.fraction == 0) return a;
    const int exponent = std::max(a.exponent, b.exponent);
    return normalized(std::ldexp(a.fraction, a.exponent - exponent) +
                      std::ldexp(b.fraction, b.exponent - exponent), exponent);
}
Scaled difference(Scaled a, Scaled b) { return add(a, negative(b)); }
Scaled multiply(Scaled a, double b) { return normalized(a.fraction * b, a.exponent); }
Scaled product(Scaled a, Scaled b) { return normalized(a.fraction * b.fraction, a.exponent + b.exponent); }
Scaled divide(Scaled a, Scaled b) { return normalized(a.fraction / b.fraction, a.exponent - b.exponent); }
bool less_equal(Scaled a, Scaled b) {
    if (a.fraction == 0) return true;
    if (b.fraction == 0) return false;
    return a.exponent < b.exponent || (a.exponent == b.exponent && a.fraction <= b.fraction);
}
Scaled maximum(Scaled a, Scaled b) { return less_equal(a, b) ? b : a; }
double ratio(Scaled a, Scaled b) {
    return std::ldexp(a.fraction / b.fraction, a.exponent - b.exponent);
}
Scaled target(Scaled value) { return multiply(maximum(normalized(1), magnitude(value)), kTolerance); }

struct Stencil {
    Scaled left_distance, right_distance;
    Scaled left_slope, right_slope;
    Scaled left_error, right_error;
    Scaled derivative, error, secant;
};
struct Estimate {
    Scaled derivative, error, left, right, side_error;
};
struct Frame {
    Stencil previous, current, best_outer;
    Scaled fixed, previous_estimate, previous_side_gap, best, best_error;
    CalcReal center_value = 0;
    CalcReal previous_radius = 0, best_radius = 0, largest_radius = 0;
    unsigned calls = 0, refinements = 0;
    bool best_valid = false, best_sides_decay = false;
    bool active = false;
};
Frame g_frames[kOwners]{};

struct Lease {
    Frame* frame = nullptr;
    Lease() {
        for (auto& candidate : g_frames) {
            if (!candidate.active) {
                candidate = {};
                candidate.active = true;
                frame = &candidate;
                break;
            }
        }
    }
    ~Lease() { if (frame != nullptr) frame->active = false; }
};

EvalResult failed(EvalError error) { return {false, 0, 0, error, 0}; }
EvalResult success(CalcReal value) { return {true, value, 0, EvalError::None, -1}; }
bool soft_error(EvalError error) {
    return error == EvalError::Domain || error == EvalError::DivideByZero || error == EvalError::Overflow;
}

EvalResult sample_value(Frame& frame, EvalResult (*sample)(CalcReal, void*), void* user,
                        CalcReal x, bool (*consume_work)(unsigned)) {
    if (frame.calls >= kDerivativeSampleLimit) return failed(EvalError::NoConvergence);
    if (consume_work != nullptr && !consume_work(1)) return failed(EvalError::WorkLimit);
    ++frame.calls;
    const EvalResult result = sample(x, user);
    if (!result.ok) return result;
    if (result.imag != CalcReal(0)) return failed(EvalError::Domain);
    if (!std::isfinite(result.value)) return failed(EvalError::Overflow);
    return result;
}

bool endpoints(CalcReal center, CalcReal radius, CalcReal& left, CalcReal& right) {
    left = CalcReal(double(center) - double(radius));
    right = CalcReal(double(center) + double(radius));
    return std::isfinite(left) && std::isfinite(right) && left < center && right > center;
}

CALC_DERIVATIVE_NOINLINE void calculate_stencil(Frame& frame, CalcReal center, CalcReal left, CalcReal right, CalcReal lhs, CalcReal rhs) {
    Stencil& out = frame.current;
    const Scaled middle = normalized(center), f0 = normalized(frame.center_value);
    const Scaled fl = normalized(lhs), fr = normalized(rhs);
    out.left_distance = difference(middle, normalized(left));
    out.right_distance = difference(normalized(right), middle);
    out.left_slope = divide(difference(f0, fl), out.left_distance);
    out.right_slope = divide(difference(fr, f0), out.right_distance);
    out.left_error = multiply(divide(add(magnitude(f0), magnitude(fl)), out.left_distance), kSampleRoundoff);
    out.right_error = multiply(divide(add(magnitude(fr), magnitude(f0)), out.right_distance), kSampleRoundoff);
    const Scaled span = add(out.left_distance, out.right_distance);
    const double left_weight = ratio(out.right_distance, span), right_weight = ratio(out.left_distance, span);
    out.derivative = add(multiply(out.left_slope, left_weight), multiply(out.right_slope, right_weight));
    // The center coefficient vanishes for symmetric nodes. Propagating two
    // independent center uncertainties through the secants would count the
    // same rounding twice and refuse ordinary binary32 calculations.
    const Scaled left_coefficient = divide(normalized(left_weight), out.left_distance);
    const Scaled right_coefficient = divide(normalized(right_weight), out.right_distance);
    out.error = multiply(add(add(product(magnitude(fl), left_coefficient), product(magnitude(fr), right_coefficient)),
                             product(magnitude(f0), magnitude(difference(left_coefficient, right_coefficient)))), kSampleRoundoff);
    out.secant = divide(difference(fr, fl), span);
}

EvalResult measure(Frame& frame, EvalResult (*sample)(CalcReal, void*), void* user,
                   CalcReal center, CalcReal radius, bool (*consume_work)(unsigned), bool& internal_limit) {
    internal_limit = false;
    CalcReal left = 0, right = 0;
    if (!endpoints(center, radius, left, right) || frame.calls >= kDerivativeSampleLimit) {
        internal_limit = true;
        return failed(EvalError::NoConvergence);
    }
    const EvalResult lhs = sample_value(frame, sample, user, left, consume_work);
    if (!lhs.ok) return lhs;
    if (frame.calls >= kDerivativeSampleLimit) { internal_limit = true; return failed(EvalError::NoConvergence); }
    const EvalResult rhs = sample_value(frame, sample, user, right, consume_work);
    if (!rhs.ok) return rhs;
    calculate_stencil(frame, center, left, right, lhs.value, rhs.value);
    return success(0);
}

bool extrapolate(const Stencil& outer, const Stencil& inner, Estimate& result) {
    const double left_ratio = ratio(inner.left_distance, outer.left_distance);
    const double right_ratio = ratio(inner.right_distance, outer.right_distance);
    if (!(left_ratio > 0 && left_ratio < 1 && right_ratio > 0 && right_ratio < 1)) return false;
    const double product = left_ratio * right_ratio;
    result.derivative = multiply(difference(inner.derivative, multiply(outer.derivative, product)), 1 / (1 - product));
    result.error = multiply(add(inner.error, multiply(outer.error, product)), 1 / (1 - product));
    result.error = add(result.error, multiply(magnitude(result.derivative), kArithmeticRoundoff));
    result.left = multiply(difference(inner.left_slope, multiply(outer.left_slope, left_ratio)), 1 / (1 - left_ratio));
    result.right = multiply(difference(inner.right_slope, multiply(outer.right_slope, right_ratio)), 1 / (1 - right_ratio));
    result.side_error = add(multiply(add(inner.left_error, multiply(outer.left_error, left_ratio)), 1 / (1 - left_ratio)),
                            multiply(add(inner.right_error, multiply(outer.right_error, right_ratio)), 1 / (1 - right_ratio)));
    return true;
}

bool sides_agree(const Estimate& estimate) {
    // A tiny but persistent cusp is still a cusp. Apply the consistency
    // check relative to the observed slopes, without the absolute floor
    // used for the derivative's accuracy target.
    const Scaled scale = maximum(magnitude(estimate.derivative), maximum(magnitude(estimate.left), magnitude(estimate.right)));
    const Scaled allowance = add(multiply(scale, 2 * kTolerance), estimate.side_error);
    return less_equal(magnitude(difference(estimate.left, estimate.right)), allowance);
}

bool small_side_gap(const Estimate& estimate) {
    return less_equal(magnitude(difference(estimate.left, estimate.right)),
                      add(multiply(target(estimate.derivative), 2), estimate.side_error));
}

CALC_DERIVATIVE_NOINLINE EvalResult rounded_result(Scaled estimate, Scaled error, bool check_accuracy) {
    const double value = std::ldexp(estimate.fraction, estimate.exponent);
    const CalcReal rounded = CalcReal(value);
    if (!std::isfinite(rounded)) return failed(EvalError::Overflow);
    if (check_accuracy && !less_equal(add(error, magnitude(difference(estimate, normalized(rounded)))), target(estimate)))
        return failed(EvalError::NoConvergence);
    return success(rounded);
}

bool shrink(CalcReal& radius, double factor = .5) {
    const CalcReal next = CalcReal(double(radius) * factor);
    if (!(next > CalcReal(0) && next < radius)) return false;
    radius = next;
    return true;
}

CALC_DERIVATIVE_NOINLINE bool initial_radius(CalcReal center, CalcReal& radius) {
    CalcReal left = 0, right = 0;
    if (endpoints(center, CalcReal(double(radius) / 4), left, right)) return true;
    const CalcReal below = std::nextafter(center, -std::numeric_limits<CalcReal>::infinity());
    const CalcReal above = std::nextafter(center, std::numeric_limits<CalcReal>::infinity());
    if (!std::isfinite(below) || !std::isfinite(above)) return false;
    const double spacing = std::max(double(center) - double(below), double(above) - double(center));
    const CalcReal needed = CalcReal(8 * spacing);
    if (!std::isfinite(needed) || !(needed > CalcReal(0))) return false;
    radius = std::max(radius, needed);
    return endpoints(center, radius, left, right);
}

enum class Next { Refine, Grow, CrossCheck, Failed };

// Keep post-sample arithmetic outside callback-bearing frames: nested
// derivative/integral evaluation must not retain these temporaries.
CALC_DERIVATIVE_NOINLINE Next assess(Frame& frame, CalcReal& radius, bool adaptive) {
    Estimate estimate{};
    if (!extrapolate(frame.previous, frame.current, estimate)) return Next::Failed;
    ++frame.refinements;
    const Scaled change = frame.refinements == 1 ? magnitude(difference(estimate.derivative, frame.current.derivative)) :
                                                 magnitude(difference(estimate.derivative, frame.previous_estimate));
    const Scaled side_average = multiply(add(estimate.left, estimate.right), .5);
    const Scaled truncation = maximum(change, magnitude(difference(estimate.derivative, side_average)));
    if (adaptive && !frame.best_valid && !less_equal(estimate.error, target(estimate.derivative)) &&
        less_equal(multiply(truncation, 4), estimate.error)) {
        // A shrinking stencil can make cancellation worse. Grow only when
        // measured roundoff dominates the observed truncation.
        const double factor = std::max(4.0, std::min(16.0, 2 * ratio(estimate.error, target(estimate.derivative))));
        const CalcReal larger = CalcReal(std::max(double(radius) * factor, 2 * double(frame.largest_radius)));
        if (!std::isfinite(larger) || !(larger > radius)) return Next::Failed;
        radius = larger;
        frame.best_valid = false;
        frame.refinements = 0;
        frame.previous_side_gap = {};
        return Next::Grow;
    }
    estimate.error = add(estimate.error, truncation);
    frame.previous_estimate = estimate.derivative;
    const Scaled side_gap = magnitude(difference(estimate.left, estimate.right));
    // Smooth zero derivatives can have opposite, shrinking higher-order
    // side estimates (x^4 is an example). Accept a small decaying gap, while
    // a persistent scaled cusp must satisfy the relative check above.
    const bool decaying = frame.previous_side_gap.fraction != 0 &&
        less_equal(side_gap, multiply(frame.previous_side_gap, .75)) && small_side_gap(estimate);
    const bool coherent = sides_agree(estimate) || decaying;
    frame.previous_side_gap = side_gap;
    if (frame.best_valid && !less_equal(magnitude(difference(estimate.derivative, frame.best)),
                                      add(add(estimate.error, frame.best_error), target(frame.best)))) frame.best_valid = false;
    if (coherent && less_equal(estimate.error, target(estimate.derivative)) &&
        (!frame.best_valid || less_equal(estimate.error, frame.best_error))) {
        frame.best = estimate.derivative;
        frame.best_error = estimate.error;
        frame.best_outer = frame.previous;
        frame.best_radius = frame.previous_radius;
        frame.best_valid = true;
        frame.best_sides_decay = decaying;
    }
    frame.previous = frame.current;
    frame.previous_radius = radius;
    return frame.refinements >= 2 && coherent && frame.best_valid ? Next::CrossCheck : Next::Refine;
}

CALC_DERIVATIVE_NOINLINE bool cross_check(Frame& frame, CalcReal off_radius) {
    Estimate cross{};
    if (!extrapolate(frame.best_outer, frame.current, cross)) return false;
    const Scaled gap = magnitude(difference(cross.derivative, frame.best));
    const Scaled checked_error = add(maximum(cross.error, frame.best_error), gap);
    if ((sides_agree(cross) || (frame.best_sides_decay && small_side_gap(cross))) &&
        less_equal(checked_error, target(frame.best))) {
        frame.best_error = checked_error;
        return true;
    }
    frame.previous = frame.current;
    frame.previous_radius = off_radius;
    frame.previous_estimate = cross.derivative;
    frame.best_valid = false;
    return false;
}

}  // namespace

EvalResult differentiate_finite(EvalResult (*sample)(CalcReal, void*), void* user,
                                CalcReal point, CalcReal step, DerivativeMode mode,
                                bool (*consume_work)(unsigned)) {
    if (sample == nullptr || !std::isfinite(point) || !std::isfinite(step) || !(step > CalcReal(0)) ||
        (mode != DerivativeMode::Adaptive && mode != DerivativeMode::FixedStep)) return failed(EvalError::Domain);
    const Lease lease;
    if (lease.frame == nullptr) return failed(EvalError::NoConvergence);
    Frame& frame = *lease.frame;
    const EvalResult center = sample_value(frame, sample, user, point, consume_work);
    if (!center.ok) return center;
    frame.center_value = center.value;
    CalcReal radius = step;
    const bool adaptive = mode == DerivativeMode::Adaptive;
    if (adaptive && !initial_radius(point, radius)) return failed(EvalError::NoConvergence);
    EvalResult last_soft = failed(EvalError::NoConvergence);
    bool established = false, initialized = false;
    while (frame.calls < kDerivativeSampleLimit) {
        if (consume_work != nullptr && !consume_work(16)) return failed(EvalError::WorkLimit);
        bool internal_limit = false;
        const EvalResult measured = measure(frame, sample, user, point, radius, consume_work, internal_limit);
        if (!measured.ok) {
            if (!adaptive && !established) return measured;
            if (!soft_error(measured.error)) return internal_limit && !established ? last_soft : measured;
            last_soft = measured;
            if (!shrink(radius)) break;
            continue;
        }
        frame.largest_radius = std::max(frame.largest_radius, radius);
        if (!initialized) {
            initialized = true;
            established = true;
            frame.fixed = frame.current.secant;
            frame.previous = frame.current;
            frame.previous_radius = radius;
            if (!shrink(radius)) break;
            continue;
        }
        const Next next = assess(frame, radius, adaptive);
        if (next == Next::Failed) return failed(EvalError::NoConvergence);
        if (next == Next::Grow) { initialized = false; continue; }
        if (next == Next::CrossCheck) {
            // Check the best estimate at a distinct non-dyadic radius in its
            // own stencil. Always making this probe finer than the latest
            // refinement needlessly worsens binary32 cancellation.
            CalcReal off_radius = frame.best_radius;
            if (!shrink(off_radius, kOffGrid)) break;
            const EvalResult off = measure(frame, sample, user, point, off_radius, consume_work, internal_limit);
            if (!off.ok) {
                if (!soft_error(off.error)) return off;
                last_soft = off;
            } else {
                if (cross_check(frame, off_radius))
                    return rounded_result(adaptive ? frame.best : frame.fixed, frame.best_error, adaptive);
            }
            radius = off_radius;
        }
        if (!shrink(radius)) break;
    }
    return established ? failed(EvalError::NoConvergence) : last_soft;
}

}  // namespace calc

#undef CALC_DERIVATIVE_NOINLINE
