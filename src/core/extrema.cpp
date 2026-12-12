#include "calc/extrema.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace calc {
namespace {

// Keep arithmetic temporaries out of the nested callback stack, including
// size-optimized/LTO builds. The search is a clean implementation of the
// Brent parabolic/golden strategy described by Netlib fmm/fmin.f; scaling,
// endpoint treatment, resource caps and observed-convergence checks are local.
#if defined(_MSC_VER)
#define CALC_EXTREMA_NOINLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define CALC_EXTREMA_NOINLINE __attribute__((noinline))
#else
#define CALC_EXTREMA_NOINLINE
#endif

constexpr unsigned kOwners = 12;
constexpr double kGolden = .381966011250105151795413165634;

struct Span { double fraction = 0; int exponent = 0; };
struct Frame {
    CalcReal a = 0, b = 0, fa = 0, fb = 0;
    CalcReal x = 0, w = 0, v = 0, fx = 0, fw = 0, fv = 0;
    CalcReal previous_x = 0, checkpoint_value = 0, previous_checkpoint = 0;
    CalcReal objective_scale = 0;
    Span checkpoint_span{};
    unsigned samples = 0, checkpoints = 0, stable = 0;
    bool active = false;
};
Frame g_frames[kOwners]{};

struct Lease {
    Frame* frame = nullptr;
    Lease() {
        for (auto& candidate : g_frames) if (!candidate.active) {
            candidate = {};
            candidate.active = true;
            frame = &candidate;
            break;
        }
    }
    ~Lease() { if (frame != nullptr) frame->active = false; }
};

EvalResult failure(EvalError error) { return {false, 0, 0, error, 0}; }
EvalResult success(CalcReal x) { return {true, x, 0, EvalError::None, -1}; }
bool better(CalcReal a, CalcReal b, ExtremumMode mode) {
    return mode == ExtremumMode::Minimum ? a < b : a > b;
}

int exponent_of(double a, double b) {
    int exponent = 0;
    std::frexp(std::max(std::fabs(a), std::fabs(b)), &exponent);
    return exponent;
}
Span span(CalcReal a, CalcReal b) {
    const int exponent = exponent_of(a, b);
    int shift = 0;
    const double fraction = std::frexp(std::ldexp(double(b), -exponent) -
                                      std::ldexp(double(a), -exponent), &shift);
    return {fraction, exponent + shift};
}
bool at_most(Span a, Span b) {
    return a.fraction == 0 || (b.fraction != 0 &&
        (a.exponent < b.exponent || (a.exponent == b.exponent && a.fraction <= b.fraction)));
}
Span tolerance_span(CalcReal tolerance) {
    int exponent = 0;
    const double fraction = std::frexp(double(tolerance), &exponent);
    return {fraction, exponent};
}

CalcReal between(CalcReal a, CalcReal b, double weight) {
    const int exponent = exponent_of(a, b);
    const double left = std::ldexp(double(a), -exponent);
    const double right = std::ldexp(double(b), -exponent);
    const double value = std::ldexp((1 - weight) * left + weight * right, exponent);
    // A rounded convex combination at MAX can round outwards. Clamp before
    // narrowing, so a finite interval never manufactures an infinite sample.
    return CalcReal(std::max(double(a), std::min(double(b), value)));
}

EvalResult sampled(Frame& frame, EvalResult (*sample)(CalcReal, void*), void* user,
                   CalcReal x, bool (*consume_work)(unsigned)) {
    if (frame.samples >= kExtremumSampleLimit) return failure(EvalError::NoConvergence);
    if (consume_work != nullptr && !consume_work(1)) return failure(EvalError::WorkLimit);
    ++frame.samples;
    const EvalResult result = sample(x, user);
    if (!result.ok) return result;
    if (result.imag != CalcReal(0)) return failure(EvalError::Domain);
    if (!std::isfinite(result.value)) return failure(EvalError::Overflow);
    frame.objective_scale = std::max(frame.objective_scale, std::fabs(result.value));
    return result;
}

CALC_EXTREMA_NOINLINE CalcReal proposal(const Frame& frame) {
    const int exponent = exponent_of(frame.a, frame.b);
    const double a = std::ldexp(double(frame.a), -exponent);
    const double b = std::ldexp(double(frame.b), -exponent);
    const double x = std::ldexp(double(frame.x), -exponent);
    const double w = std::ldexp(double(frame.w), -exponent);
    const double v = std::ldexp(double(frame.v), -exponent);
    double candidate = x;
    if (frame.x != frame.w && frame.x != frame.v && frame.w != frame.v) {
        const int f_exponent = exponent_of(frame.fx, std::max(std::fabs(frame.fw), std::fabs(frame.fv)));
        const double fx = std::ldexp(double(frame.fx), -f_exponent);
        const double fw = std::ldexp(double(frame.fw), -f_exponent);
        const double fv = std::ldexp(double(frame.fv), -f_exponent);
        const double first = (x - w) * (fx - fv);
        const double second = (x - v) * (fx - fw);
        const double numerator = (x - v) * second - (x - w) * first;
        const double denominator = 2 * (second - first);
        if (denominator != 0) {
            const double displacement = -numerator / denominator;
            const double previous = std::fabs(x - std::ldexp(double(frame.previous_x), -exponent));
            const double proposed = x + displacement;
            if (std::isfinite(proposed) && proposed > a && proposed < b &&
                std::fabs(displacement) < .5 * previous) candidate = proposed;
        }
    }
    CalcReal result = CalcReal(std::ldexp(candidate, exponent));
    if (!(result > frame.a && result < frame.b) || result == frame.x) {
        const CalcReal middle = between(frame.a, frame.b, .5);
        result = frame.x < middle ? between(frame.x, frame.b, kGolden) :
                                   between(frame.a, frame.x, 1 - kGolden);
    }
    if (result == frame.x) {
        const CalcReal middle = between(frame.a, frame.b, .5);
        result = std::nextafter(frame.x, frame.x < middle ? frame.b : frame.a);
        if (!(result > frame.a && result < frame.b))
            result = std::nextafter(frame.x, frame.x < middle ? frame.a : frame.b);
    }
    return result;
}

void update(Frame& frame, CalcReal x, CalcReal value, ExtremumMode mode) {
    frame.previous_x = frame.x;
    if (better(value, frame.fx, mode)) {
        if (x < frame.x) { frame.b = frame.x; frame.fb = frame.fx; }
        else { frame.a = frame.x; frame.fa = frame.fx; }
        frame.v = frame.w; frame.fv = frame.fw;
        frame.w = frame.x; frame.fw = frame.fx;
        frame.x = x; frame.fx = value;
    } else {
        if (x < frame.x) { frame.a = x; frame.fa = value; }
        else { frame.b = x; frame.fb = value; }
        if (frame.w == frame.x || better(value, frame.fw, mode)) {
            frame.v = frame.w; frame.fv = frame.fw;
            frame.w = x; frame.fw = value;
        } else if (frame.v == frame.x || frame.v == frame.w || better(value, frame.fv, mode)) {
            frame.v = x; frame.fv = value;
        }
    }
}

CALC_EXTREMA_NOINLINE void checkpoint(Frame& frame) {
    const Span current = span(frame.a, frame.b);
    Span quarter = frame.checkpoint_span;
    quarter.exponent -= 2;
    if (!at_most(current, quarter)) return;
    if (frame.checkpoints != 0) {
        const int exponent = exponent_of(frame.fx,
            std::max(std::fabs(frame.checkpoint_value), std::fabs(frame.previous_checkpoint)));
        const double now = std::ldexp(double(frame.fx), -exponent);
        const double previous = std::ldexp(double(frame.checkpoint_value), -exponent);
        const double older = std::ldexp(double(frame.previous_checkpoint), -exponent);
        const double allowance = 32 * double(std::numeric_limits<CalcReal>::epsilon()) *
            std::max(std::fabs(now), std::max(std::fabs(previous), std::fabs(older)));
        const double change = std::fabs(now - previous);
        const double prior = std::fabs(previous - older);
        if (change <= .75 * prior + allowance) ++frame.stable;
        else frame.stable = 0;
    }
    frame.previous_checkpoint = frame.checkpoint_value;
    frame.checkpoint_value = frame.fx;
    frame.checkpoint_span = current;
    ++frame.checkpoints;
}

bool negligible_change(CalcReal first, CalcReal second, CalcReal scale, bool roundoff_only = false) {
    const int exponent = exponent_of(scale, 0);
    const double difference = std::fabs(std::ldexp(double(first), -exponent) -
                                        std::ldexp(double(second), -exponent));
    // Local objective variation is a conditioning diagnostic, not the
    // requested position tolerance. A sqrt(epsilon) scale accommodates
    // ordinary cusps and finite-coordinate rounding without granting an
    // enlarged positional bracket.
    const double epsilon = double(std::numeric_limits<CalcReal>::epsilon());
    const double allowance = roundoff_only ? 64 * epsilon : 4 * std::sqrt(epsilon);
    return difference <= allowance * std::ldexp(double(scale), -exponent);
}

}  // namespace

