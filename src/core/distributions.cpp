#include "calc/distributions.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace calc {
namespace {

// Work in binary64 also in the float build. Subtracting logarithms of gamma
// functions directly in binary32 loses useful probability digits at modest
// counts. Inputs and final outputs still follow the CalcReal contract.
constexpr double kLogTwo = 0.693147180559945309417232121458176568;
constexpr double kLogTwoPi = 1.83787706640934548356065947281123528;
constexpr double kSqrtTwo = 1.41421356237309504880168872420969808;
constexpr double kEpsilon = std::numeric_limits<double>::epsilon();
constexpr double kNegativeInfinity = -std::numeric_limits<double>::infinity();
// In this range relative omitted small-shape terms are O(shape*log-scale),
// below binary64 rounding across its finite exponent range. These limits also
// avoid forming df/2 when df is the smallest positive subnormal.
constexpr double kTinyShape = kEpsilon / 8192;

struct Work {
    bool (*consume)(unsigned);
    EvalError error = EvalError::None;
    bool step(unsigned count = 1) {
        if (error != EvalError::None) return false;
        if (consume != nullptr && !consume(count)) {
            error = EvalError::WorkLimit;
            return false;
        }
        return true;
    }
    double failed(EvalError reason = EvalError::NoConvergence) {
        if (error == EvalError::None) error = reason;
        return 0;
    }
};

struct Tails {
    double lower_log;
    double upper_log;
};

double log_complement(double log_probability) {
    if (log_probability == kNegativeInfinity) return 0;
    if (log_probability >= 0) return kNegativeInfinity;
    return log_probability < -kLogTwo ? std::log1p(-std::exp(log_probability))
                                     : std::log(-std::expm1(log_probability));
}

Tails tails_from_log(double log_probability, bool lower) {
    log_probability = std::min(0.0, log_probability);
    const double complement = log_complement(log_probability);
    return lower ? Tails{log_probability, complement} : Tails{complement, log_probability};
}

double log_difference(double larger_log, double smaller_log) {
    if (smaller_log == kNegativeInfinity) return larger_log;
    if (larger_log <= smaller_log) return kNegativeInfinity;
    return larger_log + std::log(-std::expm1(smaller_log - larger_log));
}

// log(1+x)-x without discarding its quadratic leading term. The ordinary
// expression is accurate away from zero; the short series handles the rest.
double log1p_minus_x(double x) {
    if (std::fabs(x) >= 0.125) return std::log1p(x) - x;
    double term = -x * x / 2;
    double sum = term;
    for (int n = 3; n <= 32; ++n) {
        term *= -x * static_cast<double>(n - 1) / static_cast<double>(n);
        sum += term;
        if (std::fabs(term) <= kEpsilon * std::fabs(sum)) break;
    }
    return sum;
}

// Stirling's correction, through B16, after shifting arguments to at least8.
// NIST DLMF5.11.1. The first omitted term is below binary64 rounding there.
double stirling_correction(double x) {
    const double inverse = 1 / x;
    const double square = inverse * inverse;
    return inverse * (1.0 / 12 + square * (-1.0 / 360 + square * (1.0 / 1260 +
           square * (-1.0 / 1680 + square * (1.0 / 1188 + square * (-691.0 / 360360 +
           square * (1.0 / 156 + square * (-3617.0 / 122400))))))));
}

double log_sum(double a, double b) {
    if (a < b) std::swap(a, b);
    return std::log(a) + std::log1p(b / a);
}

double log_beta(double a, double b) {
    double correction = 0;
    // B(a,b)=(a+b)/a B(a+1,b); at most16 fixed recurrence steps.
    while (a < 8) { correction += log_sum(a, b) - std::log(a); a += 1; }
    while (b < 8) { correction += log_sum(a, b) - std::log(b); b += 1; }
    const double total_log = log_sum(a, b);
    const double a_ratio_log = a >= b ? -std::log1p(b / a) : std::log(a) - total_log;
    const double b_ratio_log = b >= a ? -std::log1p(a / b) : std::log(b) - total_log;
    const double total = a + b;
    return correction + (a - 0.5) * a_ratio_log + (b - 0.5) * b_ratio_log -
           0.5 * total_log + 0.5 * kLogTwoPi + stirling_correction(a) +
           stirling_correction(b) - (std::isfinite(total) ? stirling_correction(total) : 0);
}

// log(Gamma(base+increment)/Gamma(base)) for a positive increment below1/2.
// Keep the increment explicit even when base+increment rounds back to base.
// Subtracting two lgamma results would erase the small-shape normalization.
double gamma_increment_log(double base, double increment) {
    double recurrence = 0;
    while (base < 8) {
        const double ratio = increment / base;
        recurrence -= std::isfinite(ratio) ? std::log1p(ratio) : log_sum(base, increment) - std::log(base);
        base += 1;
    }
    const double ratio = increment / base, log_ratio = std::log1p(ratio);
    constexpr double coefficients[] = {
        1.0 / 12, -1.0 / 360, 1.0 / 1260, -1.0 / 1680,
        1.0 / 1188, -691.0 / 360360, 1.0 / 156, -3617.0 / 122400
    };
    const double inverse = 1 / base, square = inverse * inverse;
    double correction = 0, power = inverse;
    for (int i = 0; i < 8; ++i) {
        correction += coefficients[i] * power * std::expm1(-(2 * i + 1) * log_ratio);
        power *= square;
    }
    return recurrence + increment * std::log(base) + base * log1p_minus_x(ratio) +
           (increment - 0.5) * log_ratio + correction;
}

struct BetaPoint {
    double x, y, log_x, log_y;
    double mean_logit_distance = std::numeric_limits<double>::quiet_NaN();
};

BetaPoint beta_probability(double x) {
    return {x, 1 - x, x == 0 ? kNegativeInfinity : std::log(x),
            x == 1 ? kNegativeInfinity : std::log1p(-x)};
}

BetaPoint beta_logit(double log_ratio) {
    const double small_log = -std::log1p(std::exp(-std::fabs(log_ratio)));
    const double large_log = small_log - std::fabs(log_ratio);
    if (log_ratio >= 0) return {std::exp(small_log), std::exp(large_log), small_log, large_log};
    return {std::exp(large_log), std::exp(small_log), large_log, small_log};
}

BetaPoint f_beta_point(double log_x, double p, double q) {
    const double ratio = p / q;
    const double log_ratio = ratio > 0 && std::isfinite(ratio) ? std::log(ratio) : std::log(p) - std::log(q);
    BetaPoint point = beta_logit(log_ratio + log_x);
    // For F the beta-point logit minus its shape-mean logit is exactly log(x).
    // Retain it separately: adding it to log(df1/df2), or rounding the beta
    // coordinate near1/2, can erase an observable large-df deviation.
    point.mean_logit_distance = log_x;
    return point;
}

double beta_front_log(double a, double b, const BetaPoint& point) {
    if (a >= 8 && b >= 8) {
        // Expand around the mean. The two linear terms cancel algebraically;
        // summing their quadratic remainders avoids O(a+b) cancellation.
        const double r = a <= b ? (a / b) / (1 + a / b) : 1 / (1 + b / a);
        const double s = b <= a ? (b / a) / (1 + b / a) : 1 / (1 + a / b);
        double delta = r <= s ? point.x - r : s - point.y;
        if (std::isfinite(point.mean_logit_distance) && std::fabs(point.mean_logit_distance) < 0.5) {
            const double change = std::expm1(point.mean_logit_distance);
            delta = r * s * change / (1 + r * change);
        }
        const double u = delta / r, v = -delta / s;
        if (std::fabs(u) < 0.5 && std::fabs(v) < 0.5) {
            const double total = a + b;
            return a * log1p_minus_x(u) + b * log1p_minus_x(v) +
                0.5 * (std::log(a) + std::log(b) - log_sum(a, b) - kLogTwoPi) -
                stirling_correction(a) - stirling_correction(b) +
                (std::isfinite(total) ? stirling_correction(total) : 0);
        }
    }
    return a * point.log_x + b * point.log_y - log_beta(a, b);
}

// NIST DLMF8.17.22-23, evaluated by the modified Lentz recurrence. Keeping
// both x and1-x (and their logarithms) preserves tails lost when1-x rounds1.
Tails beta_tails(double a, double b, BetaPoint point, Work& work) {
    if (!(a > 0) || !(b > 0)) { work.failed(); return {0, 0}; }
    if (point.log_x == kNegativeInfinity) return {kNegativeInfinity, 0};
    if (point.log_y == kNegativeInfinity) return {0, kNegativeInfinity};
    if (a == b && point.x == 0.5 && point.y == 0.5 &&
        (std::isnan(point.mean_logit_distance) || point.mean_logit_distance == 0)) return {-kLogTwo, -kLogTwo};
    const double threshold = (a + 1) / (a + b + 2);
    const bool flip = std::isfinite(a + b + 2) ? point.x > threshold
        : point.x > (a <= b ? (a / b) / (1 + a / b) : 1 / (1 + b / a));
    if (flip) {
        std::swap(a, b); std::swap(point.x, point.y); std::swap(point.log_x, point.log_y);
        point.mean_logit_distance = -point.mean_logit_distance;
    }
    const double b_times_x = point.x > 0 ? b * point.x : std::exp(std::log(b) + point.log_x);
    if (a < 0.5 && point.x <= 0.5 && b_times_x <= 0.5) {
        // DLMF8.17.7 expanded as1+sum rather than summing a leading1. The
        // correction retains its factor a, even far below machine epsilon.
        // Evaluating the corresponding continued fraction and then taking
        // log() would round this tail to1 before forming its complement.
        const double normalizer = gamma_increment_log(1, a) - gamma_increment_log(b, a);
        double term = (a / (a + 1)) * (point.x - b_times_x), correction = term;
        for (unsigned n = 2; n <= kDistributionIterationLimit; ++n) {
            if (!work.step()) return {0, 0};
            term *= ((a + n - 1) / (a + n)) * (point.x - b_times_x / n);
            correction += term;
            if (std::fabs(term) <= kEpsilon * std::fabs(correction) || term == 0) {
                const double logarithm = a * point.log_x - normalizer + std::log1p(correction);
                if (!std::isfinite(logarithm) || logarithm > 0) break;
                return tails_from_log(logarithm, !flip);
            }
        }
        work.failed();
        return {0, 0};
    }
    constexpr double tiny = std::numeric_limits<double>::min() / kEpsilon;
    auto nonzero = [](double value) { return std::fabs(value) < tiny ? std::copysign(tiny, value) : value; };
    double c = 1;
    double d = 1 / nonzero(1 - a * point.x / (a + 1) - b * point.x / (a + 1));
    double fraction = d;
    for (unsigned iteration = 1; iteration <= kDistributionIterationLimit; ++iteration) {
        if (!work.step()) return {0, 0};
        const double m = iteration, twice = 2 * m;
        double coefficient = (m / (a + twice)) * ((b - m) * point.x / (a + twice - 1));
        d = 1 / nonzero(1 + coefficient * d);
        c = nonzero(1 + coefficient / c);
        fraction *= d * c;
        coefficient = -((a + m) / (a + twice)) *
            ((a + m) * point.x / (a + twice + 1) + b * point.x / (a + twice + 1));
        d = 1 / nonzero(1 + coefficient * d);
        c = nonzero(1 + coefficient / c);
        const double change = d * c;
        fraction *= change;
        if (!std::isfinite(fraction) || fraction <= 0) break;
        if (std::fabs(change - 1) <= 4 * kEpsilon) {
            const double logarithm = beta_front_log(a, b, point) + std::log(fraction) - std::log(a);
            if (std::isnan(logarithm) || logarithm == std::numeric_limits<double>::infinity()) break;
            return tails_from_log(logarithm, !flip);
        }
    }
    work.failed();
    return {0, 0};
}

double deviance(double a, double x) {
    const double relative = (x - a) / a;
    if (std::fabs(relative) < 0.5) return -a * log1p_minus_x(relative);
    return a * (std::log(a) - std::log(x)) + x - a;
}

double gamma_front_log(double a, double x, double log_x) {
    if (a >= 8 && x > 0)
        return -deviance(a, x) + 0.5 * (std::log(a) - kLogTwoPi) - stirling_correction(a);
    return a * log_x - x - std::lgamma(a);
}

// Lower incomplete gamma power series and upper continued fraction; NIST
// DLMF8.7.3 and8.9.2. Return the directly evaluated tail in logarithmic form.
Tails gamma_tails(double a, double x, double log_x, Work& work) {
    if (log_x == kNegativeInfinity) return {kNegativeInfinity, 0};
    if (std::isinf(x)) return {0, kNegativeInfinity};
    const double front = gamma_front_log(a, x, log_x);
    if (x < a + 1) {
        double term = 1 / a, sum = term;
        for (unsigned n = 1; n <= kDistributionIterationLimit; ++n) {
            if (!work.step()) return {0, 0};
            term *= x / (a + n);
            sum += term;
            if (std::fabs(term) <= 2 * kEpsilon * std::fabs(sum))
                return tails_from_log(front + std::log(sum), true);
        }
    } else {
        constexpr double tiny = std::numeric_limits<double>::min() / kEpsilon;
        auto nonzero = [](double value) { return std::fabs(value) < tiny ? std::copysign(tiny, value) : value; };
        double denominator = x + 1 - a;
        double c = 1 / tiny, d = 1 / nonzero(denominator), fraction = d;
        for (unsigned n = 1; n <= kDistributionIterationLimit; ++n) {
            if (!work.step()) return {0, 0};
            const double coefficient = -static_cast<double>(n) * (static_cast<double>(n) - a);
            denominator += 2;
            d = 1 / nonzero(denominator + coefficient * d);
            c = nonzero(denominator + coefficient / c);
            const double change = d * c;
            fraction *= change;
            if (!std::isfinite(fraction) || fraction <= 0) break;
            if (std::fabs(change - 1) <= 4 * kEpsilon)
                return tails_from_log(front + std::log(fraction), false);
        }
    }
    work.failed();
    return {0, 0};
}

double normal_tail_log(double z, Work& work) {
    if (std::isinf(z)) return kNegativeInfinity;
    if (z <= 26) return std::log(std::erfc(z / kSqrtTwo)) - kLogTwo;
    // Mills expansion, DLMF7.12.1. Beyond26, terms decrease below rounding
    // well before the asymptotic series turns. This also resolves tails whose
    // probabilities themselves are subnormal or smaller than binary64.
    double term = 1, sum = 1;
    const double inverse_square = (1 / z) * (1 / z);
    for (unsigned n = 1; n <= 64; ++n) {
        if (!work.step()) return 0;
        term *= -(2 * static_cast<double>(n) - 1) * inverse_square;
        sum += term;
        if (std::fabs(term) <= kEpsilon * std::fabs(sum)) break;
    }
    return -0.5 * z * z - 0.5 * kLogTwoPi - std::log(z) + std::log(sum);
}

double standardized(double x, double mean, double sigma) {
    const double difference = x - mean;
    return std::isfinite(difference) ? difference / sigma : x / sigma - mean / sigma;
}

double tiny_student_height(double x, double df) {
    if (x == 0) return 0;
    const double ratio = std::fabs(x) / std::sqrt(df);
    return std::isfinite(ratio) ? std::asinh(ratio) : std::log(std::fabs(x)) - 0.5 * std::log(df) + kLogTwo;
}

double student_coordinate_width(double lower, double upper, double df) {
    if (lower < 0) return tiny_student_height(lower, df) + tiny_student_height(upper, df);
    const double scale = std::sqrt(df);
    const double first_hypot = std::hypot(lower, scale), last_hypot = std::hypot(upper, scale);
    // Rationalize the difference of the two square roots before log1p.
    // Subtracting separately rounded asinh values loses a one-ULP x interval
    // even at ordinary arguments. Ratios keep the square-root sums finite.
    const double root_ratio = (upper / last_hypot + lower / last_hypot) /
                              (1 + first_hypot / last_hypot);
    const double relative = ((upper - lower) / first_hypot) *
                            ((1 + root_ratio) / (1 + lower / first_hypot));
    return std::isfinite(relative) ? std::log1p(relative)
        : tiny_student_height(upper, df) - tiny_student_height(lower, df);
}

double tiny_student_interval(double lower, double upper, double df) {
    if (upper <= 0) { const double swap = lower; lower = -upper; upper = -swap; }
    return (df * student_coordinate_width(lower, upper, df)) / 2;
}

double log_cosh(double value) {
    value = std::fabs(value);
    return value + std::log1p(std::exp(-2 * value)) - kLogTwo;
}

// x=sqrt(df)*sinh(u) removes the narrow peak when df is small. The mass is
// integral cosh(u)^(-df)du / B(df/2,1/2). Sixteen-point Gauss-Legendre panels
// of width at most1 cover the finite u range (less than2165 in binary64).
// Unlike subtraction of two approximately1/2 CDFs, this evaluates the small
// central mass itself. Every panel charges the common work allowance.
double small_student_interval(double lower, double upper, double df, Work& work) {
    if (upper <= 0) { const double old = lower; lower = -upper; upper = -old; }
    const double first = std::copysign(tiny_student_height(lower, df), lower);
    const double width = student_coordinate_width(lower, upper, df);
    if (width == 0) return 0;
    const unsigned panels = static_cast<unsigned>(std::ceil(width));
    if (panels == 0 || panels > kDistributionIterationLimit) return work.failed();
    constexpr double nodes[] = {
        0.095012509837637440185, 0.28160355077925891323, 0.45801677765722738634, 0.61787624440264374845,
        0.75540440835500303390, 0.86563120238783174388, 0.94457502307323257608, 0.98940093499164993260
    };
    constexpr double weights[] = {
        0.18945061045506849629, 0.18260341504492358887, 0.16915651939500253819, 0.14959598881657673208,
        0.12462897125553387205, 0.095158511682492784810, 0.062253523938647892863, 0.027152459411754094852
    };
    const double step = width / panels;
    const double last = first + width;
    const double closest = first <= 0 && last >= 0 ? 0 : std::min(std::fabs(first), std::fabs(last));
    const double base = log_cosh(closest);
    double total = 0, compensation = 0;
    for (unsigned panel = 0; panel < panels; ++panel) {
        if (!work.step(16)) return 0;
        const double middle = first + (static_cast<double>(panel) + 0.5) * step;
        double sum = 0;
        for (int i = 0; i < 8; ++i) {
            const double offset = step * (nodes[i] / 2);
            sum += weights[i] * (std::exp(-df * (log_cosh(middle - offset) - base)) +
                                 std::exp(-df * (log_cosh(middle + offset) - base)));
        }
        const double corrected = sum - compensation;
        const double next = total + corrected;
        compensation = (next - total) - corrected;
        total = next;
    }
    return std::min(1.0, std::exp(std::log(step) - kLogTwo + std::log(total) -
                                log_beta(df / 2, 0.5) - df * base));
}

double normal_interval(double a, double b, double width, Work& work) {
    if (width == 0) return 0;
    const double middle = a + width / 2;
    if (std::isfinite(width) && width <= 0.1 && width * (1 + std::fabs(middle)) <= 0.1) {
        // Eight-point Gauss-Legendre on a narrow interval. Factoring out the
        // midpoint density preserves extremely small widths without CDF
        // subtraction or premature multiplication underflow.
        constexpr double nodes[] = {0.183434642495649805, 0.525532409916328986,
                                     0.796666477413626740, 0.960289856497536232};
        constexpr double weights[] = {0.362683783378361983, 0.313706645877887287,
                                       0.222381034453374471, 0.101228536290376259};
        if (!work.step(8)) return 0;
        double sum = 0;
        for (int i = 0; i < 4; ++i) {
            const double offset = width * (nodes[i] / 2);
            sum += weights[i] * (std::exp(-middle * offset - 0.5 * offset * offset) +
                                 std::exp(middle * offset - 0.5 * offset * offset));
        }
        return std::exp(std::log(width) - 0.5 * middle * middle - 0.5 * kLogTwoPi + std::log(sum / 2));
    }
    if (a >= 0) return std::exp(log_difference(normal_tail_log(a, work), normal_tail_log(b, work)));
    if (b <= 0) return std::exp(log_difference(normal_tail_log(-b, work), normal_tail_log(-a, work)));
    return -std::expm1(normal_tail_log(-a, work)) - std::exp(normal_tail_log(b, work));
}

double inverse_normal(double probability, Work& work) {
    if (probability == 0.5) return 0;
    const bool negative = probability < 0.5;
    const double tail = negative ? probability : 1 - probability;
    const bool central = tail >= 0.25;
    const double target = central ? 0.5 - tail : std::log(tail);
    double lower = 0, upper = central ? 4 * target : std::sqrt(-2 * target) + 1;
    for (int iteration = 0; iteration < 80; ++iteration) {
        if (!work.step()) return 0;
        const double middle = lower + (upper - lower) / 2;
        if (middle == lower || middle == upper) return negative ? -middle : middle;
        const double value = central ? 0.5 * std::erf(middle / kSqrtTwo) : normal_tail_log(middle, work);
        if (central ? value < target : value > target) lower = middle;
        else upper = middle;
    }
    return work.failed();
}

Tails student_tails_log_x(double log_x, double df, Work& work) {
    const BetaPoint point = beta_logit(std::log(df) - 2 * log_x);
    const Tails beta = beta_tails(df / 2, 0.5, point, work);
    return tails_from_log(beta.lower_log - kLogTwo, false);
}

Tails continuous_tails(Distribution function, double x, double p, double q, Work& work) {
    if (function == Distribution::TCdf) {
        if (x == 0) return {-kLogTwo, -kLogTwo};
        Tails result = student_tails_log_x(std::log(std::fabs(x)), p, work);
        if (x < 0) std::swap(result.lower_log, result.upper_log);
        return result;
    }
    if (x <= 0) return {kNegativeInfinity, 0};
    if (function == Distribution::ChiSquareCdf)
        return gamma_tails(p / 2, x / 2, std::log(x) - kLogTwo, work);
    return beta_tails(p / 2, q / 2, f_beta_point(std::log(x), p, q), work);
}

double density_log(Distribution function, double x, double p, double q) {
    if (function == Distribution::TPdf || function == Distribution::TCdf) {
        const double ratio = std::fabs(x) / std::sqrt(p);
        const double log_term = ratio <= 1 ? std::log1p(ratio * ratio)
            : 2 * (std::isfinite(ratio) ? std::log(ratio) : std::log(std::fabs(x)) - 0.5 * std::log(p)) +
              std::log1p((1 / ratio) * (1 / ratio));
        if (p < kTinyShape) return 0.5 * std::log(p) - kLogTwo - 0.5 * log_term;
        return -log_beta(p / 2, 0.5) - 0.5 * std::log(p) - (p / 2 + 0.5) * log_term;
    }
    if (x < 0) return kNegativeInfinity;
    if (x == 0) {
        if (p < 2) return std::numeric_limits<double>::infinity();
        if (p > 2) return kNegativeInfinity;
        return function == Distribution::ChiSquarePdf || function == Distribution::ChiSquareCdf ? -kLogTwo : 0;
    }
    if (function == Distribution::ChiSquarePdf || function == Distribution::ChiSquareCdf) {
        if (p < kTinyShape) {
            const double ratio = p / x;
            const double logarithm = ratio > 0 && std::isfinite(ratio) ? std::log(ratio) : std::log(p) - std::log(x);
            return logarithm - kLogTwo - x / 2;
        }
        return gamma_front_log(p / 2, x / 2, std::log(x) - kLogTwo) - std::log(x);
    }
    if (p < kTinyShape && q < kTinyShape)
        return std::log(p) + std::log(q) - log_sum(p, q) - kLogTwo - std::log(x);
    return beta_front_log(p / 2, q / 2, f_beta_point(std::log(x), p, q)) - std::log(x);
}

template <typename LogDensity>
double integrate_log_coordinate(double first, double width, double base, LogDensity density, Work& work) {
    if (width == 0) return 0;
    const unsigned panels = static_cast<unsigned>(std::ceil(width));
    if (panels == 0 || panels > kDistributionIterationLimit || !std::isfinite(base)) return work.failed();
    constexpr double nodes[] = {
        0.095012509837637440185, 0.28160355077925891323, 0.45801677765722738634, 0.61787624440264374845,
        0.75540440835500303390, 0.86563120238783174388, 0.94457502307323257608, 0.98940093499164993260
    };
    constexpr double weights[] = {
        0.18945061045506849629, 0.18260341504492358887, 0.16915651939500253819, 0.14959598881657673208,
        0.12462897125553387205, 0.095158511682492784810, 0.062253523938647892863, 0.027152459411754094852
    };
    auto quadrature = [&](double first_node, double span) {
        if (!work.step(16)) return 0.0;
        const double middle = first_node + span / 2;
        double sum = 0;
        for (int i = 0; i < 8; ++i) {
            const double offset = span * (nodes[i] / 2);
            sum += weights[i] * (std::exp(density(middle - offset) - base) +
                                 std::exp(density(middle + offset) - base));
        }
        return (span / 2) * sum;
    };
    struct Panel { double first, width, estimate; unsigned depth; };
    Panel pending[26]{};
    int count = 1;
    pending[0] = {first, width, quadrature(first, width), 0};
    double total = 0, compensation = 0;
    unsigned iterations = 0;
    while (count != 0) {
        if (++iterations > kDistributionIterationLimit || work.error != EvalError::None) return work.failed();
        const Panel panel = pending[--count];
        const double half = panel.width / 2;
        const double middle = panel.first + half;
        const double left = quadrature(panel.first, half), right = quadrature(middle, half);
        const double refined = left + right;
        // A rapidly decaying endpoint tail can be missed by every interior
        // node of both coarse rules. Its representable endpoint bound forces
        // subdivision instead of accepting two coincident zero estimates.
        const bool missed_endpoint = refined == 0 &&
            std::exp(std::log(panel.width) + std::max(density(panel.first), density(panel.first + panel.width))) > 0;
        if (!missed_endpoint && std::fabs(refined - panel.estimate) <= 2e-13 * std::fabs(refined)) {
            const double corrected = refined - compensation;
            const double next = total + corrected;
            compensation = (next - total) - corrected;
            total = next;
        } else {
            if (panel.depth >= 24 || count + 2 > 26 || half == 0) return work.failed();
            pending[count++] = {middle, half, right, panel.depth + 1};
            pending[count++] = {panel.first, half, left, panel.depth + 1};
        }
    }
    return std::min(1.0, std::exp(std::log(total) + base));
}

double continuous_interval(Distribution function, double lower, double upper, double p, double q, Work& work) {
    if (lower == upper) return 0;
    if (function != Distribution::TCdf) {
        if (upper <= 0) return 0;
        lower = std::max(0.0, lower);
    }
    if (function == Distribution::TCdf && p < kTinyShape)
        return tiny_student_interval(lower, upper, p);
    if (function == Distribution::TCdf && p <= 0.5)
        return small_student_interval(lower, upper, p, work);
    if (function == Distribution::ChiSquareCdf && p < kTinyShape && lower == 0) return 1;
    if (function == Distribution::FCdf && p < kTinyShape && q < kTinyShape) {
        if (lower == 0) return q <= p ? (q / p) / (1 + q / p) : 1 / (1 + p / q);
        const double ratio = (upper - lower) / lower;
        const double interval_log = std::isfinite(ratio) ? std::log1p(ratio) : std::log(upper) - std::log(lower);
        return std::exp(std::log(p) + std::log(q) - log_sum(p, q) - kLogTwo + std::log(interval_log));
    }
    if (function == Distribution::FCdf && (p / 2 == 0 || q / 2 == 0)) return work.failed();
    if (lower > 0 && (function == Distribution::ChiSquareCdf || function == Distribution::FCdf)) {
        const double first = std::log(lower);
        const double ratio = (upper - lower) / lower;
        const double log_width = std::isfinite(ratio) ? std::log1p(ratio) : std::log(upper) - first;
        auto density = [&](double offset) {
            const double log_x = first + offset;
            if (function == Distribution::FCdf) return beta_front_log(p / 2, q / 2, f_beta_point(log_x, p, q));
            if (p >= 16) {
                // Preserve the displacement from the mean before forming
                // log(x). At huge df a single x ULP spans an observable part
                // of the distribution, while exp(log(x)) can move dozens of
                // ULPs. Offsets from the interval start retain that mass.
                const double relative = (lower - p) / p + (lower / p) * std::expm1(offset);
                if (std::fabs(relative) < 0.5)
                    return (p / 2) * log1p_minus_x(relative) +
                        0.5 * (std::log(p / 2) - kLogTwoPi) - stirling_correction(p / 2);
            }
            const double half_x = std::exp(log_x - kLogTwo);
            if (p < kTinyShape) return std::log(p) - kLogTwo - half_x;
            return gamma_front_log(p / 2, half_x, log_x - kLogTwo);
        };
        const double mode = function == Distribution::FCdf ? 1 : p;
        const double mode_ratio = (mode - lower) / lower;
        const double closest = mode <= lower ? 0 : mode >= upper ? log_width
            : std::isfinite(mode_ratio) ? std::log1p(mode_ratio) : std::log(mode) - first;
        const double base = density(closest);
        const bool small_shape = p <= 1 || (function == Distribution::FCdf && q <= 1);
        if (small_shape || (log_width <= 1 && base - density(0) <= 4 &&
                             base - density(log_width) <= 4))
            return integrate_log_coordinate(0, log_width, base, density, work);
    }
    const double width = upper - lower;
    const double middle = lower + width / 2;
    if (std::isfinite(width) && width > 0 && std::isfinite(middle)) {
        const double center_log = density_log(function, middle, p, q);
        const double lower_log = density_log(function, lower, p, q);
        const double upper_log = density_log(function, upper, p, q);
        if (std::isfinite(center_log) && std::fabs(lower_log - center_log) < 0.125 &&
            std::fabs(upper_log - center_log) < 0.125) {
            constexpr double nodes[] = {0.183434642495649805, 0.525532409916328986,
                                         0.796666477413626740, 0.960289856497536232};
            constexpr double weights[] = {0.362683783378361983, 0.313706645877887287,
                                           0.222381034453374471, 0.101228536290376259};
            if (!work.step(8)) return 0;
            double sum = 0;
            for (int i = 0; i < 4; ++i) {
                const double offset = width * (nodes[i] / 2);
                sum += weights[i] * (std::exp(density_log(function, middle - offset, p, q) - center_log) +
                                     std::exp(density_log(function, middle + offset, p, q) - center_log));
            }
            return std::exp(std::log(width) + center_log + std::log(sum / 2));
        }
    }
    const Tails a = continuous_tails(function, lower, p, q, work);
    const Tails b = continuous_tails(function, upper, p, q, work);
    if (work.error != EvalError::None) return 0;
    const double result = a.lower_log > -kLogTwo
        ? std::exp(log_difference(a.upper_log, b.upper_log))
        : std::exp(log_difference(b.lower_log, a.lower_log));
    // If a directly representable local mass contradicts equal rounded
    // tails, refuse that cancellation rather than silently succeeding at0.
    if (result == 0 && std::isfinite(width) && width > 0 &&
        static_cast<CalcReal>(std::exp(std::log(width) + density_log(function, middle, p, q))) > 0)
        return work.failed();
    return result;
}

double inverse_t(double probability, double df, Work& work) {
    if (probability == 0.5) return 0;
    // Even the closest representable area to1/2 lies beyond every finite
    // CalcReal quantile when df is this small.
    if (df < kTinyShape) return work.failed(EvalError::Overflow);
    const bool negative = probability < 0.5;
    const double tail = negative ? probability : 1 - probability;
    const bool central = tail >= 0.25;
    const double target = std::log(central ? 0.5 - tail : tail);
    auto metric = [&](double log_x) {
        if (central) {
            const BetaPoint point = beta_logit(2 * log_x - std::log(df));
            return beta_tails(0.5, df / 2, point, work).lower_log - kLogTwo;
        }
        return student_tails_log_x(log_x, df, work).upper_log;
    };
    double lower = std::log(std::numeric_limits<double>::denorm_min());
    double upper = std::log(std::numeric_limits<CalcReal>::max());
    const double edge = metric(upper);
    if (work.error != EvalError::None) return 0;
    if (central ? edge < target : edge > target) return work.failed(EvalError::Overflow);
    for (int iteration = 0; iteration < 80; ++iteration) {
        if (!work.step()) return 0;
        const double middle = lower + (upper - lower) / 2;
        if (middle == lower || middle == upper) {
            const double value = std::exp(middle);
            return negative ? -value : value;
        }
        const double value = metric(middle);
        if (work.error != EvalError::None) return 0;
        if (central ? value < target : value > target) lower = middle;
        else upper = middle;
    }
    const double value = std::exp(lower + (upper - lower) / 2);
    return negative ? -value : value;
}

double binomial_pdf(double n, double p, double k) {
    if (k < 0 || k > n) return 0;
    if (p == 0) return k == 0 ? 1 : 0;
    if (p == 1) return k == n ? 1 : 0;
    if (k == 0) return std::exp(n * std::log1p(-p));
    if (k == n) return std::exp(n * std::log(p));
    const double other = n - k;
    double logarithm;
    if (k >= 8 && other >= 8) {
        logarithm = -deviance(k, n * p) - deviance(other, n * (1 - p)) +
            0.5 * (std::log(n) - std::log(k) - std::log(other) - kLogTwoPi) +
            stirling_correction(n) - stirling_correction(k) - stirling_correction(other);
    } else {
        logarithm = -std::log(n + 1) - log_beta(k + 1, other + 1) +
            k * std::log(p) + other * std::log1p(-p);
    }
    return std::exp(logarithm);
}

Tails binomial_tails(double n, double p, double k, Work& work) {
    if (k < 0) return {kNegativeInfinity, 0};
    if (k >= n || p == 0) return {0, kNegativeInfinity};
    if (p == 1) return {kNegativeInfinity, 0};
    BetaPoint point = beta_probability(p);
    std::swap(point.x, point.y); std::swap(point.log_x, point.log_y);
    return beta_tails(n - k, k + 1, point, work);
}

double binomial_cdf(double n, double p, double k, Work& work) {
    if (k < 0) return 0;
    if (k >= n || p == 0) return 1;
    if (p == 1) return 0;
    if (p == 0.5 && n <= 53) {
        // Every coefficient and cumulative numerator fits exactly here.
        // Preserve dyadic CDF boundaries (for example7/8) so inverse-binomial
        // comparisons do not move a whole count because log/exp rounded it.
        if (!work.step(static_cast<unsigned>(k) + 1)) return 0;
        const unsigned trials = static_cast<unsigned>(n), last = static_cast<unsigned>(k);
        std::uint64_t coefficient = 1, cumulative = 1;
        for (unsigned i = 1; i <= last; ++i) {
            coefficient = coefficient * (trials - i + 1) / i;
            cumulative += coefficient;
        }
        return std::ldexp(static_cast<double>(cumulative), -static_cast<int>(trials));
    }
    return std::exp(binomial_tails(n, p, k, work).lower_log);
}

double inverse_binomial(double area, double n, double p, Work& work) {
    if (area == 0 || p == 0) return 0;
    if (area == 1 || p == 1) return n;
    std::uint64_t lower = 0, upper = static_cast<std::uint64_t>(n);
    while (lower < upper) {
        if (!work.step()) return 0;
        const std::uint64_t middle = lower + (upper - lower) / 2;
        const double probability = binomial_cdf(n, p, static_cast<double>(middle), work);
        if (work.error != EvalError::None) return 0;
        // Compare the same representable scalar returned by binomcdf. No
        // epsilon expands the crossing interval: the very next area value
        // above an exactly representable CDF still advances to the next k.
        const bool enough = static_cast<CalcReal>(probability) >= area;
        if (enough) upper = middle;
        else lower = middle + 1;
    }
    return static_cast<double>(lower);
}

EvalResult failure(EvalError error) { return {false, 0, 0, error, 0}; }

}  // namespace

