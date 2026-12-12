#include "calc/calculator.hpp"
#include "calc/distributions.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>

namespace {
using calc::CalcReal;
using calc::Distribution;
using calc::EvalError;
int checks = 0, failures = 0;
constexpr bool narrow = sizeof(CalcReal) == sizeof(float);
constexpr double tolerance = narrow ? 3e-6 : 3e-12;

void check(bool condition, const char* label) {
    ++checks;
    if (!condition) { ++failures; std::printf("FAIL: %s\n", label); }
}

void matches(const calc::EvalResult& result, double expected, const char* expression, double relative = tolerance) {
    const double rounded = static_cast<CalcReal>(expected);
    const double allowance = relative * std::fabs(rounded) +
        2 * static_cast<double>(std::numeric_limits<CalcReal>::denorm_min());
    const bool good = result.ok && result.imag == 0 && std::fabs(static_cast<double>(result.value) - rounded) <= allowance;
    check(good, expression);
    if (!good) std::printf("  got %.17g (%s), expected %.17g\n", static_cast<double>(result.value),
                           calc::eval_error_text(result.error), rounded);
}

void expected(const char* expression, double value, double relative = tolerance) {
    calc::EvalContext context{};
    calc::eval_context_init(context);
    matches(calc::evaluate_expression(expression, context), value, expression, relative);
    matches(calc::evaluate_expression(expression, context), value, expression, relative);
    calc::CompiledExpression compiled{};
    check(calc::compile_expression(expression, compiled), expression);
    if (compiled.valid) matches(calc::evaluate_compiled_with_x_readonly(compiled, context, 0), value, expression, relative);
    context.degree_mode = true;
    matches(calc::evaluate_expression(expression, context), value, expression, relative);
}

void error(const char* expression, EvalError code, bool syntax = false) {
    calc::EvalContext context{};
    calc::eval_context_init(context);
    context.ans = 71;
    const auto result = calc::evaluate_expression(expression, context);
    check(!result.ok && result.error == code, expression);
    check(context.ans == 71, "distribution error preserves Ans");
    calc::CompiledExpression compiled{};
    const bool valid = calc::compile_expression(expression, compiled);
    check(valid != syntax, expression);
    if (valid) {
        const auto fast = calc::evaluate_compiled_with_x_readonly(compiled, context, 0);
        check(!fast.ok && fast.error == code, expression);
    }
}

calc::EvalResult direct(Distribution function, double a, double b = 0, double c = 0, double d = 0, int count = 2) {
    const CalcReal arguments[] = {static_cast<CalcReal>(a), static_cast<CalcReal>(b), static_cast<CalcReal>(c), static_cast<CalcReal>(d)};
    return calc::evaluate_distribution(function, arguments, count);
}

void fixed_examples() {
    expected("normalpdf(0)", 0.39894228040143267794);
    expected("normalpdf(10,10,2)", 0.19947114020071633897);
    expected("normalpdf(10,10)", 0.39894228040143267794);
    expected("normalcdf(-1,1)", 0.68268949213708589717);
    expected("normalcdf(-2,2)", 0.95449973610364158560);
    expected("normalcdf(8,9)", 6.2198319858658302829e-16);
    expected("normalcdf(-9,-8)", 6.2198319858658302829e-16);
    expected("normalcdf(10,10)", 0);
    expected("normalcdf(-1e30,1e30)", 1);
    expected("invNorm(.5)", 0);
    expected("invNorm(.975)", 1.9599639845400542355, narrow ? 5e-6 : tolerance);
    expected("invNorm(.025,10,2)", 6.0800720309198915290);
    expected("tpdf(0,1)", 0.31830988618379067154);
    expected("tpdf(1,1)", 0.15915494309189533577);
    expected("tcdf(-1,1,1)", 0.5);
    expected("tcdf(0,1,1)", 0.25);
    expected("invT(.975,1)", 12.706204736174704646, narrow ? 5e-6 : tolerance);
    expected("invT(.975,2)", 4.3026527297494638523, narrow ? 5e-6 : tolerance);
    expected("invT(.975,10)", 2.228138851986274748, narrow ? 5e-6 : 2e-10);
    expected("chi2pdf(0,2)", 0.5);
    expected("chipdf(0,3)", 0);
    expected("chi2cdf(0,2,2)", 0.6321205588285576784);
    expected("chicdf(-2,0,2)", 0);
    expected("Fpdf(0,2,4)", 1);
    expected("Fpdf(1,2,2)", 0.25);
    expected("Fcdf(0,1,2,2)", 0.5);
    expected("Fcdf(0,2,2,4)", 0.75);
    expected("binompdf(10,.5,5)", 0.24609375);
    expected("binomcdf(10,.5,5)", 0.623046875);
    expected("binomcdf(10,.5,5.9)", 0.623046875);
    expected("binomcdf(10,.5,-.1)", 0);
    expected("binomcdf(10,.5,99)", 1);
    expected("binompdf(10,0,0)", 1);
    expected("binompdf(10,1,10)", 1);
    expected("binompdf(10,.5,-1)", 0);
    expected("binompdf(10,.5,11)", 0);
    expected("invBinom(.95,30,.5)", 19);
    expected("invBinom(0,10,.5)", 0);
    expected("invBinom(1,10,.5)", 10);
    expected("invBinom(1,10,0)", 0);
    expected("invBinom(.1,10,1)", 10);
    expected("invBinom(.623046875,10,.5)", 5);
    expected("invBinom(.875,3,.5)", 2);
    expected("invBinom(binomcdf(3,.5,2),3,.5)", 2);
    expected("poissonpdf(3,2)", 0.22404180765538774342);
    expected("poissoncdf(3,2)", 0.42319008112684351532);
    expected("poissoncdf(3,2.5)", 0.42319008112684351532);
    expected("poissonpdf(3,-1)", 0);
    expected("poissoncdf(3,-.1)", 0);
    expected("geometpdf(.5,1)", 0.5);
    expected("geometpdf(.5,3)", 0.125);
    expected("geometcdf(.5,3)", 0.875);
    expected("geometcdf(.5,3.9)", 0.875);
    expected("geometcdf(.5,.9)", 0);
    expected("geometpdf(1,1)", 1);
    expected("geometpdf(1,2)", 0);
    expected("geometcdf(1,2)", 1);
    expected("geometpdf(0,1)", 0);
    expected("geometcdf(0,100)", 0);
    expected("normalpdf(real(0+i))", 0.39894228040143267794);
}

void independent_identities() {
    // Closed-form special cases and finite sums are independent of the
    // module's beta/gamma continuations. Use the exact target-rounded inputs.
    for (const double df : {1.0, 2.0}) {
        for (int i = -20; i <= 20; ++i) {
            const double x = i / 4.0;
            const double pdf = df == 1 ? 1 / (3.14159265358979323846 * (1 + x * x))
                : 1 / std::pow(2 + x * x, 1.5);
            matches(direct(Distribution::TPdf, x, df), pdf, "t density closed form");
            const double area = df == 1 ? 0.5 + std::atan(x) / 3.14159265358979323846
                : 0.5 + x / (2 * std::sqrt(x * x + 2));
            matches(direct(Distribution::TCdf, -1e30, x, df, 0, 3), area, "t cumulative closed form");
        }
    }
    for (const double input : {0.1, 1.0, 10.0, 90.0}) {
        const double lower = static_cast<CalcReal>(input);
        const double upper = static_cast<CalcReal>(input + 0.001);
        const double chi = std::exp(-lower / 2) * -std::expm1(-(upper - lower) / 2);
        matches(direct(Distribution::ChiSquareCdf, lower, upper, 2, 0, 3), chi, "chi-square exponential interval");
        const double f = (upper - lower) / ((1 + lower) * (1 + upper));
        matches(direct(Distribution::FCdf, lower, upper, 2, 2, 4), f, "F rational interval");
    }
    for (int n = 1; n <= 25; ++n) {
        double coefficient = 1, cumulative = 0, total = 0;
        for (int k = 0; k <= n; ++k) {
            if (k != 0) coefficient *= static_cast<double>(n - k + 1) / k;
            const double probability = std::ldexp(coefficient, -n);
            cumulative += probability;
            const auto mass = direct(Distribution::BinomialPdf, n, 0.5, k, 0, 3);
            matches(mass, probability, "binomial finite coefficient");
            matches(direct(Distribution::BinomialCdf, n, 0.5, k, 0, 3), cumulative, "binomial finite cumulative sum");
            if (mass.ok) total += mass.value;
        }
        check(std::fabs(total - 1) < (narrow ? 1e-6 : 1e-12), "binomial mass sums to one");
    }
    for (const double mean : {0.125, 1.0, 8.0, 30.0}) {
        double probability = std::exp(-mean), cumulative = 0;
        for (int k = 0; k < 60; ++k) {
            if (k != 0) probability *= mean / k;
            cumulative += probability;
            matches(direct(Distribution::PoissonPdf, mean, k), probability, "Poisson finite recurrence");
            matches(direct(Distribution::PoissonCdf, mean, k), cumulative, "Poisson cumulative recurrence");
        }
    }
}

bool refuse_work(unsigned) { return false; }
unsigned remaining_work = 0;
bool limited_work(unsigned count) {
    if (count > remaining_work) return false;
    remaining_work -= count;
    return true;
}

void domains_and_limits() {
    const char* bad_domain[] = {
        "normalpdf(0,0,0)", "normalcdf(1,0)", "invNorm(-.1)", "invNorm(1.1)",
        "tpdf(1,0)", "tcdf(0,1,-1)", "invT(.5,0)", "chi2pdf(1,-1)",
        "chi2cdf(2,1,1)", "Fpdf(1,0,2)", "Fcdf(0,1,2,0)",
        "binompdf(0,.5,0)", "binomcdf(2.5,.5,1)", "binompdf(5,.5,1.5)",
        "binomcdf(5,1.1,2)", "invBinom(-.1,5,.5)", "poissonpdf(0,0)",
        "poissonpdf(3,1.5)", "geometpdf(-.1,1)", "geometpdf(.5,1.5)", "geometcdf(2,1)",
        "normalpdf(i)", "binomcdf(5,.5,2+i)",
        "normalpdf(1e-13i)",
    };
    for (const char* expression : bad_domain) error(expression, EvalError::Domain);
    for (const char* expression : {"normalpdf()", "normalpdf(1,2,3,4)", "normalcdf(0)",
         "invNorm()", "tpdf(0)", "tcdf(0,1)", "chi2cdf(0,1)", "Fpdf(1,2)",
         "Fcdf(0,1,2)", "binompdf(5,.5)", "binomcdf(5,.5)", "invBinom(.9,5)",
         "poissonpdf(2)", "geometcdf(.5)"}) error(expression, EvalError::UnexpectedToken, true);
    for (const char* expression : {"invNorm(0)", "invNorm(1)", "invT(0,3)", "invT(1,3)",
         "chi2pdf(0,1)", "Fpdf(0,1,3)", "binomcdf(1e20,.5,1)", "poissoncdf(1,1e20)"})
        error(expression, EvalError::Overflow);
    error("chi2cdf(0,1e30,1e30)", EvalError::NoConvergence);
    calc::EvalContext context{};
    calc::eval_context_init(context);
    context.ans = 19;
    const auto nested = calc::evaluate_expression("sum(chi2cdf(0,1e30,1e30),X,1,2)", context);
    check(!nested.ok && nested.error == EvalError::NoConvergence && context.ans == 19,
          "nested numerical function preserves convergence error and Ans");
    const CalcReal arguments[] = {0, 1, 10};
    auto result = calc::evaluate_distribution(Distribution::TCdf, arguments, 3, refuse_work);
    check(!result.ok && result.error == EvalError::WorkLimit, "denied work is explicit");
    remaining_work = 10;
    result = calc::evaluate_distribution(Distribution::TCdf, arguments, 3, limited_work);
    check(!result.ok && result.error == EvalError::WorkLimit, "numerical iterations charge shared work");
    const CalcReal infinite[] = {std::numeric_limits<CalcReal>::infinity()};
    result = calc::evaluate_distribution(Distribution::NormalPdf, infinite, 1);
    check(!result.ok && result.error == EvalError::Domain, "nonfinite public argument rejected");
    result = calc::evaluate_distribution(Distribution::NormalPdf, nullptr, 1);
    check(!result.ok && result.error == EvalError::UnexpectedToken, "null arguments rejected");
}

void extreme_and_compiled() {
    calc::EvalContext context{};
    calc::eval_context_init(context);
    context.variables['X' - 'A'] = 3;
    matches(calc::evaluate_expression("X2", context), 6, "number-bearing name preserves X2 multiplication");
    calc::CompiledExpression compiled{};
    check(calc::compile_expression("normalpdf(X)", compiled) && compiled.real_fast_path, "distribution graph compiles fast");
    for (int i = -10; i <= 10; ++i) {
        const double x = i / 2.0;
        matches(calc::evaluate_compiled_with_x_readonly(compiled, context, static_cast<CalcReal>(x)),
                std::exp(-x * x / 2) / std::sqrt(2 * 3.14159265358979323846), "compiled PDF graph samples");
    }
    const double near_half = static_cast<double>(std::nextafter(CalcReal(0.5), CalcReal(1)));
    const auto near_inverse = direct(Distribution::InvNorm, near_half, 0, 0, 0, 1);
    matches(near_inverse, (near_half - 0.5) * std::sqrt(2 * 3.14159265358979323846), "inverse normal adjacent to half");
    matches(direct(Distribution::InvBinom, std::nextafter(CalcReal(.875), CalcReal(1)), 3, .5, 0, 3),
            3, "inverse binomial one-ULP above exact CDF");
    matches(direct(Distribution::InvBinom, std::nextafter(CalcReal(.875), CalcReal(0)), 3, .5, 0, 3),
            2, "inverse binomial one-ULP below exact CDF");
    const double tiny_df = std::numeric_limits<CalcReal>::denorm_min();
    matches(direct(Distribution::TPdf, 0, tiny_df), 0.5 * std::sqrt(tiny_df), "t PDF at minimum df");
    matches(direct(Distribution::ChiSquarePdf, tiny_df, tiny_df), 0.5, "chi-square PDF at minimum df");
    matches(direct(Distribution::FCdf, 0, 1, tiny_df, tiny_df, 4), 0.5, "F exact symmetry at minimum df");
    matches(direct(Distribution::TCdf, 0, 1, tiny_df, 0, 3), (tiny_df * std::asinh(1 / std::sqrt(tiny_df))) / 2,
            "t central probability at minimum df");
    const double small_df = static_cast<CalcReal>(1e-20);
    matches(direct(Distribution::TCdf, 0, 1, small_df, 0, 3), (small_df * std::asinh(1 / std::sqrt(small_df))) / 2,
            "t central probability at tiny normal df");
    matches(direct(Distribution::FCdf, 1, 10, small_df, small_df, 4), small_df * std::log(10.0) / 4,
            "F tiny-shape interval preserves mass");
    const double adjacent_one = std::nextafter(CalcReal(1), CalcReal(2));
    for (const double df_input : {0.5, 0.1, 1e-12, 1e-20}) {
        const double df = static_cast<CalcReal>(df_input);
        const double density = std::exp(std::lgamma((df + 1) / 2) - std::lgamma(df / 2) -
            0.5 * std::log(df * 3.14159265358979323846) - ((df + 1) / 2) * std::log1p(1 / df));
        matches(direct(Distribution::TCdf, 1, adjacent_one, df, 0, 3), density * (adjacent_one - 1),
                "small-df t one-ULP interval");
        matches(direct(Distribution::TCdf, -adjacent_one, -1, df, 0, 3), density * (adjacent_one - 1),
                "small-df t reflected one-ULP interval");
    }
    for (const double q_input : {1e-3, 1e-8, 1e-12, 1e-20, 1e-30, 1e-100}) {
        const double q = static_cast<CalcReal>(q_input);
        if (q == 0) continue;
        for (const double p : {2.0, 4.0, 6.0}) {
            // Integer numerator shapes have a finite polynomial for the
            // complementary CDF, independent of the general beta series.
            const double b = q / 2, x = p / (p + q);
            double polynomial = p >= 4 ? b * x : 0;
            if (p >= 6) polynomial += b * (b + 1) * x * x / 2;
            const double area = -std::expm1(b * (std::log(q) - std::log(p + q)) + std::log1p(polynomial));
            matches(direct(Distribution::FCdf, 0, 1, p, q, 4), area,
                    "mixed-small F support-boundary probability");
        }
    }
    // Reference checkpoints from an independent180-digit power-series and
    // log-coordinate quadrature oracle, spanning the cancellation continuum.
    if (!narrow) {
        expected("tcdf(0,1,1e-12)", 7.2543288692094033e-12);
        expected("tcdf(0,1,1e-14)", 8.4056214157584253e-14);
        expected("chi2cdf(1,10,1e-14)", 2.7931264959244349e-15);
        expected("Fcdf(1,10,1e-13,1e-13)", 5.756462732484602e-14);
        for (const double lower : {400.0, 1000.0}) {
            const double upper = lower * 2;
            const double area = std::erfc(std::sqrt(lower / 2)) - std::erfc(std::sqrt(upper / 2));
            matches(direct(Distribution::ChiSquareCdf, lower, upper, 1, 0, 3), area,
                    "chi-square wide right-tail interval");
            const auto f_limit = direct(Distribution::FCdf, lower, upper, 1, 1e30, 4);
            if (f_limit.ok) matches(f_limit, area, "F wide right-tail chi-square limit");
            else check(f_limit.error == EvalError::NoConvergence, "F extreme tail explicitly declines convergence");
        }
        for (const double df : {1e-16, 1e-17, 1e-18}) {
            for (const double toward : {0.0, 1.0}) {
                const double area = std::nextafter(0.5, toward), mass = std::fabs(area - 0.5);
                // In the asinh coordinate the omitted log-quantile correction
                // is O(df*u*u), below3e-14 for these adjacent-area inputs.
                const double quantile = std::copysign(std::sqrt(df) * std::sinh(2 * mass / df), area - 0.5);
                matches(direct(Distribution::InvT, area, df), quantile,
                        "small-df inverse t adjacent to half");
            }
        }
    }
    const CalcReal large_df = narrow ? CalcReal(1e12) : CalcReal(1e30);
    CalcReal endpoint = 1;
    CalcReal chi_endpoint = large_df;
    for (int i = 0; i < 8; ++i) {
        endpoint = std::nextafter(endpoint, CalcReal(2));
        const double u = std::log(static_cast<double>(endpoint));
        const double n = large_df;
        // The equal-F log-normal limit has error O(1/n), far below the
        // requested precision here, and resolves each adjacent x value.
        const double pdf = std::sqrt(n) / (2 * std::sqrt(2 * 3.14159265358979323846)) *
            std::exp(-u - n * u * u / 8);
        const double area = 0.5 * std::erf(u * std::sqrt(n) / (2 * std::sqrt(2.0)));
        matches(direct(Distribution::FPdf, endpoint, large_df, large_df, 0, 3), pdf, "large F adjacent density");
        matches(direct(Distribution::FCdf, 1, endpoint, large_df, large_df, 4), area, "large F adjacent interval");
        chi_endpoint = std::nextafter(chi_endpoint, std::numeric_limits<CalcReal>::max());
        const double chi_area = 0.5 * std::erf((static_cast<double>(chi_endpoint) - n) / (2 * std::sqrt(n)));
        matches(direct(Distribution::ChiSquareCdf, large_df, chi_endpoint, large_df, 0, 3), chi_area,
                "large chi-square adjacent interval");
    }
    const double tiny_probability = narrow ? 1e-30 : 1e-300;
    const auto inverse = direct(Distribution::InvNorm, tiny_probability, 0, 0, 0, 1);
    check(inverse.ok && inverse.value < 0, "tiny inverse normal remains finite");
    if (inverse.ok) {
        const auto recovered = direct(Distribution::NormalCdf, -1e30, inverse.value, 0, 0, 2);
        matches(recovered, static_cast<CalcReal>(tiny_probability), "inverse normal tail round trip", narrow ? 5e-5 : 1e-11);
    }
    expected(narrow ? "normalcdf(1e-20,2e-20)" : "normalcdf(1e-200,2e-200)",
             (narrow ? static_cast<double>(CalcReal(2e-20)) - static_cast<double>(CalcReal(1e-20)) : 1e-200) /
                std::sqrt(2 * 3.14159265358979323846));
    if (!narrow) {
        expected("normalcdf(-1e308,1e308,0,1e308)", 0.68268949213708589717);
        expected("tpdf(1e300,1)", 0);
        expected("tcdf(1e300,1e301,1)", 0.9e-300 / 3.14159265358979323846);
        expected("chi2cdf(0,4.9406564584124654e-324,1)", 1.773504888603627e-162, 2e-12);
    }
}
}  // namespace

int main() {
    fixed_examples();
    independent_identities();
    domains_and_limits();
    extreme_and_compiled();
    std::printf("Distributions: %d checks, %d failures (%s)\n", checks, failures, narrow ? "float" : "double");
    return failures ? 1 : 0;
}