EvalResult extremum_finite(EvalResult (*sample)(CalcReal, void*), void* user,
                          CalcReal lower, CalcReal upper, CalcReal tolerance,
                          ExtremumMode mode, bool (*consume_work)(unsigned)) {
    if (sample == nullptr || !std::isfinite(lower) || !std::isfinite(upper) || !(lower < upper) ||
        !std::isfinite(tolerance) || !(tolerance > 0) ||
        (mode != ExtremumMode::Minimum && mode != ExtremumMode::Maximum)) return failure(EvalError::Domain);
    Lease lease;
    if (lease.frame == nullptr) return failure(EvalError::StackOverflow);
    Frame& frame = *lease.frame;
    frame.a = lower; frame.b = upper;
    EvalResult measured = sampled(frame, sample, user, lower, consume_work);
    if (!measured.ok) return measured;
    frame.fa = measured.value;
    measured = sampled(frame, sample, user, upper, consume_work);
    if (!measured.ok) return measured;
    frame.fb = measured.value;
    if (std::nextafter(lower, upper) == upper)
        return success(better(frame.fb, frame.fa, mode) ? upper : lower);
    frame.x = between(lower, upper, .5);
    measured = sampled(frame, sample, user, frame.x, consume_work);
    if (!measured.ok) return measured;
    frame.fx = measured.value;
    frame.w = lower; frame.fw = frame.fa;
    frame.v = upper; frame.fv = frame.fb;
    const Span target = tolerance_span(tolerance);

    // Original endpoints are part of the closed search interval. Test both
    // a sequence of nearby interior points before accepting a constrained
    // endpoint. A nextafter tie alone is insufficient: at zero, for example,
    // its subnormal displacement can hide a smooth minimum at .01.
    CalcReal boundary = frame.x, boundary_value = frame.fx;
    if (better(frame.fa, boundary_value, mode)) { boundary = lower; boundary_value = frame.fa; }
    if (better(frame.fb, boundary_value, mode)) { boundary = upper; boundary_value = frame.fb; }
    if (boundary == lower || boundary == upper) {
        const CalcReal neighbor = std::nextafter(boundary, boundary == lower ? upper : lower);
        measured = sampled(frame, sample, user, neighbor, consume_work);
        if (!measured.ok) return measured;
        // Strict worsening at the nearest coordinate is actual one-sided
        // evidence. A tie is not: the displacement at zero can be too tiny
        // to change a rounded objective. Ties need the shrinking sequence.
        if (better(boundary_value, measured.value, mode)) return success(boundary);
        if (better(measured.value, boundary_value, mode)) {
            frame.x = neighbor;
            frame.fx = measured.value;
        }
        CalcReal probe = boundary == lower ? between(lower, frame.x, .25) : between(frame.x, upper, .75);
        bool confirmed = false;
        for (unsigned i = 0; i < kExtremumSampleLimit; ++i) {
            if (probe == boundary) probe = std::nextafter(boundary, boundary == lower ? upper : lower);
            measured = sampled(frame, sample, user, probe, consume_work);
            if (!measured.ok) return measured;
            if (better(measured.value, frame.fx, mode)) { frame.x = probe; frame.fx = measured.value; }
            if (better(measured.value, boundary_value, mode)) break;
            if (at_most(span(std::min(boundary, probe), std::max(boundary, probe)), target) ||
                std::nextafter(boundary, probe) == probe) { confirmed = true; break; }
            const CalcReal next = boundary == lower ? between(boundary, probe, .25) : between(probe, boundary, .75);
            if (next == probe) break;
            probe = next;
        }
        if (confirmed) return success(boundary);
    }
    frame.previous_x = frame.x < between(lower, upper, .5) ? upper : lower;
    frame.checkpoint_span = span(lower, upper);
    frame.checkpoint_value = frame.fx;
    frame.previous_checkpoint = frame.fx;
    const bool initially_resolved = at_most(frame.checkpoint_span, target);
    for (unsigned iteration = 0; iteration < kExtremumSampleLimit; ++iteration) {
        if (consume_work != nullptr && !consume_work(1)) return failure(EvalError::WorkLimit);
        checkpoint(frame);
        // A successful parabolic step can collapse several uncertainty
        // decades at once. If its subsequent best value remains stable,
        // count that observation without demanding more unrepresentable
        // quarter-brackets solely to fill the diagnostic history.
        const bool settled = frame.stable >= 2 || (frame.stable >= 1 &&
            negligible_change(frame.fx, frame.checkpoint_value, frame.objective_scale, true) &&
            negligible_change(frame.checkpoint_value, frame.previous_checkpoint, frame.objective_scale, true));
        if (at_most(span(frame.a, frame.b), target) && (settled || initially_resolved)) {
            // Final off-grid probes use available nodes without imposing an
            // undocumented 16-fold finer positional target in binary32.
            CalcReal left = between(frame.a, frame.x, .5);
            CalcReal right = between(frame.x, frame.b, .5);
            CalcReal chosen = frame.x, chosen_value = frame.fx;
            bool improved = false;
            // A single off-grid pair can straddle a nearby pole. Shrink up
            // to eight nested pairs toward the candidate; stop early only
            // once both changes are locally small. These are diagnostics,
            // not a new, tighter positional target.
            for (unsigned level = 0; level < 8; ++level) {
                bool locally_small = true;
                for (unsigned i = 0; i < 2; ++i) {
                    const CalcReal probe = i == 0 ? left : right;
                    if (probe <= frame.a || probe >= frame.b || probe == frame.x) continue;
                    measured = sampled(frame, sample, user, probe, consume_work);
                    if (!measured.ok) return measured;
                    const bool small = negligible_change(frame.fx, measured.value, frame.objective_scale);
                    locally_small &= small;
                    if (better(measured.value, chosen_value, mode)) {
                        if (!small && !initially_resolved) {
                            update(frame, probe, measured.value, mode);
                            improved = true;
                            break;
                        }
                        chosen = probe;
                        chosen_value = measured.value;
                    }
                }
                if (improved || locally_small) break;
                left = between(left, frame.x, .75);
                right = between(frame.x, right, .25);
            }
            if (improved && !initially_resolved) { frame.stable = 0; continue; }
            // A pole may leave one outstanding sample unchanged while its
            // bracket contracts around it. An abrupt objective jump at the
            // neighboring representable coordinates is unresolved, even if
            // earlier best values happened to repeat. This finite diagnostic
            // is not a proof against arbitrary hidden singularities.
            if (!initially_resolved) for (unsigned i = 0; i < 2; ++i) {
                const CalcReal probe = std::nextafter(chosen, i == 0 ? lower : upper);
                if (probe == chosen || probe < lower || probe > upper) continue;
                measured = sampled(frame, sample, user, probe, consume_work);
                if (!measured.ok) return measured;
                if (!negligible_change(chosen_value, measured.value, frame.objective_scale))
                    return failure(EvalError::NoConvergence);
            }
            return success(chosen);
        }
        const CalcReal candidate = proposal(frame);
        if (!(candidate > frame.a && candidate < frame.b) || candidate == frame.x)
            return failure(EvalError::NoConvergence);
        measured = sampled(frame, sample, user, candidate, consume_work);
        if (!measured.ok) return measured;
        update(frame, candidate, measured.value, mode);
    }
    return failure(EvalError::NoConvergence);
}

#undef CALC_EXTREMA_NOINLINE
}  // namespace calc
