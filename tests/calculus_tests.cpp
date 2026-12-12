#include "calc/calculator.hpp"
#include "calc/integration.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>

namespace {
using calc::CalcReal;
using calc::EvalError;
using calc::EvalResult;
constexpr bool kFloat = sizeof(CalcReal) == sizeof(float);
int checks = 0, failures = 0;

void check(bool condition, const char* label) {
    ++checks;
    if (!condition) { ++failures; std::printf("FAIL: %s\n", label); }
}

bool near(CalcReal actual, CalcReal expected, double relative, double absolute = 0) {
    return std::isfinite(actual) && (actual == expected ||
        std::fabs(double(actual) - double(expected)) <= absolute + relative * std::fabs(double(expected)));
}

void value_is(EvalResult result, CalcReal expected, const char* label, double relative = 2e-6, double absolute = 0) {
    const bool good = result.ok && result.imag == 0 && near(result.value, expected, relative, absolute);
    check(good, label);
    if (!good) std::printf("  got %.17g + %.17gi (%s); expected %.17g\n", double(result.value), double(result.imag),
                          calc::eval_error_text(result.error), double(expected));
}

void value(const char* expression, CalcReal expected, double relative = 2e-6, double absolute = 0) {
    calc::EvalContext context{};
    calc::eval_context_init(context);
    value_is(calc::evaluate_expression(expression, context), expected, expression, relative, absolute);
    value_is(calc::evaluate_expression(expression, context), expected, expression, relative, absolute);
    value_is(calc::evaluate_expression_with_x_readonly(expression, context, 7), expected, expression, relative, absolute);
}

void error(const char* expression, EvalError expected) {
    calc::EvalContext context{};
    calc::eval_context_init(context);
    context.ans = 17;
    context.ans_imag = 3;
    context.variables[0] = 11;
    context.variable_valid[0] = true;
    const auto before = context;
    const auto result = calc::evaluate_expression(expression, context);
    check(!result.ok && result.error == expected, expression);
    if (result.ok || result.error != expected) std::printf("  got %s; expected %s\n",
        calc::eval_error_text(result.error), calc::eval_error_text(expected));
    check(context.ans == before.ans && context.ans_imag == before.ans_imag && context.rng_state == before.rng_state,
          "failed calculus preserves Ans and RNG");
    bool variables_match = true;
    for (int i = 0; i < 26; ++i) variables_match &= context.variables[i] == before.variables[i] &&
        context.variable_imag[i] == before.variable_imag[i] && context.variable_valid[i] == before.variable_valid[i];
    check(variables_match, "failed calculus preserves variables");
    value_is(calc::evaluate_expression("2+3", context), 5, "evaluation recovers after a calculus failure", 0);
}

void analytic() {
    for (int power = 0; power <= 20; ++power) {
        char expression[96]{};
        std::snprintf(expression, sizeof(expression), "fnInt(X^%d,X,0,1)", power);
        value(expression, CalcReal(1) / CalcReal(power + 1));
        std::snprintf(expression, sizeof(expression), "fnInt(X^%d,X,1,0)", power);
        value(expression, -CalcReal(1) / CalcReal(power + 1));
    }
    value("fnInt(1,X,0,1)", 1, 0);
    value("fnInt(0,X,-1,1,1e-30)", 0, 0);
    value("fnInt(3X^2-2X+7,X,-2,3)", 65);
    value("fnInt(sin(X),X,0,pi)", 2);
    value("fnInt(cos(X),X,0,pi/2)", 1);
    value("fnInt(e^X,X,-1,1)", CalcReal(std::exp(1.) - std::exp(-1.)));
    value("fnInt(1/(1+X^2),X,-1,1)", CalcReal(std::acos(-1.) / 2));
    value("fnInt(ln(X),X,1,2)", CalcReal(2 * std::log(2.) - 1));
    value("fnInt(abs(X),X,-1,1)", 1);
    if (!kFloat) value("fnInt(sin(128*pi*X)^2,X,0,1)", CalcReal(.5), 2e-5, 1e-5);
    else {
        calc::EvalContext alias_context{};
        calc::eval_context_init(alias_context);
        const auto result = calc::evaluate_expression("fnInt(sin(128*pi*X)^2,X,0,1)", alias_context);
        check(result.ok ? near(result.value, CalcReal(.5), 2e-5, 1e-5) : result.error == EvalError::NoConvergence,
              "float grid-alias case is accurate or explicitly unresolved");
    }
    value("fnInt(1/(1+1000000X^2),X,-1,1)", CalcReal(2 * std::atan(1000.) / 1000), 2e-5, 1e-7);
    value("fnInt(piecewise(sqrt(-X),X<0,sqrt(X)),X,-1,1)", CalcReal(4) / 3, 2e-5);
    value("fnInt(piecewise(1,X<.3,2),X,0,1)", CalcReal(1.7), 0, 2e-5);
    value("fnInt(fnInt(X+Y,Y,0,1),X,0,1)", 1);
    value("fnInt(sum(X+Y,Y,1,3),X,0,1)", CalcReal(7.5));
    value("sum(fnInt(X^2,X,0,Y),Y,1,3)", 12);
    value(kFloat ? "fnInt(e^X,X,0,1,1e-5)" : "fnInt(e^X,X,0,1,1e-12)", CalcReal(std::exp(1.) - 1), kFloat ? 2e-6 : 2e-13);
    calc::EvalContext context{};
    calc::eval_context_init(context);
    context.variables['X' - 'A'] = 99;
    context.variable_valid['X' - 'A'] = true;
    value_is(calc::evaluate_expression_with_x_readonly("fnInt(X+Y,Y,0,1)", context, 2), CalcReal(2.5),
             "nested integration keeps outer graph X override");
    context.degree_mode = true;
    value_is(calc::evaluate_expression("fnInt(sin(X),X,0,180)", context), CalcReal(360 / std::acos(-1.)),
             "integrands preserve angle mode");
}

void validation_and_errors() {
    for (const char* expression : {"fnInt(1/0,X,2,2)", "fnInt(Z,X,2,2)", "fnInt(1e9999,X,2,2)",
                                   "fnInt(i,X,2,2)", "fnInt(X,X,2,2,1e-30)"}) value(expression, 0, 0);
    for (const char* expression : {"fnInt(X,X,0,1,0)", "fnInt(X,X,0,1,-1)", "fnInt(X,X,2,2,0)",
                                   "fnInt(X,X,0,1,1e-30i)", "fnInt(X+1e-30i,X,0,1)", "fnInt(1,X,1e-30i,1)",
                                   "nDeriv(X+1e-30i,X,1)", "fMin(X+1e-30i,X,0,1)",
                                   "fMax(X+1e-30i,X,0,1)", "sum(X+1e-30i,X,1,2)"}) error(expression, EvalError::Domain);
    for (const char* expression : {"fnInt(1/0,X,0,1)", "fnInt(X,X,0,1,1/0)", "fnInt(X,X,1/0,1)",
                                   "nDeriv(1/0,X,1)", "fMin(1/0,X,0,1)", "fMax(1/0,X,0,1)", "sum(1/0,X,1,2)",
                                   "fnInt(1/X,X,-1,1)", "fnInt(1/(X-.5)^2,X,0,1)"}) error(expression, EvalError::DivideByZero);
    for (const char* expression : {"fnInt(Z,X,0,1)", "fnInt(X,X,Z,1)", "nDeriv(Z,X,1)", "sum(Z,X,1,2)",
                                   "fMin(Z,X,0,1)", "fMax(Z,X,0,1)"}) error(expression, EvalError::UnknownIdentifier);
    for (const char* expression : {"fnInt(1e9999,X,0,1)", "fnInt(X,X,0,1,1e9999)", "nDeriv(1e9999,X,1)",
                                   "sum(1e9999,X,1,2)", "fMin(1e9999,X,0,1)", "fMax(1e9999,X,0,1)"}) error(expression, EvalError::Overflow);
    for (const char* expression : {"fnInt()", "fnInt(X,X,0)", "fnInt(X,X,0,1,1,2)", "fnInt(X,2,0,1)",
                                   "fnInt(1+,X,2,2)", "fnInt(sin(),X,2,2)", "fnInt(piecewise(1),X,2,2)"})
        error(expression, EvalError::UnexpectedToken);
    error(kFloat ? "fnInt(X^2,X,0,1,1e-10)" : "fnInt(X^2,X,0,1,1e-20)", EvalError::NoConvergence);
    for (const char* expression : {"fnInt(A=X,X,0,1)", "fnInt(X->A,X,0,1)", "fnInt(A=X,X,0,0)",
                                   "fnInt(sum(A=Y,Y,1,2),X,0,1)", "fnInt(piecewise(sum(A=Y,Y,1,2),0,7),X,0,1)",
                                   "piecewise(fnInt(A=X,X,0,1),0,7)"}) error(expression, EvalError::Assignment);
    for (const char* expression : {"fnInt(rand,X,0,1)", "fnInt(rand(),X,0,0)", "fnInt(randInt(1,6),X,0,1)",
                                   "fnInt(randNorm(0,1),X,0,1)", "fnInt(randBin(2,.5),X,0,1)",
                                   "fnInt(randIntNoRep(1,6),X,0,1)", "fnInt(piecewise(1,1,rand),X,0,1)",
                                   "fnInt(fnInt(1,Y,0,rand),X,0,1)", "piecewise(fnInt(rand,X,0,1),0,7)"})
        error(expression, EvalError::Domain);
    error("A=fnInt(sum(1,Y,1,10000),X,0,1)", EvalError::WorkLimit);
    error("fnInt(fnInt(fnInt(fnInt(X,X,0,1),X,0,1),X,0,1),X,0,1)", EvalError::WorkLimit);

    calc::EvalContext context{};
    calc::eval_context_init(context);
    auto reference = context;
    const auto draw = calc::evaluate_expression("rand", reference);
    value_is(calc::evaluate_expression("fnInt(X,X,A=rand,B=1,C=1e-5)", context),
             (CalcReal(1) - draw.value * draw.value) / 2, "bounds and tolerance evaluate once");
    check(context.rng_state == reference.rng_state && context.variables[0] == draw.value && context.variables[1] == 1 &&
          context.variables[2] == CalcReal(1e-5), "successful bound assignments and RNG persist exactly once");
    value_is(calc::evaluate_expression("sum(A=X,X,1,3)", context), 6, "standalone sum keeps assignment semantics");
    check(context.variables[0] == 3, "sum leaves the final sampled assignment");
    value_is(calc::evaluate_expression("A=fnInt(X^2,X,0,1)", context), CalcReal(1) / 3, "outer integration assignment works");
    value_is(calc::evaluate_expression("fnInt(X,X,0,1)->A", context), CalcReal(.5), "outer integration store works");
}

struct Samples {
    CalcReal constant = 1;
    unsigned calls = 0;
    EvalError error = EvalError::None;
    CalcReal imaginary = 0;
};

EvalResult constant(CalcReal, void* user) {
    auto& samples = *static_cast<Samples*>(user);
    ++samples.calls;
    return {samples.error == EvalError::None, samples.constant, samples.imaginary, samples.error, 7};
}

unsigned allowance = 0, spent = 0;
bool work(unsigned amount) {
    if (amount > allowance - spent) return false;
    spent += amount;
    return true;
}

EvalResult oscillatory(CalcReal x, void* user) {
    ++static_cast<Samples*>(user)->calls;
    return {true, CalcReal(std::sin(double(x) * 1e7)), 0, EvalError::None, -1};
}

unsigned nested_level = 0;
EvalResult nested(CalcReal, void*) {
    ++nested_level;
    const EvalResult result = calc::integrate_finite(nested, nullptr, 0, 1, CalcReal(1e-5));
    --nested_level;
    return result;
}

void direct_api_and_scale() {
    Samples samples{};
    for (const auto code : {EvalError::DivideByZero, EvalError::UnknownIdentifier, EvalError::Overflow,
                            EvalError::WorkLimit, EvalError::StackOverflow, EvalError::NoConvergence}) {
        samples.error = code;
        const auto result = calc::integrate_finite(constant, &samples, 0, 1, CalcReal(1e-5));
        check(!result.ok && result.error == code && result.error_pos == 7, "callback failure propagates intact");
        samples.error = EvalError::None;
        value_is(calc::integrate_finite(constant, &samples, 0, 1, CalcReal(1e-5)), 1, "workspace recovers after callback error", 0);
    }
    samples.calls = 0;
    value_is(calc::integrate_finite(constant, &samples, 2, 2, CalcReal(1e-5)), 0, "direct equal bounds return zero", 0);
    check(samples.calls == 0, "equal interval never samples callback");
    check(calc::integrate_finite(nullptr, nullptr, 0, 1, CalcReal(1e-5)).error == EvalError::Domain, "null callback is rejected");
    for (const CalcReal invalid : {CalcReal(0), CalcReal(-1), std::numeric_limits<CalcReal>::infinity(),
                                   std::numeric_limits<CalcReal>::quiet_NaN()}) {
        check(calc::integrate_finite(constant, &samples, 0, 1, invalid).error == EvalError::Domain, "invalid direct tolerance");
    }
    for (const CalcReal invalid : {std::numeric_limits<CalcReal>::infinity(), std::numeric_limits<CalcReal>::quiet_NaN()})
        check(calc::integrate_finite(constant, &samples, invalid, 1, CalcReal(1e-5)).error == EvalError::Domain, "nonfinite direct bound");
    samples.imaginary = std::numeric_limits<CalcReal>::denorm_min();
    check(calc::integrate_finite(constant, &samples, 0, 1, CalcReal(1e-5)).error == EvalError::Domain, "even subnormal imaginary samples fail");
    samples.imaginary = 0;
    for (unsigned limit : {0u, 1u, 8u, 15u, 32u, 142u}) {
        allowance = limit; spent = 0;
        const auto result = calc::integrate_finite(constant, &samples, 0, 1, CalcReal(1e-5), work);
        check(!result.ok && result.error == EvalError::WorkLimit && spent <= allowance, "work denial is bounded and explicit");
        value_is(calc::integrate_finite(constant, &samples, 0, 1, CalcReal(1e-5)), 1, "workspace recovers after work denial", 0);
    }
    check(calc::integrate_finite(nested, nullptr, 0, 1, CalcReal(1e-5)).error == EvalError::NoConvergence && nested_level == 0,
          "direct nested owner exhaustion is bounded");
    value_is(calc::integrate_finite(constant, &samples, 0, 1, CalcReal(1e-5)), 1, "nested owner leases release on error", 0);
    samples.calls = 0;
    const auto unresolved = calc::integrate_finite(oscillatory, &samples, 0, 1, CalcReal(1e-12));
    check(!unresolved.ok && unresolved.error == EvalError::NoConvergence && samples.calls <= calc::kIntegrationSampleLimit,
          "unresolved oscillation has bounded panels and samples");
    value_is(calc::integrate_finite(constant, &samples, 0, 1, CalcReal(1e-5)), 1, "panel leases release on nonconvergence", 0);

    const CalcReal maximum = std::numeric_limits<CalcReal>::max(), tiny = std::numeric_limits<CalcReal>::denorm_min();
    samples.constant = maximum;
    value_is(calc::integrate_finite(constant, &samples, 0, 1, CalcReal(1e-5)), maximum, "maximum constant is not spuriously overflowed", 0);
    value_is(calc::integrate_finite(constant, &samples, 0, tiny, CalcReal(1e-5)), maximum * tiny, "huge height times subnormal width", 0);
    check(calc::integrate_finite(constant, &samples, 0, 2, CalcReal(1e-5)).error == EvalError::Overflow, "truly unrepresentable integral overflows");
    samples.constant = CalcReal(1) / maximum;
    value_is(calc::integrate_finite(constant, &samples, -maximum, maximum, CalcReal(1e-5)), CalcReal(2),
             "overflowing width times tiny height remains finite", 5 * double(std::numeric_limits<CalcReal>::epsilon()));
    samples.constant = 1;
    value_is(calc::integrate_finite(constant, &samples, 0, tiny, CalcReal(1e-5)), tiny, "subnormal width remains nonzero", 0);
    const CalcReal adjacent = std::nextafter(CalcReal(1), CalcReal(2));
    value_is(calc::integrate_finite(constant, &samples, 1, adjacent, CalcReal(1e-5)), adjacent - 1, "adjacent finite bounds keep their exact width", 0);
    const int exponents[] = {-1073, -1021, -800, -148, -125, -100, -20, 0, 20, 100, 127, 800, 1024};
    for (int height : exponents) for (int width : exponents) {
        samples.constant = CalcReal(std::ldexp(.75, height));
        const CalcReal upper = CalcReal(std::ldexp(.5, width));
        if (!std::isfinite(samples.constant) || samples.constant == 0 || !std::isfinite(upper) || upper == 0) continue;
        int he = 0, we = 0;
        const double hm = std::frexp(double(samples.constant), &he), wm = std::frexp(double(upper), &we);
        const CalcReal expected = CalcReal(std::ldexp(hm * wm, he + we));
        if (!std::isfinite(expected) || expected == 0) continue;
        value_is(calc::integrate_finite(constant, &samples, 0, upper, CalcReal(1e-5)), expected, "power-scaled constant product", 0);
        value_is(calc::integrate_finite(constant, &samples, upper, 0, CalcReal(1e-5)), -expected, "reversed power-scaled constant product", 0);
    }
}
}  // namespace

int main() {
    analytic();
    validation_and_errors();
    direct_api_and_scale();
    std::printf("Calculus: %d checks, %d failures (%s)\n", checks, failures, kFloat ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
