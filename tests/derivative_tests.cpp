#include "calc/calculator.hpp"
#include "calc/differentiation.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>

namespace {
using calc::CalcReal;
using calc::DerivativeMode;
using calc::EvalError;
using calc::EvalResult;
constexpr bool kFloat = sizeof(CalcReal) == sizeof(float);
constexpr double kTolerance = kFloat ? 1e-3 : 1e-8;
int checks = 0, failures = 0;

void check(bool good, const char* label) {
    ++checks;
    if (!good) { ++failures; std::printf("FAIL: %s\n", label); }
}
bool near(CalcReal actual, CalcReal expected, double relative, double absolute) {
    return std::isfinite(actual) && (actual == expected ||
        std::fabs(double(actual) - double(expected)) <= absolute + relative * std::fabs(double(expected)));
}
void result_is(EvalResult result, CalcReal expected, const char* label,
               double relative = kTolerance, double absolute = kTolerance) {
    const bool good = result.ok && result.imag == 0 && near(result.value, expected, relative, absolute);
    check(good, label);
    if (!good) std::printf("  got %.17g + %.17gi (%s), expected %.17g\n", double(result.value), double(result.imag),
                          calc::eval_error_text(result.error), double(expected));
}
void value(const char* expression, CalcReal expected, double relative = kTolerance, double absolute = kTolerance) {
    calc::EvalContext context{};
    calc::eval_context_init(context);
    result_is(calc::evaluate_expression(expression, context), expected, expression, relative, absolute);
    result_is(calc::evaluate_expression(expression, context), expected, expression, relative, absolute);
    result_is(calc::evaluate_expression_with_x_readonly(expression, context, 9), expected, expression, relative, absolute);
}
void error(const char* expression, EvalError expected) {
    calc::EvalContext context{};
    calc::eval_context_init(context);
    context.ans = 17; context.ans_imag = 2;
    context.variables[0] = 5; context.variable_valid[0] = true;
    const auto before = context;
    const auto result = calc::evaluate_expression(expression, context);
    check(!result.ok && result.error == expected, expression);
    if (result.ok || result.error != expected) std::printf("  got %s, expected %s\n", calc::eval_error_text(result.error), calc::eval_error_text(expected));
    bool unchanged = context.ans == before.ans && context.ans_imag == before.ans_imag && context.rng_state == before.rng_state;
    for (int i = 0; i < 26; ++i) unchanged &= context.variables[i] == before.variables[i] &&
        context.variable_imag[i] == before.variable_imag[i] && context.variable_valid[i] == before.variable_valid[i];
    check(unchanged, "failed derivative rolls back full context");
    result_is(calc::evaluate_expression("2+3", context), 5, "ordinary calculation recovers", 0, 0);
}

void analytic() {
    for (int power = 1; power <= 8; ++power) for (const double point : {-2., -.5, 0., .5, 2.}) {
        char expression[96]{};
        std::snprintf(expression, sizeof(expression), "nDeriv(X^%d,X,%.1f)", power, point);
        value(expression, CalcReal(power * std::pow(point, power - 1)));
    }
    value("nDeriv(7,X,2)", 0);
    value("nDeriv(X,X,3)", 1);
    value("nDeriv(X,X,-3)", 1);
    value("nDeriv(1/X,X,1)", -1);
    value("nDeriv(e^X,X,0)", 1);
    value("nDeriv(ln(X),X,2)", CalcReal(.5));
    value("nDeriv(sin(X),X,0)", 1);
    value("nDeriv(cos(X),X,0)", 0);
    value("nDeriv(sqrt(X),X,1e-8)", 5000);
    value("nDeriv(ln(X),X,1e-8)", CalcReal(1e8));
    value("nDeriv(piecewise(X^2,X<0,2X^2),X,0)", 0);
    value("nDeriv(X*abs(X),X,0)", 0);
    value("nDeriv(sin(128*pi*X),X,0)", CalcReal(128 * std::acos(-1.)));
    value("nDeriv(sin(4000*pi*X),X,0)", CalcReal(4000 * std::acos(-1.)));
    value("nDeriv(X^3,X,5,.01)", CalcReal(75.0001), kFloat ? 2e-5 : 2e-12, 0);
    value("nDeriv(X^3,X,5,.1)", CalcReal(75.01), kFloat ? 2e-5 : 2e-12, 0);
    value("nDeriv(e^X,X,0,1)", CalcReal(std::sinh(1.)), kFloat ? 2e-6 : 2e-12, 0);
    value("nDeriv(sin(X),X,0,1)", CalcReal(std::sin(1.)), kFloat ? 2e-6 : 2e-12, 0);
    value("nDeriv(fnInt(X+Y,Y,0,1),X,2)", 1);
    value("fnInt(nDeriv(X^2,X,Y),Y,0,1,.01)", 1, 3 * kTolerance, 3 * kTolerance);
    value("sum(nDeriv(X^2,X,Y),Y,1,3)", 12);
    value("nDeriv(sum(X+Y,Y,1,3),X,0)", 3);
    value("nDeriv(piecewise(sqrt(X),X>0,fnInt(1/0,T,0,1)),X,1e-8)", 5000);
    calc::EvalContext context{};
    calc::eval_context_init(context);
    context.degree_mode = true;
    result_is(calc::evaluate_expression("nDeriv(sin(X),X,0)", context), CalcReal(std::acos(-1.) / 180), "derivative preserves angle mode");
    context.degree_mode = false;
    context.variables['X' - 'A'] = 99; context.variable_valid['X' - 'A'] = true;
    result_is(calc::evaluate_expression_with_x_readonly("nDeriv(X*Y,Y,2)", context, 3), 3, "nested sampling retains graph X override");
    const auto hidden = calc::evaluate_expression("nDeriv(1e30+X,X,0)", context);
    check(hidden.ok ? near(hidden.value, 1, kTolerance, kTolerance) : hidden.error == EvalError::NoConvergence,
          "rounded plateau never reports an unsupported zero derivative");
}

void validation() {
    for (const char* expression : {"nDeriv()", "nDeriv(X,X)", "nDeriv(X,X,0,1,2)", "nDeriv(X,2,0)",
                                   "nDeriv(1+,X,0)", "nDeriv(sin(),X,0)"}) error(expression, EvalError::UnexpectedToken);
    for (const char* expression : {"nDeriv(X,X,0,0)", "nDeriv(X,X,0,-1)", "nDeriv(X,X,0,1e-30i)",
                                   "nDeriv(X,X,1e-30i)", "nDeriv(X+1e-30i,X,0)", "nDeriv(sqrt(X),X,-1)",
                                   "nDeriv(sqrt(X),X,1e-8,.001)"}) error(expression, EvalError::Domain);
    for (const char* expression : {"nDeriv(1/X,X,0)", "nDeriv(X^2/X,X,0)", "nDeriv(1/X,X,1,1)",
                                   "nDeriv(X,X,1/0)", "nDeriv(X,X,0,1/0)"}) error(expression, EvalError::DivideByZero);
    for (const char* expression : {"nDeriv(Z,X,1)", "nDeriv(X,X,Z)", "nDeriv(X,X,0,Z)"}) error(expression, EvalError::UnknownIdentifier);
    error("nDeriv(1e9999,X,0)", EvalError::Overflow);
    for (const char* expression : {"nDeriv(abs(X),X,0)", "nDeriv(piecewise(1,X==0,0),X,0)",
                                   "nDeriv(abs(X),X,0,1)", "nDeriv(1e-20*abs(X),X,0)",
                                   "nDeriv(1e-20*abs(X),X,0,1)"}) error(expression, EvalError::NoConvergence);
    for (const char* expression : {"nDeriv(A=X,X,0)", "nDeriv(X->A,X,0)", "nDeriv(sum(A=Y,Y,1,2),X,0)",
                                   "piecewise(nDeriv(A=X,X,0),0,7)"}) error(expression, EvalError::Assignment);
    for (const char* expression : {"nDeriv(rand,X,0)", "nDeriv(randInt(1,6),X,0)", "nDeriv(randNorm(0,1),X,0)",
                                   "nDeriv(randBin(2,.5),X,0)", "nDeriv(randIntNoRep(1,6),X,0)",
                                   "nDeriv(piecewise(X,1,rand),X,0)", "piecewise(nDeriv(rand,X,0),0,7)"})
        error(expression, EvalError::Domain);
    error("A=nDeriv(sum(1,Y,1,10000),X,0)", EvalError::WorkLimit);
    calc::EvalContext context{};
    calc::eval_context_init(context);
    auto reference = context;
    const auto random = calc::evaluate_expression("rand", reference);
    result_is(calc::evaluate_expression("nDeriv(X^2,X,A=rand,B=.01)", context), 2 * random.value, "point and step evaluate once");
    check(context.rng_state == reference.rng_state && context.variables[0] == random.value && context.variables[1] == CalcReal(.01),
          "successful point/step assignments persist exactly once");
    result_is(calc::evaluate_expression("sum(A=X,X,1,3)", context), 6, "standalone sum remains impure when requested");
    check(context.variables[0] == 3, "standalone sum stores last assignment");
}

struct Callback {
    CalcReal coefficient = 1;
    CalcReal offset = 0;
    unsigned calls = 0;
    unsigned fail_at = 0;
    EvalError error = EvalError::None;
};
EvalResult linear(CalcReal x, void* user) {
    auto& callback = *static_cast<Callback*>(user);
    ++callback.calls;
    if (callback.calls == callback.fail_at) return {false, 17, -3, callback.error, 41};
    return {true, callback.offset + callback.coefficient * x, 0, EvalError::None, -1};
}
EvalResult recursive(CalcReal, void*) {
    return calc::differentiate_finite(recursive, nullptr, 0, CalcReal(.001), DerivativeMode::Adaptive);
}
unsigned allowance = 0, charged = 0;
bool work(unsigned amount) {
    if (amount > allowance - charged) return false;
    charged += amount;
    return true;
}

void direct_contract() {
    Callback callback{};
    for (const auto code : {EvalError::WorkLimit, EvalError::StackOverflow, EvalError::UnknownIdentifier,
                            EvalError::Assignment, EvalError::NoConvergence, EvalError::UnexpectedToken}) {
        for (unsigned at : {1u, 2u, 4u, 8u}) {
            callback = {}; callback.fail_at = at; callback.error = code;
            const auto result = calc::differentiate_finite(linear, &callback, 0, CalcReal(.001), DerivativeMode::Adaptive);
            check(!result.ok && result.error == code && result.error_pos == 41 && result.value == 17 && result.imag == -3,
                  "hard callback identity survives every sampling stage");
        }
    }
    for (const auto code : {EvalError::Domain, EvalError::DivideByZero, EvalError::Overflow}) {
        callback = {}; callback.fail_at = 1; callback.error = code;
        const auto center = calc::differentiate_finite(linear, &callback, 0, CalcReal(.001), DerivativeMode::Adaptive);
        check(!center.ok && center.error == code && center.error_pos == 41, "soft center failure is immediate");
        callback = {}; callback.fail_at = 2; callback.error = code;
        result_is(calc::differentiate_finite(linear, &callback, 0, CalcReal(.001), DerivativeMode::Adaptive), 1,
                  "internal soft failure can recover by shrinking");
        callback = {}; callback.fail_at = 2; callback.error = code;
        const auto fixed = calc::differentiate_finite(linear, &callback, 0, CalcReal(.001), DerivativeMode::FixedStep);
        check(!fixed.ok && fixed.error == code && fixed.error_pos == 41, "fixed requested endpoint failure is immediate");
    }
    check(calc::differentiate_finite(nullptr, nullptr, 0, CalcReal(.001), DerivativeMode::Adaptive).error == EvalError::Domain,
          "null callback is rejected");
    callback = {};
    for (const CalcReal invalid : {CalcReal(0), CalcReal(-1), std::numeric_limits<CalcReal>::infinity(),
                                   std::numeric_limits<CalcReal>::quiet_NaN()})
        check(calc::differentiate_finite(linear, &callback, 0, invalid, DerivativeMode::Adaptive).error == EvalError::Domain,
              "invalid direct step rejected");
    for (unsigned budget : {0u, 1u, 8u, 24u, 40u, 64u}) {
        allowance = budget; charged = 0; callback = {};
        const auto result = calc::differentiate_finite(linear, &callback, 0, CalcReal(.001), DerivativeMode::Adaptive, work);
        check((result.ok ? near(result.value, 1, kTolerance, kTolerance) : result.error == EvalError::WorkLimit) &&
              charged <= allowance && callback.calls <= calc::kDerivativeSampleLimit,
              "work denial and sample charging are bounded");
    }
    for (int retry = 0; retry < 3; ++retry) {
        check(calc::differentiate_finite(recursive, nullptr, 0, CalcReal(.001), DerivativeMode::Adaptive).error == EvalError::NoConvergence,
              "direct nested scratch exhaustion is bounded");
        callback = {};
        result_is(calc::differentiate_finite(linear, &callback, 0, CalcReal(.001), DerivativeMode::Adaptive), 1,
                  "scratch releases after nested failure");
    }
    callback = {}; callback.coefficient = std::numeric_limits<CalcReal>::max();
    result_is(calc::differentiate_finite(linear, &callback, 0, 1, DerivativeMode::FixedStep), callback.coefficient,
              "scaled secant avoids overflowing twice the maximum", 0, 0);
    for (const CalcReal tiny : {CalcReal(kFloat ? 1e-30 : 1e-200), std::numeric_limits<CalcReal>::denorm_min()}) {
        callback = {}; callback.coefficient = tiny;
        result_is(calc::differentiate_finite(linear, &callback, 0, 1, DerivativeMode::FixedStep), tiny,
                  "tiny finite fixed derivative is preserved", kFloat ? 1e-6 : 1e-13, 0);
    }
    callback = {};
    check(calc::differentiate_finite(linear, &callback, 1, std::numeric_limits<CalcReal>::denorm_min(), DerivativeMode::FixedStep).error ==
              EvalError::NoConvergence, "collapsed explicit step does not silently change");
    callback = {};
    check(calc::differentiate_finite(linear, &callback, std::numeric_limits<CalcReal>::max(), 1, DerivativeMode::Adaptive).error ==
              EvalError::NoConvergence, "no finite right neighbor declines explicitly");
}
}  // namespace

int main() {
    analytic();
    validation();
    direct_contract();
    std::printf("Derivatives: %d checks, %d failures (%s)\n", checks, failures, kFloat ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