bool distribution_arity_valid(Distribution function, int arity) {
    switch (function) {
        case Distribution::NormalPdf:
        case Distribution::InvNorm: return arity >= 1 && arity <= 3;
        case Distribution::NormalCdf: return arity >= 2 && arity <= 4;
        case Distribution::TPdf:
        case Distribution::InvT:
        case Distribution::ChiSquarePdf:
        case Distribution::PoissonPdf:
        case Distribution::PoissonCdf:
        case Distribution::GeometricPdf:
        case Distribution::GeometricCdf: return arity == 2;
        case Distribution::TCdf:
        case Distribution::ChiSquareCdf:
        case Distribution::FPdf:
        case Distribution::BinomialPdf:
        case Distribution::BinomialCdf:
        case Distribution::InvBinom: return arity == 3;
        case Distribution::FCdf: return arity == 4;
    }
    return false;
}

EvalResult evaluate_distribution(Distribution function, const CalcReal* arguments,
                                 int arity, bool (*consume_work)(unsigned)) {
    if (!distribution_arity_valid(function, arity) || arguments == nullptr) return failure(EvalError::UnexpectedToken);
    double args[4]{};
    for (int i = 0; i < arity; ++i) {
        args[i] = arguments[i];
        if (!std::isfinite(args[i])) return failure(EvalError::Domain);
    }
    Work work{consume_work};
    if (!work.step(8)) return failure(work.error);
    double value = 0;
    switch (function) {
        case Distribution::NormalPdf:
        case Distribution::NormalCdf:
        case Distribution::InvNorm: {
            const int first_parameter = function == Distribution::NormalCdf ? 2 : 1;
            const double mean = arity > first_parameter ? args[first_parameter] : 0;
            const double sigma = arity > first_parameter + 1 ? args[first_parameter + 1] : 1;
            if (!(sigma > 0)) return failure(EvalError::Domain);
            if (function == Distribution::NormalPdf) {
                const double z = standardized(args[0], mean, sigma);
                value = std::exp(-0.5 * z * z - 0.5 * kLogTwoPi - std::log(sigma));
            } else if (function == Distribution::NormalCdf) {
                if (args[0] > args[1]) return failure(EvalError::Domain);
                const double a = standardized(args[0], mean, sigma), b = standardized(args[1], mean, sigma);
                const double width = standardized(args[1], args[0], sigma);
                value = normal_interval(a, b, width, work);
            } else {
                if (args[0] < 0 || args[0] > 1) return failure(EvalError::Domain);
                if (args[0] == 0 || args[0] == 1) return failure(EvalError::Overflow);
                value = std::fma(sigma, inverse_normal(args[0], work), mean);
            }
            break;
        }
        case Distribution::TPdf:
        case Distribution::ChiSquarePdf:
        case Distribution::FPdf:
            if (!(args[1] > 0) || (function == Distribution::FPdf && !(args[2] > 0))) return failure(EvalError::Domain);
            if (function == Distribution::FPdf && args[0] > 0 &&
                (args[1] / 2 == 0 || args[2] / 2 == 0) && !(args[1] < kTinyShape && args[2] < kTinyShape))
                return failure(EvalError::NoConvergence);
            value = std::exp(density_log(function, args[0], args[1], args[2]));
            break;
        case Distribution::TCdf:
        case Distribution::ChiSquareCdf:
        case Distribution::FCdf:
            if (args[0] > args[1] || !(args[2] > 0) || (function == Distribution::FCdf && !(args[3] > 0)))
                return failure(EvalError::Domain);
            value = continuous_interval(function, args[0], args[1], args[2], args[3], work);
            break;
        case Distribution::InvT:
            if (!(args[1] > 0) || args[0] < 0 || args[0] > 1) return failure(EvalError::Domain);
            if (args[0] == 0 || args[0] == 1) return failure(EvalError::Overflow);
            value = inverse_t(args[0], args[1], work);
            break;
        case Distribution::BinomialPdf:
        case Distribution::BinomialCdf:
        case Distribution::InvBinom: {
            const bool inverse = function == Distribution::InvBinom;
            const double n = args[inverse ? 1 : 0], p = args[inverse ? 2 : 1];
            if (n <= 0 || n != std::floor(n) || p < 0 || p > 1) return failure(EvalError::Domain);
            if (n > static_cast<double>(kDistributionMaxExactCount)) return failure(EvalError::Overflow);
            if (inverse) {
                if (args[0] < 0 || args[0] > 1) return failure(EvalError::Domain);
                value = inverse_binomial(args[0], n, p, work);
                if (static_cast<double>(static_cast<CalcReal>(value)) != value) return failure(EvalError::Overflow);
            } else if (function == Distribution::BinomialPdf) {
                if (args[2] != std::floor(args[2])) return failure(EvalError::Domain);
                value = binomial_pdf(n, p, args[2]);
            } else value = binomial_cdf(n, p, std::floor(args[2]), work);
            break;
        }
        case Distribution::PoissonPdf:
        case Distribution::PoissonCdf: {
            if (!(args[0] > 0)) return failure(EvalError::Domain);
            double count = std::floor(args[1]);
            if (function == Distribution::PoissonPdf && count != args[1]) return failure(EvalError::Domain);
            if (count < 0) { value = 0; break; }
            if (count > static_cast<double>(kDistributionMaxExactCount)) return failure(EvalError::Overflow);
            if (function == Distribution::PoissonPdf)
                value = count == 0 ? std::exp(-args[0]) : std::exp(gamma_front_log(count, args[0], std::log(args[0])) - std::log(count));
            else value = std::exp(gamma_tails(count + 1, args[0], std::log(args[0]), work).upper_log);
            break;
        }
        case Distribution::GeometricPdf:
        case Distribution::GeometricCdf: {
            if (args[0] < 0 || args[0] > 1) return failure(EvalError::Domain);
            const double count = std::floor(args[1]);
            if (function == Distribution::GeometricPdf && count != args[1]) return failure(EvalError::Domain);
            if (count < 1) { value = 0; break; }
            if (args[0] == 0) { value = 0; break; }
            if (args[0] == 1) value = function == Distribution::GeometricCdf || count == 1 ? 1 : 0;
            else if (function == Distribution::GeometricPdf)
                value = std::exp(std::log(args[0]) + (count - 1) * std::log1p(-args[0]));
            else value = -std::expm1(count * std::log1p(-args[0]));
            break;
        }
    }
    if (work.error != EvalError::None) return failure(work.error);
    const CalcReal output = static_cast<CalcReal>(value);
    if (!std::isfinite(output)) return failure(EvalError::Overflow);
    return {true, output, 0, EvalError::None, -1};
}

}  // namespace calc
