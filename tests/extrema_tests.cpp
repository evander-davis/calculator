#include "calc/calculator.hpp"
#include "calc/extrema.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>

namespace {
using calc::CalcReal;
using calc::EvalError;
using calc::EvalResult;
using calc::ExtremumMode;
constexpr bool kFloat = sizeof(CalcReal) == sizeof(float);
int checks = 0, failures = 0;

void check(bool good, const char* label) {
    ++checks;
    if (!good) { ++failures; std::printf("FAIL: %s\n", label); }
}
void result_is(EvalResult result, CalcReal expected, double tolerance, const char* label) {
    const bool good = result.ok && result.imag == 0 && std::isfinite(result.value) &&
        std::fabs(double(result.value) - double(expected)) <= tolerance;
    check(good, label);
    if (!good) std::printf("  got %.17g (%s), expected %.17g within %.9g\n", double(result.value),
                          calc::eval_error_text(result.error), double(expected), tolerance);
}
void value(const char* expression, CalcReal expected, double tolerance = 1e-5) {
    calc::EvalContext context{};
    calc::eval_context_init(context);
    result_is(calc::evaluate_expression(expression, context), expected, tolerance, expression);
    result_is(calc::evaluate_expression(expression, context), expected, tolerance, expression);
    result_is(calc::evaluate_expression_with_x_readonly(expression, context, 42), expected, tolerance, expression);
}
void error(const char* expression, EvalError expected) {
    calc::EvalContext context{};
    calc::eval_context_init(context);
    context.ans = 17; context.ans_imag = 2;
    context.variables[0] = 5; context.variable_valid[0] = true;
    const auto before = context;
    const auto result = calc::evaluate_expression(expression, context);
    check(!result.ok && result.error == expected, expression);
    if (result.ok || result.error != expected)
        std::printf("  got %s expected %s\n", calc::eval_error_text(result.error), calc::eval_error_text(expected));
    bool unchanged = context.ans == before.ans && context.ans_imag == before.ans_imag && context.rng_state == before.rng_state;
    for (int i = 0; i < 26; ++i) unchanged &= context.variables[i] == before.variables[i] &&
        context.variable_imag[i] == before.variable_imag[i] && context.variable_valid[i] == before.variable_valid[i];
    check(unchanged, "extremum failure rolls back context");
    result_is(calc::evaluate_expression("2+3", context), 5, 0, "ordinary expression recovers");
}

void analytic() {
    value("fMin((X-2)^2,X,-5,5)", 2);
    value("fMax(-(X-1)^2,X,-5,5)", 1);
    value("fMin(X^2,X,-1,1)", 0, 0);
    value("fMax(-(X-2)^2,X,0,4)", 2, 0);
    for (int numerator = -12; numerator <= 12; ++numerator) {
        const double center = numerator / 4.;
        char expression[96]{};
        std::snprintf(expression, sizeof(expression), "fMin((X-(%.2f))^2,X,-4,4)", center);
        value(expression, CalcReal(center));
        std::snprintf(expression, sizeof(expression), "fMax(-(X-(%.2f))^2,X,-4,4)", center);
        value(expression, CalcReal(center));
    }
    value("fMin(abs(X-.3),X,-1,1)", CalcReal(.3));
    value("fMin(sqrt(abs(X-.125)),X,-1,1)", CalcReal(.125));
    value("fMin((X-.01)^2,X,0,1)", CalcReal(.01));
    value("fMin((X-.001)^2,X,0,1)", CalcReal(.001));
    value("fMax(-(X-.001)^2,X,0,1)", CalcReal(.001));
    value("fMax(-(X-.99)^2,X,0,1)", CalcReal(.99));
    value("fMin((X-.3)^4,X,-1,1)", CalcReal(.3));
    value("fMax(-(X-.3)^4,X,-1,1)", CalcReal(.3));
    value("fMin(e^X-2X,X,-1,2,.001)", CalcReal(std::log(2.)), .001);
    value("fMin(X-ln(X),X,.1,3,.001)", 1, .001);
    value("fMin(X+4/X,X,.5,4,.001)", 2, .001);
    value("fMin(X,X,-5,7)", -5, 0);
    value("fMax(X,X,-5,7)", 7, 0);
    value("fMin(piecewise(0,X==0,1),X,0,1)", 0, 0);
    value("fMax(piecewise(2,X==1,1),X,0,1)", 1, 0);
    calc::EvalContext context{}; calc::eval_context_init(context);
    for (const char* expression : {"fMin(7,X,-2,2)", "fMax(0,X,-2,2)"}) {
        const auto first = calc::evaluate_expression(expression, context);
        const auto repeated = calc::evaluate_expression(expression, context);
        check(first.ok && first.value >= -2 && first.value <= 2, "constant objective returns an interval member");
        check(repeated.ok && first.value == repeated.value, "constant objective result is deterministic");
    }
    const auto plateau = calc::evaluate_expression("fMin(max(abs(X)-.25,0),X,-1,1)", context);
    check(plateau.ok && std::fabs(plateau.value) <= .25, "flat minimum returns a plateau member");
    context.variables['X' - 'A'] = 99; context.variable_valid['X' - 'A'] = true;
    result_is(calc::evaluate_expression_with_x_readonly("fMin((Y-X)^2,Y,-4,4)", context, 2), 2, 1e-5,
              "nested sampling preserves graph X override");
    result_is(calc::evaluate_expression("sum(fMin((X-Y)^2,X,0,4,.001),Y,1,3)", context), 6, .003,
              "sum preserves outer sampling scope");
    value("fMin(fMin((Y-X)^2,Y,-2,2)^2,X,-1,1,.002)", 0, .002);
    result_is(calc::evaluate_expression("fMin((X-2)^2,X,A=0,4,A=A+1)", context), 2, 1,
              "bounds and tolerance may assign once");
    check(context.variables[0] == 1, "parameter assignments execute once");
}

void invalid() {
    for (const char* expression : {"fMin()", "fMin(X,X,0)", "fMin(X,X,0,1,.1,2)", "fMax(X,2,0,1)",
                                   "fMin(1+,X,0,1)", "fMin(sin(),X,0,1)"}) error(expression, EvalError::UnexpectedToken);
    for (const char* expression : {"fMin(X,X,1,1)", "fMax(X,X,1,0)", "fMin(X,X,0,1,0)",
                                   "fMin(X,X,0,1,-1)", "fMin(X,X,1e-30i,1)", "fMax(X,X,0,1+1e-30i)",
                                   "fMin(X,X,0,1,1e-30i)", "fMin(X+1e-30i,X,0,1)", "fMin(rand,X,0,1)",
                                   "fMin(piecewise(rand,0,1),X,0,1)", "piecewise(fMin(rand,X,0,1),0,7)"}) error(expression, EvalError::Domain);
    for (const char* expression : {"fMin(A=X,X,0,1)", "fMin(X->A,X,0,1)",
                                   "fMin(piecewise(sum(A=X,X,1,2),0,7),X,0,1)",
                                   "piecewise(fMin(A=X,X,0,1),0,7)"}) error(expression, EvalError::Assignment);
    for (const char* expression : {"fMin(1/X,X,0,1)", "fMax(1/(1-X),X,0,1)", "fMin(X,X,1/0,2)",
                                   "fMin(X,X,0,1,1/0)"}) error(expression, EvalError::DivideByZero);
    error("fMin(Z,X,0,1)", EvalError::UnknownIdentifier);
    error("fMax(1e9999,X,0,1)", EvalError::Overflow);
    for (const char* expression : {"fMax(1/(X-.1),X,0,1)", "fMin(-1/(X-.1)^2,X,0,1)"}) {
        calc::EvalContext context{}; calc::eval_context_init(context);
        const auto result = calc::evaluate_expression(expression, context);
        check(!result.ok && (result.error == EvalError::NoConvergence || result.error == EvalError::DivideByZero ||
                            result.error == EvalError::Overflow), "pole chasing does not return an apparent finite extremum");
        if (result.ok) std::printf("  pole result %.17g\n", double(result.value));
    }
}

struct Direct {
    unsigned calls = 0;
    unsigned failure_at = 0;
    EvalResult sentinel{false, 17, -3, EvalError::UnknownIdentifier, 41};
    CalcReal lower = -1, upper = 1, center = 0;
    int kind = 0;
    bool sampled_return = false;
    CalcReal points[calc::kExtremumSampleLimit]{};
};
EvalResult direct_sample(CalcReal x, void* user) {
    auto& state = *static_cast<Direct*>(user);
    if (state.calls < calc::kExtremumSampleLimit) state.points[state.calls] = x;
    ++state.calls;
    if (state.failure_at == state.calls) return state.sentinel;
    CalcReal value = x;
    if (state.kind == 1) { const CalcReal d = x - state.center; value = d * d; }
    if (state.kind == 2) value = CalcReal(1e-30) * x;
    return {true, value, 0, EvalError::None, -1};
}
unsigned allowance = 0, consumed = 0;
bool budget(unsigned units) {
    if (units > allowance - consumed) return false;
    consumed += units; return true;
}
EvalResult recursive_sample(CalcReal, void* user) {
    unsigned& depth = *static_cast<unsigned*>(user);
    ++depth;
    return calc::extremum_finite(recursive_sample, user, -1, 1, CalcReal(1e-5), ExtremumMode::Minimum);
}

void direct() {
    const CalcReal maximum = std::numeric_limits<CalcReal>::max();
    const CalcReal tiny = std::numeric_limits<CalcReal>::denorm_min();
    for (const auto mode : {ExtremumMode::Minimum, ExtremumMode::Maximum}) {
        Direct state{};
        auto result = calc::extremum_finite(direct_sample, &state, -maximum, maximum, CalcReal(1e-5), mode);
        result_is(result, mode == ExtremumMode::Minimum ? -maximum : maximum, 0, "finite full-range endpoint");
        check(state.calls <= calc::kExtremumSampleLimit, "full-range work bounded");
        state = {};
        result_is(calc::extremum_finite(direct_sample, &state, 0, maximum, CalcReal(1e-5), mode),
                  mode == ExtremumMode::Minimum ? CalcReal(0) : maximum, 0, "zero-to-MAX affine endpoint");
        state = {};
        result_is(calc::extremum_finite(direct_sample, &state, -maximum, 0, CalcReal(1e-5), mode),
                  mode == ExtremumMode::Minimum ? -maximum : CalcReal(0), 0, "negative-MAX-to-zero affine endpoint");
        const CalcReal lo = maximum / 2, hi = std::nextafter(lo, maximum);
        state = {};
        result = calc::extremum_finite(direct_sample, &state, lo, hi, tiny, mode);
        result_is(result, mode == ExtremumMode::Minimum ? lo : hi, 0, "adjacent original endpoint exception");
        check(state.calls == 2, "adjacent interval evaluates both endpoints exactly once");
        state = {};
        result_is(calc::extremum_finite(direct_sample, &state, -tiny, tiny, tiny, mode),
                  mode == ExtremumMode::Minimum ? -tiny : tiny, 0, "subnormal endpoint coordinates preserved");
    }
    for (unsigned at = 1; at <= 6; ++at) for (const auto error_kind : {EvalError::Domain, EvalError::DivideByZero,
            EvalError::Overflow, EvalError::NoConvergence, EvalError::StackOverflow, EvalError::WorkLimit}) {
        Direct state{}; state.kind = 1; state.center = CalcReal(.3); state.failure_at = at; state.sentinel.error = error_kind;
        const auto result = calc::extremum_finite(direct_sample, &state, -1, 1, CalcReal(1e-5), ExtremumMode::Minimum);
        check(!result.ok && result.error == state.sentinel.error && result.value == 17 && result.imag == -3 &&
              result.error_pos == 41, "callback failure metadata remains intact");
    }
    for (unsigned limit : {0u, 1u, 3u, 10u, 25u}) {
        Direct state{}; state.kind = 1;
        allowance = limit; consumed = 0;
        const auto result = calc::extremum_finite(direct_sample, &state, -1, 1, CalcReal(1e-5), ExtremumMode::Minimum, budget);
        check(!result.ok && result.error == EvalError::WorkLimit && consumed <= allowance, "shared budget refusal is exact and bounded");
    }
    Direct state{}; state.kind = 1; state.center = CalcReal(.3);
    const auto result = calc::extremum_finite(direct_sample, &state, -1, 1, CalcReal(1e-5), ExtremumMode::Minimum);
    bool found = false;
    for (unsigned i = 0; i < state.calls && i < calc::kExtremumSampleLimit; ++i) found |= state.points[i] == result.value;
    check(result.ok && found && state.calls <= calc::kExtremumSampleLimit, "successful output is an evaluated in-range point");
    state = {}; state.kind = 1; state.center = 2;
    result_is(calc::extremum_finite(direct_sample, &state, std::nextafter(CalcReal(2), CalcReal(1)),
              std::nextafter(CalcReal(2), CalcReal(3)), CalcReal(1e-5), ExtremumMode::Minimum),
              2, 0, "initial tiny bracket needs no impossible contraction history");
    state = {}; state.kind = 1; state.center = CalcReal(.3);
    const auto unresolved = calc::extremum_finite(direct_sample, &state, -1, 1, tiny, ExtremumMode::Minimum);
    check(!unresolved.ok && unresolved.error == EvalError::NoConvergence && state.calls <= calc::kExtremumSampleLimit,
          "interior coordinate exhaustion does not inflate tolerance");
    for (unsigned repeat = 0; repeat < 12; ++repeat) {
        unsigned depth = 0;
        const auto nested = calc::extremum_finite(recursive_sample, &depth, -1, 1, CalcReal(1e-5), ExtremumMode::Minimum);
        check(!nested.ok && nested.error == EvalError::StackOverflow && depth == 12, "nested owner exhaustion is bounded and repeatable");
        state = {};
        result_is(calc::extremum_finite(direct_sample, &state, -1, 1, CalcReal(1e-5), ExtremumMode::Minimum),
                  -1, 0, "owner cleanup permits subsequent success");
    }
    check(calc::extremum_finite(nullptr, nullptr, -1, 1, CalcReal(1e-5), ExtremumMode::Minimum).error == EvalError::Domain,
          "null callback rejected");
    check(calc::extremum_finite(direct_sample, &state, -1, 1, CalcReal(1e-5), static_cast<ExtremumMode>(7)).error == EvalError::Domain,
          "invalid mode rejected");
}
}  // namespace

int main() {
    analytic(); invalid(); direct();
    std::printf("Extrema tests: %d checks, %d failures (%s)\n", checks, failures, kFloat ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
