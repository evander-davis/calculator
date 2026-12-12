#include "calc/calculator.hpp"
#include "calc/extrema.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>

// Independent analytic locations and public contracts. References never use
// the optimizer or its convergence estimator. Nonunique plateaus are checked
// for membership, not against an invented unique mathematical extremum.
namespace {
using namespace calc;
constexpr bool narrow = sizeof(CalcReal) == sizeof(float);
constexpr CalcReal default_tolerance = CalcReal(1e-5);
int checks = 0, failures = 0;
const char* section = "setup";

void check(bool condition, const char* expression, const char* detail) {
    ++checks;
    if (!condition && ++failures <= 60)
        std::printf("FAIL [%s] %s: %s\n", section, expression, detail);
}

void set_variable(EvalContext& context, char name, CalcReal value, CalcReal imag = 0) {
    const int i = name - 'A';
    context.variables[i] = value;context.variable_imag[i] = imag;context.variable_valid[i] = true;
}

EvalContext fresh_context() {
    EvalContext context{};eval_context_init(context);
    context.ans = 13;context.ans_imag = -2;
    set_variable(context, 'A', 7);set_variable(context, 'B', -3);set_variable(context, 'X', 42);
    return context;
}

bool same_context(const EvalContext& a, const EvalContext& b, bool include_answer = true) {
    if ((include_answer && (a.ans != b.ans || a.ans_imag != b.ans_imag)) ||
        a.degree_mode != b.degree_mode || a.rng_state != b.rng_state) return false;
    for (int i = 0; i < 26; ++i)
        if (a.variables[i] != b.variables[i] || a.variable_imag[i] != b.variable_imag[i] ||
            a.variable_valid[i] != b.variable_valid[i]) return false;
    return true;
}

void result_is(EvalResult result, const char* expression, const char* detail,
               long double expected, long double allowance = default_tolerance) {
    const bool correct = result.ok && result.imag == 0 && std::isfinite(result.value) &&
        std::fabs(static_cast<long double>(result.value) - expected) <= allowance;
    check(correct, expression, detail);
    if (!correct && failures <= 60)
        std::printf("  got %.17g + %.17gi (%s), expected %.21Lg +/- %.5Lg\n",
                    double(result.value), double(result.imag), eval_error_text(result.error), expected, allowance);
}

void paths(const char* expression, long double expected,
           long double allowance = default_tolerance, bool degrees = false) {
    EvalContext context = fresh_context();context.degree_mode = degrees;
    const EvalContext before = context;
    result_is(evaluate_expression(expression, context), expression, "ordinary evaluation", expected, allowance);
    check(same_context(context, before, false), expression, "pure search preserves parameters and random state");
    result_is(evaluate_expression(expression, context), expression, "repeat after cache reuse", expected, allowance);
    const EvalContext after = context;
    result_is(evaluate_expression_with_x_readonly(expression, context, 42), expression,
              "read-only graph fallback", expected, allowance);
    check(same_context(context, after), expression, "read-only search preserves complete context");
}

void error_is(const char* expression, EvalError expected) {
    EvalContext context = fresh_context();const EvalContext before = context;
    const EvalResult result = evaluate_expression(expression, context);
    check(!result.ok && result.error == expected, expression, eval_error_text(expected));
    if ((result.ok || result.error != expected) && failures <= 60)
        std::printf("  got %.17g + %.17gi (%s)\n", double(result.value), double(result.imag), eval_error_text(result.error));
    check(same_context(context, before), expression, "failed search preserves variables, Ans and RNG");
    result_is(evaluate_expression("2+3", context), expression, "subsequent evaluation recovers", 5, 0);
}

void ordinary_and_nonsmooth_extrema() {
    section = "ordinary smooth, cusp and endpoint extrema";
    paths("fMin((X-2)^2,X,-5,5)", 2);
    paths("fMax(-(X-1)^2,X,-5,5)", 1);
    paths("fMin(X^2,X,-1,1)", 0);
    paths("fMax(-X^2,X,-1,1)", 0);
    paths("fMin(abs(X-.125),X,-1,1)", .125L);
    paths("fMax(-abs(X+.125),X,-1,1)", -.125L);
    paths("fMin((X-.25)^4,X,-1,1)", .25L);
    paths("fMin((X-.25)^6,X,-1,1)", .25L);
    paths("fMin(sqrt(abs(X-.125)),X,-1,1)", .125L);
    paths("fMin(piecewise((X-.25)^2,X<.25,4*(X-.25)^2),X,-1,1)", .25L);
    paths("fMin(piecewise(1/0,0,(X-.25)^2),X,-1,1)", .25L);
    paths("fMax(piecewise(-(X-.25)^2,1,Z),X,-1,1)", .25L);
    paths("fMin((X-.01)^2,X,0,1)", .01L);
    paths("fMax(-(X-.99)^2,X,0,1)", .99L);
    paths("fMin(X,X,-2,3)", -2, 0);
    paths("fMax(X,X,-2,3)", 3, 0);
    paths("fMin(-X,X,-2,3)", 3, 0);
    paths("fMax(-X,X,-2,3)", -2, 0);
    paths("fMin(sqrt(X),X,0,4)", 0, 0);
    paths("fMax(sqrt(X),X,0,4)", 4, 0);
    paths("fMin(piecewise(0,X==0,1),X,0,1)", 0, 0);
    paths("fMax(piecewise(1,X==1,0),X,0,1)", 1, 0);
    paths("fMin(piecewise(0,X==1,1),X,0,1)", 1, 0);
    paths("fMax(piecewise(1,X==0,0),X,0,1)", 0, 0);

    for (const char* expression : {"fMin(7,X,-2,3)", "fMax(7,X,-2,3)",
                                   "fMin(0,X,-2,3,.0001)", "fMax(0,X,-2,3,.0001)"}) {
        EvalContext context = fresh_context();const EvalContext before = context;
        const EvalResult result = evaluate_expression(expression, context);
        check(result.ok && result.imag == 0 && std::isfinite(result.value) && result.value >= -2 && result.value <= 3,
              expression, "every point is a valid constant-objective extremum");
        check(same_context(context, before, false), expression, "constant objective preserves parameters");
    }
    for (const char* expression : {"fMin(max(0,abs(X)-.25),X,-1,1)",
                                   "fMax(-max(0,abs(X)-.25),X,-1,1)"}) {
        EvalContext context = fresh_context();const EvalResult result = evaluate_expression(expression, context);
        check(result.ok && result.imag == 0 && std::fabs(result.value) <= CalcReal(.25) + default_tolerance,
              expression, "flat-bottom result belongs to the minimizing plateau");
    }
    for (const char* expression : {"fMin((X^2-1)^2,X,-2,2)", "fMax(-(X^2-1)^2,X,-2,2)"}) {
        EvalContext context = fresh_context();const EvalResult result = evaluate_expression(expression, context);
        check(result.ok && result.imag == 0 && std::fabs(std::fabs(result.value) - CalcReal(1)) <= default_tolerance,
              expression, "either known local extremum is acceptable without a nearest-guess claim");
    }
}

void analytic_parameter_corpus() {
    section = "independent analytic parameter corpus";
    // Requested float tolerances near x=2..10 remain attainable; final
    // diagnostics must not unconditionally demand sixteen times finer nodes.
    for (CalcReal center : {CalcReal(-8), CalcReal(-2.25), CalcReal(-.125), CalcReal(-.055728090000841189), CalcReal(0),
                           CalcReal(.125), CalcReal(2), CalcReal(3.125), CalcReal(8), CalcReal(10)}) {
        for (CalcReal width : {CalcReal(.25), CalcReal(1), CalcReal(4)}) {
            for (CalcReal amplitude : {CalcReal(.0001), CalcReal(1), CalcReal(10000)}) {
                EvalContext context = fresh_context();set_variable(context, 'A', center);
                set_variable(context, 'B', width);set_variable(context, 'C', amplitude);
                for (const char* expression : {"fMin(C*((X-A)/B)^2,X,A-B,A+B)",
                                               "fMax(-C*((X-A)/B)^2,X,A-B,A+B)"})
                    result_is(evaluate_expression(expression, context), expression,
                              "quadratic minimizer is invariant under positive objective scaling", center);
            }
        }
    }
    const CalcReal smooth_tolerance = narrow ? CalcReal(.002) : CalcReal(1e-6);
    for (CalcReal a : {CalcReal(.25), CalcReal(.5), CalcReal(1), CalcReal(2), CalcReal(4)}) {
        EvalContext context = fresh_context();set_variable(context, 'A', a);set_variable(context, 'T', smooth_tolerance);
        for (const char* expression : {"fMin(e^X-A*X,X,-3,3,T)", "fMax(A*X-e^X,X,-3,3,T)"})
            result_is(evaluate_expression(expression, context), expression, "exponential stationary location",
                      std::log(static_cast<long double>(a)), smooth_tolerance);
        for (CalcReal b : {CalcReal(.25), CalcReal(1), CalcReal(4)}) {
            set_variable(context, 'B', b);
            for (const char* expression : {"fMin(A*X+B/X,X,.05,10,T)", "fMax(-A*X-B/X,X,.05,10,T)"})
                result_is(evaluate_expression(expression, context), expression, "positive reciprocal stationary location",
                          std::sqrt(static_cast<long double>(b) / a), smooth_tolerance);
        }
    }
    paths(narrow ? "fMin(X-ln(X),X,.05,4,.002)" : "fMin(X-ln(X),X,.05,4,.000001)",
          1, smooth_tolerance);
    paths(narrow ? "fMax(sin(X),X,0,pi,.002)" : "fMax(sin(X),X,0,pi,.000001)",
          std::acos(-1.L) / 2, smooth_tolerance);
    paths("fMax(sin(X),X,0,180,.1)", 90, .1L, true);
    for (CalcReal tolerance : {CalcReal(.01), CalcReal(.0001), CalcReal(.00001)}) {
        EvalContext context = fresh_context();set_variable(context, 'T', tolerance);
        result_is(evaluate_expression("fMin(abs(X-.123456789),X,-1,1,T)", context),
                  "optional absolute tolerance", "explicit tolerance controls location",
                  static_cast<CalcReal>(.123456789), tolerance);
    }
    for (CalcReal width : {CalcReal(.125), CalcReal(1), CalcReal(16)}) {
        for (CalcReal fraction : {CalcReal(.001), CalcReal(.01), CalcReal(.03), CalcReal(.97), CalcReal(.99), CalcReal(.999)}) {
            EvalContext context = fresh_context();set_variable(context, 'A', width * fraction);
            set_variable(context, 'B', width);set_variable(context, 'T', width * CalcReal(1e-5));
            for (const char* expression : {"fMin(((X-A)/B)^2,X,0,B,T)", "fMax(-((X-A)/B)^2,X,0,B,T)"})
                result_is(evaluate_expression(expression, context), expression,
                          "near-boundary interior optimum is not a boundary shortcut", context.variables[0], context.variables['T'-'A']);
        }
    }
    for (CalcReal center : {CalcReal(-2.17), CalcReal(-.31), CalcReal(.071), CalcReal(.83), CalcReal(4.19)}) {
        for (CalcReal width : {CalcReal(.5), CalcReal(2)}) {
            EvalContext context = fresh_context();set_variable(context, 'A', center);set_variable(context, 'B', width);
            for (const char* expression : {"fMin(((X-A)/B)^2*(1+.25*(X-A)/B),X,A-B,A+B)",
                                           "fMax(-((X-A)/B)^2*(1+.25*(X-A)/B),X,A-B,A+B)"})
                result_is(evaluate_expression(expression, context), expression,
                          "asymmetric cubic stays unimodal over the supplied interval", center);
        }
    }
}

void syntax_domains_and_purity() {
    section = "strict domains, syntax and pure sampled bodies";
    for (const char* expression : {"fMin()", "fMin(X)", "fMin(X,X,0)", "fMax(X,X,0,1,1,1)",
        "fMin(,X,0,1)", "fMax(X,XY,0,1)", "fMin(X,2,0,1)", "fMin(1+,X,0,1)",
        "fMin(sin(),X,0,1)", "fMin(unknown(1),X,0,1)", "fMin(piecewise(1+,0,X^2),X,-1,1)"}) {
        EvalContext context = fresh_context();const EvalContext before = context;
        check(!evaluate_expression(expression, context).ok, expression, "malformed command is rejected");
        check(same_context(context, before), expression, "syntax failure preserves state");
    }
    for (const char* expression : {"fMin(X,X,1,0)", "fMax(X,X,1,1)", "fMin(X,X,0,1,0)",
        "fMax(X,X,0,1,-1)", "fMin(X,X,0,1,1e-30*i)", "fMin(X,X,0,1,1+1e-30*i)",
        "fMin(X,X,1e-30*i,1)", "fMax(X,X,0,1+1e-30*i)", "fMin(i,X,0,1)",
        "fMax(X+1e-30*i,X,0,1)", "fMin(sqrt(X),X,-1,1)"}) error_is(expression, EvalError::Domain);
    for (const char* expression : {"fMin(1/0,X,0,1)", "fMax(1/X,X,0,1)",
        "fMin(X,X,1/0,1)", "fMax(X,X,0,1,1/0)"}) error_is(expression, EvalError::DivideByZero);
    for (const char* expression : {"fMin(Z,X,0,1)", "fMin(X,X,Z,1)", "fMin(X,X,0,1,Z)"})
        error_is(expression, EvalError::UnknownIdentifier);
    for (const char* expression : {"fMin(1e9999,X,0,1)", "fMin(X,X,0,1e9999)", "fMax(X,X,0,1,1e9999)"})
        error_is(expression, EvalError::Overflow);
    for (const char* expression : {"fMin(A=X,X,0,1)", "fMax(X->A,X,0,1)",
        "fMin(sum(A=X,Y,1,2),X,0,1)", "fMin(fnInt(X,Y,A=0,1),X,0,1)",
        "fMin(piecewise(0,1,A=7),X,0,1)", "piecewise(fMin(A=X,X,0,1),0,7)"})
        error_is(expression, EvalError::Assignment);
    for (const char* expression : {"fMin(rand,X,0,1)", "fMax(randInt(0,1),X,0,1)",
        "fMin(randNorm(0,1),X,0,1)", "fMin(randBin(2,.5),X,0,1)", "fMin(randIntNoRep(1,3),X,0,1)",
        "fMin(piecewise(0,1,rand),X,0,1)", "fMin(fnInt(X,Y,0,rand),X,0,1)",
        "fMin(nDeriv(X,Y,rand),X,0,1)", "piecewise(fMax(rand,X,0,1),0,7)"})
        error_is(expression, EvalError::Domain);
    EvalContext context = fresh_context();set_variable(context, 'C', 1, std::numeric_limits<CalcReal>::denorm_min());
    const EvalContext before = context;
    for (const char* expression : {"fMin(C,X,0,1)", "fMin(X,X,C,2)", "fMax(X,X,0,C)", "fMin(X,X,0,1,C)"}) {
        const EvalResult result = evaluate_expression(expression, context);
        check(!result.ok && result.error == EvalError::Domain, expression, "minimum nonzero imaginary part is rejected");
        check(same_context(context, before), expression, "strict imaginary rejection preserves state");
    }
}

void state_and_nested_scopes() {
    section = "once-only parameters, transactions and nested lexical scopes";
    EvalContext context = fresh_context();set_variable(context, 'A', -1);set_variable(context, 'B', 0);
    set_variable(context, 'C', CalcReal(.0002));
    result_is(evaluate_expression("fMin((X-.25)^2,X,A=A+1,B=B+1,C=C/2)", context),
              "once-only parameters", "bounds and tolerance assignments execute once", .25, .0001);
    check(context.variables[0] == 0 && context.variables[1] == 1 && context.variables[2] == CalcReal(.0001),
          "once-only parameters", "parameter side effects commit once after success");
    context = fresh_context();EvalContext reference = context;
    evaluate_expression("rand", reference);evaluate_expression("rand", reference);evaluate_expression("rand", reference);
    result_is(evaluate_expression("fMin(X^2,X,-1+rand,1+rand,.001+rand/1000)", context),
              "random parameters", "randomness in bounds and tolerance is permitted once", 0, .002);
    check(context.rng_state == reference.rng_state, "random parameters", "exactly three random draws are consumed");
    result_is(evaluate_expression("rand", context), "random parameters", "subsequent RNG continuation matches",
              evaluate_expression("rand", reference).value, 0);
    for (const char* expression : {"fMin(1/0,X,A=-1,B=1)", "fMin(X,X,A=1,0)",
        "fMin(X,X,0,1,C=0)", "fMin(X^2,X,-rand,1,0)", "A=fMin(1/0,X,0,1)"}) {
        context = fresh_context();const EvalContext before = context;
        check(!evaluate_expression(expression, context).ok, expression, "failed parameter/body evaluation is reported");
        check(same_context(context, before), expression, "all provisional parameter side effects roll back");
    }
    paths("fMin(sum((X-.25)^2+Y,Y,1,3),X,-1,1,.002)", .25, .002);
    paths("fMin(fnInt((X-.25)^2,Y,0,1),X,-1,1,.002)", .25, .002);
    paths("fMin(nDeriv(Y*(X-.25)^2,Y,1,1),X,-1,1,.002)", .25, .002);
    paths("fMin(fMin((Y-X)^2,Y,-2,2)^2,X,-1,1,.002)", 0, .002);
    context = fresh_context();set_variable(context, 'X', 42, 3);
    const EvalContext before = context;
    result_is(evaluate_expression_with_x_readonly("fMin((Y-X)^2,Y,-2,2)", context, CalcReal(.5)),
              "outer X, inner Y", "outer graph parameter survives nested sampling variable", .5);
    const CalcReal sensitive_center = CalcReal(-.055728090000841189);
    result_is(evaluate_expression_with_x_readonly("fMin((Y-X)^2,Y,-2,2)", context, sensitive_center),
              "outer X, inner Y", "ordinary translated quadratic resolves at a formerly refused center", sensitive_center);
    check(same_context(context, before), "outer X, inner Y", "stored complex X is not overwritten");
    result_is(evaluate_expression_with_x_readonly("fMin((X-.25)^2,X,-1,1)+X", context, 2),
              "inner X shadows outer X", "the outer binding resumes after the sampled body", 2.25);
    check(same_context(context, before), "inner X shadows outer X", "shadowing leaves the stored complex variable intact");
    result_is(evaluate_expression("sum(A=X,X,1,3)", context), "standalone sum", "unrelated assignment semantics remain", 6, 0);
    check(context.variables[0] == 3, "standalone sum", "successful sum stores still commit");
    for (const char* expression : {"A=fMin((X-.25)^2,X,-1,1)", "fMax(-(X-.25)^2,X,-1,1)->A"}) {
        context = fresh_context();const EvalResult result = evaluate_expression(expression, context);
        result_is(result, expression, "ordinary outer result assignment is supported", .25);
        check(result.ok && context.variables[0] == result.value, expression, "successful outer store commits the computed coordinate");
    }
    for (int i = 0; i < 12; ++i) {
        CompiledExpression previous{};check(compile_expression("X+3", previous), "cache before search", "ordinary RPN compiles");
        result_is(evaluate_expression("fMin((X-.25)^2,X,-1,1)+fMax(-(X-.5)^2,X,-1,1)", context),
                  "two numerical preprocessors", "independent search results survive shared parser reuse", .75, 2*default_tolerance);
        const EvalResult stale = evaluate_compiled_with_x_readonly(previous, context, 8);
        check(!stale.ok || (stale.value == 11 && stale.imag == 0), "cache after search", "stale handle is rejected or remains correct");
        CompiledExpression renewed{};check(compile_expression("X+3", renewed), "cache recovery", "ordinary RPN recompiles");
        result_is(evaluate_compiled_with_x_readonly(renewed, context, 8), "cache recovery", "new handle evaluates its own expression", 11, 0);
    }
}

void coordinate_extremes_and_absolute_tolerance() {
    section = "extreme coordinates and absolute positional tolerance";
    const CalcReal maximum = std::numeric_limits<CalcReal>::max();
    const CalcReal tiny = std::ldexp(CalcReal(1), narrow ? -80 : -900);
    EvalContext context = fresh_context();set_variable(context, 'A', maximum);
    for (const char* expression : {"fMin(X,X,-A,A)", "fMin(X,X,-A,-A/2)"})
        result_is(evaluate_expression(expression, context), expression, "finite full-range lower endpoint survives", -maximum, 0);
    for (const char* expression : {"fMax(X,X,-A,A)", "fMax(X,X,A/2,A)"})
        result_is(evaluate_expression(expression, context), expression, "finite full-range upper endpoint survives", maximum, 0);
    result_is(evaluate_expression("fMin(X,X,A/2,A)", context), "large positive midpoint", "finite minimum avoids lo+hi overflow", maximum / 2, 0);
    result_is(evaluate_expression("fMin((X/A)^2,X,-A,A,A/1024)", context), "overflowing full-range span",
              "a representable absolute target resolves a normalized interior objective", 0, maximum / 1024);
    result_is(evaluate_expression("fMax(-(X/A)^2,X,-A,A,A/1024)", context), "overflowing full-range span",
              "maximization handles the same scaled interval", 0, maximum / 1024);
    set_variable(context, 'C', tiny);set_variable(context, 'T', tiny / 1024);
    result_is(evaluate_expression("fMin(abs(X/C-.125),X,-C,C,T)", context), "tiny interval",
              "position target is scaled without underflowing coordinates", static_cast<long double>(tiny) / 8, tiny / 1024);
    set_variable(context, 'C', std::numeric_limits<CalcReal>::denorm_min());
    result_is(evaluate_expression("fMin(X,X,0,C,C)", context), "subnormal adjacent lower", "original adjacent interval selects lower endpoint", 0, 0);
    result_is(evaluate_expression("fMax(X,X,0,C,C)", context), "subnormal adjacent upper", "original adjacent interval selects upper endpoint", context.variables[2], 0);

    // Absolute 1e-5 must not silently become a large relative tolerance at a
    // translated coordinate. This is an interior root, not the original-bound
    // exception, and representable spacing is larger than the requested span.
    set_variable(context, 'A', narrow ? CalcReal(1024) : CalcReal(1e12));
    const EvalContext before = context;
    const EvalResult collapsed = evaluate_expression("fMin((X-A)^2,X,A-1,A+1)", context);
    check(!collapsed.ok && collapsed.error == EvalError::NoConvergence, "absolute tolerance at large center",
          "interior representability collapse does not widen the requested tolerance");
    check(same_context(context, before), "absolute tolerance at large center", "coordinate failure preserves state");
    set_variable(context, 'T', narrow ? CalcReal(.01) : CalcReal(.001));
    result_is(evaluate_expression("fMin((X-A)^2,X,A-1,A+1,T)", context), "attainable large-center tolerance",
              "a genuinely representable absolute target remains usable", context.variables[0], context.variables['T'-'A']);
}

void observable_poles_and_recovery() {
    section = "observable pole growth and shared evaluator limits";
    paths("fMin(-1/(.0001+(X-.125)^2),X,-1,1)", .125L);
    paths("fMax(1/(.0001+(X-.125)^2),X,-1,1)", .125L);
    // These have finite, attained extrema. Very narrow wells may be unresolved
    // by the finite-coordinate/objective diagnostics; a refusal is distinct
    // from claiming that the function is undefined or has no extremum.
    for (CalcReal width_squared : {CalcReal(1e-8), CalcReal(1e-12), CalcReal(1e-20), CalcReal(1e-30)}) {
        EvalContext context = fresh_context();set_variable(context, 'C', width_squared);
        for (const char* expression : {"fMin(-1/(C+(X-.123)^2),X,0,1)", "fMax(1/(C+(X-.123)^2),X,0,1)"}) {
            const EvalContext before = context;
            const EvalResult result = evaluate_expression(expression, context);
            if (result.ok) result_is(result, expression, "accepted finite sharp well has the analytic location", CalcReal(.123));
            else {
                check(result.error == EvalError::NoConvergence || result.error == EvalError::WorkLimit,
                      expression, "unresolved finite well declines without inventing a domain error");
                check(same_context(context, before), expression, "finite-well refusal preserves complete context");
            }
        }
    }
    for (const char* expression : {"fMax(1/(X-.1),X,0,1)", "fMin(-1/(X-.1)^2,X,0,1)",
                                   "fMax(1/abs(X-.123),X,0,1)"}) {
        EvalContext context = fresh_context();const EvalContext before = context;
        const EvalResult result = evaluate_expression(expression, context);
        check(!result.ok && (result.error == EvalError::NoConvergence || result.error == EvalError::DivideByZero ||
                             result.error == EvalError::Overflow), expression, "continued observed pole growth is not a successful local extremum");
        check(same_context(context, before), expression, "pole rejection preserves state");
    }
    error_is("fMin(sum(sum(1,X,1,10000),Y,1,10000),Z,-1,1)", EvalError::WorkLimit);
    char nested[kExpressionCapacity] = "fMin(X^2,X,-1,1)";
    for (int i = 0; i < 11; ++i) {
        char next[kExpressionCapacity]{};std::snprintf(next, sizeof(next), "A=%s", nested);
        std::memcpy(nested, next, sizeof(nested));
    }
    error_is(nested, EvalError::StackOverflow);
    paths("fMin((X-.25)^2,X,-1,1)", .25);
}

enum class Shape { Linear, Quadratic, Cusp, Constant, Pole };
struct Probe {
    CalcReal lower = -1, upper = 1, center = 0, scale = 1, width = 1, imag = 0;
    Shape shape = Shape::Quadratic;
    unsigned calls = 0, fail_at = 0;
    bool outside = false;
    EvalResult sentinel{false, 17, -3, EvalError::Domain, 41};
    CalcReal coordinates[kExtremumSampleLimit + 1]{};
};

EvalResult sample_probe(CalcReal x, void* user) {
    auto& probe = *static_cast<Probe*>(user);
    if (probe.calls <= kExtremumSampleLimit) probe.coordinates[probe.calls] = x;
    ++probe.calls;
    probe.outside = probe.outside || !std::isfinite(x) || x < probe.lower || x > probe.upper;
    if (probe.fail_at == probe.calls) return probe.sentinel;
    CalcReal value = 0;
    switch (probe.shape) {
        case Shape::Linear: value = probe.scale * x;break;
        case Shape::Quadratic: {
            const CalcReal normalized = (x - probe.center) / probe.width;
            value = probe.scale * normalized * normalized;break;
        }
        case Shape::Cusp: value = probe.scale * std::fabs(x - probe.center);break;
        case Shape::Constant: value = probe.scale;break;
        case Shape::Pole: value = probe.scale / std::fabs(x - probe.center);break;
    }
    return {true, value, probe.imag, EvalError::None, -1};
}

void sample_contract(const Probe& probe, EvalResult result, const char* label) {
    check(probe.calls <= kExtremumSampleLimit, label, "sample count is bounded");
    check(!probe.outside, label, "every callback coordinate is finite and inside original bounds");
    if (result.ok) {
        bool observed = false;
        for (unsigned i = 0; i < probe.calls && i <= kExtremumSampleLimit; ++i)
            observed = observed || probe.coordinates[i] == result.value;
        check(observed, label, "returned coordinate was actually sampled");
        check(result.imag == 0 && result.value >= probe.lower && result.value <= probe.upper,
              label, "successful coordinate remains in the original interval");
    }
}

unsigned remaining_work = 0;
bool consume_work(unsigned amount) {
    if (amount > remaining_work) return false;
    remaining_work -= amount;return true;
}

struct NestedProbe { unsigned depth = 0, calls = 0; };
EvalResult nested_probe(CalcReal x, void* user) {
    auto& probe = *static_cast<NestedProbe*>(user);++probe.calls;
    if (probe.depth == 0) return {true, x*x, 0, EvalError::None, -1};
    --probe.depth;
    const EvalResult result = extremum_finite(nested_probe, &probe, -1, 1, default_tolerance, ExtremumMode::Minimum);
    ++probe.depth;return result;
}

void direct_callback_contract() {
    section = "direct callback identity, bounds and fixed resources";
    const CalcReal nan = std::numeric_limits<CalcReal>::quiet_NaN();
    const CalcReal infinity = std::numeric_limits<CalcReal>::infinity();
    const CalcReal maximum = std::numeric_limits<CalcReal>::max();
    const CalcReal subnormal = std::numeric_limits<CalcReal>::denorm_min();
    for (const auto parameters : {std::initializer_list<CalcReal>{1, 0, default_tolerance},
         {1, 1, default_tolerance}, {nan, 1, default_tolerance}, {-1, nan, default_tolerance},
         {-infinity, 1, default_tolerance}, {-1, infinity, default_tolerance},
         {-1, 1, 0}, {-1, 1, -1}, {-1, 1, nan}, {-1, 1, infinity}}) {
        const CalcReal* p = parameters.begin();Probe probe;
        const EvalResult result = extremum_finite(sample_probe, &probe, p[0], p[1], p[2], ExtremumMode::Minimum);
        check(!result.ok && result.error == EvalError::Domain && probe.calls == 0,
              "direct invalid parameters", "validation precedes every callback");
    }
    check(extremum_finite(nullptr, nullptr, -1, 1, default_tolerance, ExtremumMode::Minimum).error == EvalError::Domain,
          "null callback", "missing callback is rejected");
    for (ExtremumMode mode : {ExtremumMode::Minimum, ExtremumMode::Maximum}) {
        for (unsigned at : {1u, 7u}) {
            for (EvalError error : {EvalError::Domain, EvalError::DivideByZero, EvalError::Overflow,
                 EvalError::UnknownIdentifier, EvalError::Assignment, EvalError::UnexpectedToken,
                 EvalError::WorkLimit, EvalError::StackOverflow, EvalError::NoConvergence}) {
                Probe probe;probe.center = CalcReal(.123);probe.scale = mode == ExtremumMode::Minimum ? 1 : -1;
                probe.fail_at = at;probe.sentinel.error = error;
                const EvalResult result = extremum_finite(sample_probe, &probe, -1, 1, default_tolerance, mode);
                check(!result.ok && result.error == error && result.error_pos == 41 && result.value == 17 && result.imag == -3,
                      "direct failure identity", "callback error, position and payload survive intact");
                check(probe.calls == at, "direct failure identity", "failure stops sampling immediately");
                sample_contract(probe, result, "direct failure identity");
            }
        }
    }
    for (unsigned allowance : {0u, 1u, 2u}) {
        Probe probe;remaining_work = allowance;
        const EvalResult result = extremum_finite(sample_probe, &probe, -1, 1, default_tolerance,
                                                  ExtremumMode::Minimum, consume_work);
        check(!result.ok && result.error == EvalError::WorkLimit && probe.calls <= allowance,
              "direct work exhaustion", "budget failure retains WORK LIMIT and bounds callbacks");
    }
    Probe baseline;baseline.center = CalcReal(.123);
    const EvalResult baseline_result = extremum_finite(sample_probe, &baseline, -1, 1, default_tolerance, ExtremumMode::Minimum);
    check(baseline_result.ok && baseline.calls >= 3, "final callback sentinel", "ordinary reference run completes");
    if (baseline_result.ok && baseline.calls >= 3) {
        for (unsigned at : {baseline.calls-1, baseline.calls}) {
            Probe probe;probe.center = baseline.center;probe.fail_at = at;probe.sentinel.error = EvalError::NoConvergence;
            const EvalResult result = extremum_finite(sample_probe, &probe, -1, 1, default_tolerance, ExtremumMode::Minimum);
            check(!result.ok && result.error == EvalError::NoConvergence && result.error_pos == 41 &&
                  result.value == 17 && result.imag == -3 && probe.calls == at,
                  "final callback sentinel", "late confirmation probes preserve complete callback failure");
        }
    }
    for (CalcReal invalid_imag : {subnormal, CalcReal(1), nan}) {
        Probe probe;probe.imag = invalid_imag;
        const EvalResult result = extremum_finite(sample_probe, &probe, -1, 1, default_tolerance, ExtremumMode::Minimum);
        check(!result.ok && result.error == EvalError::Domain && probe.calls == 1,
              "direct complex objective", "every nonzero or nonfinite imaginary sample is rejected immediately");
    }
    for (CalcReal invalid_value : {infinity, nan}) {
        Probe probe;probe.shape = Shape::Constant;probe.scale = invalid_value;
        const EvalResult result = extremum_finite(sample_probe, &probe, -1, 1, default_tolerance, ExtremumMode::Minimum);
        check(!result.ok && result.error == EvalError::Overflow && probe.calls == 1,
              "direct nonfinite objective", "nonfinite callback values cannot become comparisons");
    }
    for (CalcReal lower : {CalcReal(0), CalcReal(1), maximum/2, -maximum}) {
        const CalcReal upper = std::nextafter(lower, maximum);
        for (ExtremumMode mode : {ExtremumMode::Minimum, ExtremumMode::Maximum}) {
            Probe probe;probe.lower = lower;probe.upper = upper;probe.shape = Shape::Linear;
            const EvalResult result = extremum_finite(sample_probe, &probe, lower, upper, subnormal, mode);
            result_is(result, "original adjacent endpoints", "narrow endpoint exception compares actual endpoint values",
                      mode == ExtremumMode::Minimum ? lower : upper, 0);
            sample_contract(probe, result, "original adjacent endpoints");
        }
    }
    for (unsigned nodes : {2u, 3u, 4u, 8u}) {
        const CalcReal lower = 1;
        CalcReal upper = lower;for (unsigned i = 0; i < nodes; ++i) upper = std::nextafter(upper, CalcReal(2));
        Probe probe;probe.lower = lower;probe.upper = upper;
        probe.center = std::nextafter(lower, CalcReal(2));
        const EvalResult result = extremum_finite(sample_probe, &probe, lower, upper, upper-lower, ExtremumMode::Minimum);
        check(result.ok && result.value >= lower && result.value <= upper,
              "few-node bracket already within target", "attained position target does not demand artificial finer contractions");
        sample_contract(probe, result, "few-node bracket already within target");
    }
    for (Shape shape : {Shape::Quadratic, Shape::Cusp, Shape::Constant}) {
        for (ExtremumMode mode : {ExtremumMode::Minimum, ExtremumMode::Maximum}) {
            Probe probe;probe.shape = shape;probe.center = CalcReal(.125);
            probe.scale = mode == ExtremumMode::Minimum ? 1 : -1;
            const EvalResult result = extremum_finite(sample_probe, &probe, -1, 1, default_tolerance, mode);
            if (shape == Shape::Constant) check(result.ok, "direct constant search", "nonunique constant objective remains usable");
            else result_is(result, "direct analytic search", "observed location matches the closed-form extremum", probe.center);
            sample_contract(probe, result, "direct analytic search");
        }
    }
    Probe scaled;scaled.shape = Shape::Linear;scaled.scale = maximum;
    const EvalResult scaled_result = extremum_finite(sample_probe, &scaled, -1, 1, default_tolerance, ExtremumMode::Maximum);
    result_is(scaled_result,
              "opposite finite objective extremes", "comparisons avoid overflowing objective differences", 1, 0);
    sample_contract(scaled, scaled_result, "opposite finite objective extremes");
    Probe full_range;full_range.lower = -maximum;full_range.upper = maximum;full_range.width = maximum;
    const EvalResult full_result = extremum_finite(sample_probe, &full_range, -maximum, maximum, maximum/1024, ExtremumMode::Minimum);
    result_is(full_result, "direct overflowing coordinate span", "normalized quadratic survives full finite range", 0, maximum/1024);
    sample_contract(full_range, full_result, "direct overflowing coordinate span");
    Probe unresolved;
    const EvalResult unresolved_result = extremum_finite(sample_probe, &unresolved, -1, 1, subnormal, ExtremumMode::Minimum);
    check(!unresolved_result.ok && unresolved_result.error == EvalError::NoConvergence,
          "unresolved tiny positional target", "resource or coordinate exhaustion does not become a successful estimate");
    sample_contract(unresolved, unresolved_result, "unresolved tiny positional target");
    for (unsigned i = 0; i < 20; ++i) {
        NestedProbe nested{20, 0};
        const EvalResult result = extremum_finite(nested_probe, &nested, -1, 1, default_tolerance, ExtremumMode::Minimum);
        check(!result.ok && result.error == EvalError::StackOverflow && nested.calls <= 12,
              "direct nested storage exhaustion", "fixed owner capacity fails explicitly");
        Probe probe;
        result_is(extremum_finite(sample_probe, &probe, -1, 1, default_tolerance, ExtremumMode::Minimum),
                  "direct owner recovery", "all leases unwind after exhaustion", 0);
    }
}

}  // namespace

int main() {
    ordinary_and_nonsmooth_extrema();
    analytic_parameter_corpus();
    syntax_domains_and_purity();
    state_and_nested_scopes();
    coordinate_extremes_and_absolute_tolerance();
    observable_poles_and_recovery();
    direct_callback_contract();
    std::printf("%d independent extrema checks, %d failures (%s)\n", checks, failures, narrow ? "float" : "double");
    return failures ? 1 : 0;
}
