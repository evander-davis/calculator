#include "calc/calculator.hpp"
#include "calc/integration.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>

// Independent analytic references and public evaluator contracts. These tests
// do not use the integration implementation to generate expected answers.
namespace {
using namespace calc;
constexpr bool narrow = sizeof(CalcReal) == sizeof(float);
constexpr CalcReal smooth_relative = narrow ? CalcReal(3e-6) : CalcReal(3e-9);
int checks = 0;
int failures = 0;
const char* section = "setup";

void check(bool condition, const char* expression, const char* detail) {
    ++checks;
    if (!condition) {
        ++failures;
        std::printf("FAIL [%s] %s: %s\n", section, expression, detail);
    }
}

void set_variable(EvalContext& context, char name, CalcReal value, CalcReal imag = 0) {
    const int index = name - 'A';
    context.variables[index] = value;context.variable_imag[index] = imag;context.variable_valid[index] = true;
}

EvalContext fresh_context() {
    EvalContext context{};
    eval_context_init(context);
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

bool near(CalcReal actual, CalcReal expected, CalcReal relative, CalcReal absolute) {
    return std::isfinite(actual) && (actual == expected ||
        std::fabs(actual - expected) <= absolute + relative * std::fabs(expected));
}

void result_is(EvalResult result, const char* expression, const char* path,
               CalcReal expected, CalcReal relative = smooth_relative, CalcReal absolute = 0) {
    const bool correct = result.ok && result.imag == 0 && near(result.value, expected, relative, absolute);
    check(correct, expression, path);
    if (!correct)
        std::printf("  got %.17g + %.17gi (%s), expected %.17g, relative %.3g absolute %.3g\n",
                    double(result.value), double(result.imag), eval_error_text(result.error), double(expected),
                    double(relative), double(absolute));
}

void paths(const char* expression, CalcReal expected,
           CalcReal relative = smooth_relative, CalcReal absolute = 0, bool degrees = false) {
    EvalContext context = fresh_context();context.degree_mode = degrees;
    const EvalContext before = context;
    result_is(evaluate_expression(expression, context), expression, "ordinary", expected, relative, absolute);
    check(same_context(context, before, false), expression, "pure integral preserves variables and RNG");
    result_is(evaluate_expression(expression, context), expression, "repeat after cache reuse", expected, relative, absolute);
    const EvalContext after = context;
    result_is(evaluate_expression_with_x_readonly(expression, context, 42), expression,
              "read-only graph path", expected, relative, absolute);
    check(same_context(context, after), expression, "read-only integration preserves every context field");
}

void error_is(const char* expression, EvalError expected) {
    EvalContext context = fresh_context();
    const EvalContext before = context;
    const EvalResult result = evaluate_expression(expression, context);
    check(!result.ok && result.error == expected, expression, eval_error_text(expected));
    if (result.ok || result.error != expected)
        std::printf("  got %.17g + %.17gi (%s)\n", double(result.value), double(result.imag), eval_error_text(result.error));
    check(same_context(context, before), expression, "failure preserves variables, Ans and RNG");
    result_is(evaluate_expression("2+3", context), expression, "ordinary evaluation recovers", 5, 0);
}

bool numerical_refusal(EvalError error) {
    return error == EvalError::NoConvergence || error == EvalError::WorkLimit;
}

void accurate_or_refusal(const char* expression, CalcReal expected,
                        CalcReal relative = CalcReal(3e-5), CalcReal absolute = CalcReal(2e-5)) {
    EvalContext context = fresh_context();
    const EvalContext before = context;
    const EvalResult result = evaluate_expression(expression, context);
    if (result.ok) result_is(result, expression, "difficult case must be accurate if accepted", expected, relative, absolute);
    else {
        check(numerical_refusal(result.error), expression, "difficult quadrature declines explicitly");
        if (!numerical_refusal(result.error)) std::printf("  got %s\n", eval_error_text(result.error));
        check(same_context(context, before), expression, "declined quadrature rolls back complete context");
    }
}

void smooth_analytic_integrals() {
    section = "ordinary analytic integrals";
    const CalcReal pi = std::acos(CalcReal(-1));
    paths("fnInt(1,X,0,1)", 1);
    paths("fnInt(X,X,0,1)", CalcReal(.5));
    paths("fnInt(X^2,X,0,1)", CalcReal(1) / 3);
    paths("fnInt(X^2,X,1,0)", -CalcReal(1) / 3);
    paths("fnInt(4X^3-3X^2+2X-5,X,-2,3)", 10);
    paths("fnInt(e^X,X,0,1)", std::exp(CalcReal(1)) - 1);
    paths("fnInt(e^(-X),X,0,10)", 1 - std::exp(CalcReal(-10)));
    paths("fnInt(ln(X),X,1,2)", 2 * std::log(CalcReal(2)) - 1);
    paths("fnInt(sin(X),X,0,pi)", 2);
    paths("fnInt(cos(X),X,0,pi/2)", 1);
    paths("fnInt(sin(X),X,0,180)", 360 / pi, CalcReal(1e-5), 0, true);
    paths("fnInt(1/(1+X^2),X,0,1)", pi / 4);
    paths("fnInt(sqrt(X),X,1,4)", CalcReal(14) / 3);
    paths("fnInt(abs(X),X,-1,1)", 1);
    paths("fnInt(piecewise(X,X<0,2X),X,-1,1)", CalcReal(.5));
    paths("fnInt(piecewise(1,X<.3,2),X,0,1)", CalcReal(1.7), 0, CalcReal(2e-5));
    paths("fnInt(piecewise(1/X,X!=0,0),X,1,2)", std::log(CalcReal(2)));

    // These polynomial antiderivatives are independent of any quadrature rule.
    for (int power = 1; power <= 24; ++power) {
        char expression[80]{};
        std::snprintf(expression, sizeof(expression), "fnInt(X^%d,X,0,1)", power);
        paths(expression, CalcReal(1) / CalcReal(power + 1));
        std::snprintf(expression, sizeof(expression), "fnInt(X^%d,X,-1,1)", power);
        paths(expression, power % 2 == 0 ? CalcReal(2) / CalcReal(power + 1) : CalcReal(0),
              smooth_relative, narrow ? CalcReal(2e-6) : CalcReal(2e-12));
    }

    // Every old 128-step trapezoid node lands near a sine zero here.
    accurate_or_refusal("fnInt(sin(128*pi*X)^2,X,0,1)", CalcReal(.5));
    accurate_or_refusal("fnInt(sin(256*pi*X)^2,X,0,1)", CalcReal(.5));
    accurate_or_refusal("fnInt(cos(1000X),X,0,1)", std::sin(CalcReal(1000)) / 1000);
}

void tolerance_and_structure() {
    section = "tolerance, zero width and validation";
    const char* tighter = narrow ? "fnInt(e^X,X,0,1,1e-5)" : "fnInt(e^X,X,0,1,1e-10)";
    paths(tighter, std::exp(CalcReal(1)) - 1);
    paths("fnInt(0,X,-1,1,1e-30)", 0, 0);
    // The nearest float to 1/3 misses by roughly 1e-8, and the nearest double
    // misses by roughly 2e-17. A precise working accumulator cannot remove
    // that final CalcReal rounding error from the requested tolerance.
    error_is(narrow ? "fnInt(X^2,X,0,1,1e-10)" : "fnInt(X^2,X,0,1,1e-20)", EvalError::NoConvergence);
    const char* equal[] = {"fnInt(1/0,X,2,2)", "fnInt(Z,X,2,2)", "fnInt(1e9999,X,2,2)",
                          "fnInt(i,X,2,2)", "fnInt(ln(0),X,2,2)", "fnInt(X,X,2,2,1e-20)"};
    for (const char* expression : equal) paths(expression, 0, 0);
    for (const char* expression : {"fnInt(X,X,0,1,0)", "fnInt(X,X,0,1,-1)",
         "fnInt(X,X,0,1,1e-30*i)", "fnInt(X,X,0,1,1+1e-30*i)", "fnInt(X,X,2,2,0)"})
        error_is(expression, EvalError::Domain);
    error_is("fnInt(X,X,0,1,1/0)", EvalError::DivideByZero);
    error_is("fnInt(X,X,0,1,Z)", EvalError::UnknownIdentifier);
    error_is("fnInt(X,X,0,1,1e9999)", EvalError::Overflow);
    const char* invalid[] = {"fnInt()", "fnInt(X)", "fnInt(X,X,0)", "fnInt(X,X,0,1,1e-5,2)",
        "fnInt(,X,0,1)", "fnInt(X,2,0,1)", "fnInt(X,XY,0,1)", "fnInt(1+,X,2,2)",
        "fnInt(sin(),X,2,2)", "fnInt(unknown(1),X,2,2)", "fnInt(piecewise(1),X,2,2)"};
    for (const char* expression : invalid) {
        EvalContext context = fresh_context();const EvalContext before = context;
        const EvalResult result = evaluate_expression(expression, context);
        check(!result.ok, expression, "malformed syntax/arity/variable rejected before zero-width shortcut");
        check(same_context(context, before), expression, "structural error leaves state intact");
    }
}

void singular_and_difficult_integrals() {
    section = "endpoint singularities and interior poles";
    accurate_or_refusal("fnInt(1/sqrt(X),X,0,1)", 2);
    accurate_or_refusal("fnInt(ln(X),X,0,1)", -1);
    accurate_or_refusal("fnInt(1/sqrt(1-X),X,0,1)", 2);
    accurate_or_refusal("fnInt(1/sqrt(1-X^2),X,-1,1)", std::acos(CalcReal(-1)));
    accurate_or_refusal("fnInt(X^(-.75),X,0,1)", 4);
    accurate_or_refusal("fnInt(abs(X-.3),X,0,1)", CalcReal(.29));
    error_is("fnInt(1/X,X,-1,1)", EvalError::DivideByZero);
    error_is("fnInt(1/(X-.5)^2,X,0,1)", EvalError::DivideByZero);
    const char* divergent[] = {"fnInt(1/X,X,0,1)", "fnInt(1/X^2,X,0,1)",
                               "fnInt(1/(X-.1),X,0,1)", "fnInt(1/(X-.1)^2,X,0,1)"};
    for (const char* expression : divergent) {
        EvalContext context = fresh_context();const EvalContext before = context;
        const EvalResult result = evaluate_expression(expression, context);
        check(!result.ok && (numerical_refusal(result.error) || result.error == EvalError::DivideByZero ||
                            result.error == EvalError::Overflow), expression,
              "reviewed divergent integral cannot be reported as a finite success");
        check(same_context(context, before), expression, "divergence failure preserves context");
    }
}

void scaled_intervals() {
    section = "tiny and huge finite scales";
    const CalcReal maximum = std::numeric_limits<CalcReal>::max();
    const CalcReal minimum = std::numeric_limits<CalcReal>::denorm_min();
    const CalcReal epsilon = std::numeric_limits<CalcReal>::epsilon();
    EvalContext context = fresh_context();
    const int exponent = narrow ? 120 : 1000;
    const CalcReal huge = std::ldexp(CalcReal(1), exponent);
    const CalcReal tiny = std::ldexp(CalcReal(1), -exponent);
    const struct { CalcReal lo, hi, value, expected; } exact[] = {
        {0, huge, tiny, 1}, {0, tiny, huge, 1}, {-huge, huge, tiny, 2},
        {huge, 0, tiny, -1}, {0, 1, minimum, minimum}, {0, 1, maximum, maximum},
        {0, maximum, minimum, maximum * minimum},
        {-maximum, maximum, minimum, 2 * (maximum * minimum)},
        {maximum / 2, maximum, 1 / maximum, CalcReal(.5)},
    };
    for (const auto& item : exact) {
        set_variable(context, 'A', item.lo);set_variable(context, 'B', item.hi);set_variable(context, 'C', item.value);
        const EvalContext before = context;
        const EvalResult result = evaluate_expression("fnInt(C,X,A,B)", context);
        result_is(result, "fnInt(C,X,A,B)", "finite scaled constant integral avoids intermediate overflow/underflow",
                  item.expected, 16 * epsilon, 0);
        check(same_context(context, before, false), "fnInt(C,X,A,B)", "scaled integration preserves parameters");
    }
    set_variable(context, 'A', 0);set_variable(context, 'B', minimum);set_variable(context, 'C', 1);
    const EvalResult subnormal_width = evaluate_expression("fnInt(C,X,A,B)", context);
    if (subnormal_width.ok)
        result_is(subnormal_width, "minimum subnormal interval", "a successful integral keeps the nonzero area", minimum, 0, 0);
    else check(numerical_refusal(subnormal_width.error), "minimum subnormal interval", "collapsed nodes decline explicitly");
    set_variable(context, 'A', 1);set_variable(context, 'B', std::nextafter(CalcReal(1), CalcReal(2)));
    const EvalResult adjacent = evaluate_expression("fnInt(C,X,A,B)", context);
    if (adjacent.ok) result_is(adjacent, "adjacent normal bounds", "a successful integral retains adjacent-bound area", epsilon, 0, 0);
    else check(numerical_refusal(adjacent.error), "adjacent normal bounds", "unrefinable interval declines explicitly");
    set_variable(context, 'A', -maximum);set_variable(context, 'B', maximum);set_variable(context, 'C', 1);
    const EvalContext before = context;
    const EvalResult overflow = evaluate_expression("fnInt(C,X,A,B)", context);
    check(!overflow.ok && overflow.error == EvalError::Overflow, "full finite width", "unrepresentable final area reports overflow");
    check(same_context(context, before), "full finite width", "overflow retains complete state");
}

void strict_real_and_errors() {
    section = "strict real adapters and nested error codes";
    const char* complex[] = {"fnInt(i,X,0,1)", "fnInt(X+1e-30*i,X,0,1)",
        "fnInt(1,X,1e-30*i,1)", "fnInt(1,X,0,1+1e-30*i)", "fnInt(1,X,i,i)",
        "nDeriv(X+1e-30*i,X,0)", "nDeriv(X,X,1e-30*i)",
        "fMin(X^2+1e-30*i,X,-1,1)", "fMax(-X^2+1e-30*i,X,-1,1)",
        "fMin(X^2,X,-1+1e-30*i,1)", "fMax(-X^2,X,-1,1+1e-30*i)",
        "sum(X+1e-30*i,X,1,3)", "sum(X,X,1+1e-30*i,3)"};
    for (const char* expression : complex) error_is(expression, EvalError::Domain);
    const char* zeros[] = {"fnInt(1/0,X,0,1)", "fnInt(X,X,1/0,1)",
        "nDeriv(1/0,X,0)", "nDeriv(X,X,1/0)", "fMin(1/0,X,0,1)",
        "fMax(1/0,X,0,1)", "sum(1/0,X,1,3)", "sum(X,X,1,1/0)"};
    for (const char* expression : zeros) error_is(expression, EvalError::DivideByZero);
    const char* unknown[] = {"fnInt(Z,X,0,1)", "fnInt(X,X,Z,1)", "nDeriv(Z,X,0)",
        "nDeriv(X,X,Z)", "fMin(Z,X,0,1)", "fMax(Z,X,0,1)", "sum(Z,X,1,3)"};
    for (const char* expression : unknown) error_is(expression, EvalError::UnknownIdentifier);
    const char* overflow[] = {"fnInt(1e9999,X,0,1)", "nDeriv(1e9999,X,0)",
        "fMin(1e9999,X,0,1)", "fMax(1e9999,X,0,1)", "sum(1e9999,X,1,3)"};
    for (const char* expression : overflow) error_is(expression, EvalError::Overflow);

    EvalContext context = fresh_context();set_variable(context, 'C', 1, std::numeric_limits<CalcReal>::denorm_min());
    const EvalContext before = context;
    for (const char* expression : {"fnInt(C,X,0,1)", "fnInt(1,X,0,C)", "nDeriv(C,X,0)",
         "nDeriv(X,X,C)", "fMin(C,X,-1,1)", "fMax(C,X,-1,1)", "sum(C,X,1,2)"}) {
        const EvalResult result = evaluate_expression(expression, context);
        check(!result.ok && result.error == EvalError::Domain, expression, "minimum subnormal imaginary part is never dropped");
        check(same_context(context, before), expression, "strict complex failure rolls back context");
    }
}

void purity_and_transactionality() {
    section = "pure integrands and transactional bounds";
    const char* stores[] = {"fnInt(A=X,X,0,1)", "fnInt(X->A,X,0,1)", "fnInt(A=X,X,0,0)",
        "fnInt(sum(A=Y,Y,1,2),X,0,1)", "fnInt(piecewise(sum(A=Y,Y,1,2),0,7),X,0,1)"};
    for (const char* expression : stores) error_is(expression, EvalError::Assignment);
    const char* random[] = {"fnInt(rand,X,0,1)", "fnInt(rand(),X,0,1)", "fnInt(rand,X,0,0)",
        "fnInt(randInt(1,6),X,0,1)", "fnInt(randNorm(0,1),X,0,1)",
        "fnInt(randBin(2,.5),X,0,1)", "fnInt(randIntNoRep(1,6),X,0,1)",
        "fnInt(piecewise(7,1,rand,0),X,0,1)", "fnInt(sum(rand,Y,1,2),X,0,1)",
        "fnInt(fnInt(1,Y,0,rand),X,0,1)", "piecewise(fnInt(rand,X,0,1),0,7)"};
    for (const char* expression : random) error_is(expression, EvalError::Domain);

    EvalContext context = fresh_context();EvalContext expected = context;
    const CalcReal lower = evaluate_expression("rand", expected).value;
    const std::uint32_t advanced_once = expected.rng_state;
    result_is(evaluate_expression("fnInt(X,X,A=rand,B=1,C=1e-5)", context),
              "fnInt(X,X,A=rand,B=1,C=1e-5)", "bounds and tolerance are evaluated once",
              (1 - lower * lower) / 2);
    check(context.rng_state == advanced_once && context.variables[0] == lower && context.variables[1] == 1 &&
          context.variables[2] == CalcReal(1e-5), "bounds and tolerance", "successful bound-side effects commit once");
    error_is("fnInt(1/0,X,A=rand,1)", EvalError::DivideByZero);
    error_is("fnInt(X,X,A=rand,1,0)", EvalError::Domain);
    error_is("fnInt(piecewise(1/0,X>0,1),X,A=rand-1,1)", EvalError::DivideByZero);

    // Purity applies to fnInt, not to the existing discrete summation contract.
    context = fresh_context();expected = context;
    CalcReal expected_sum = 0;
    for (int i = 0; i < 3; ++i) expected_sum += evaluate_expression("rand", expected).value;
    result_is(evaluate_expression("sum(rand,X,1,3)", context), "sum(rand,X,1,3)", "standalone sum retains RNG support", expected_sum);
    check(context.rng_state == expected.rng_state, "sum(rand,X,1,3)", "sum RNG sequence unchanged");
    result_is(evaluate_expression("sum(A=X,X,1,3)", context), "sum(A=X,X,1,3)", "standalone sum retains assignment support", 6);
    check(context.variables[0] == 3, "sum(A=X,X,1,3)", "sum publishes its final assigned value");
}

void nested_work_and_scopes() {
    section = "nested work, recursion and variable scopes";
    paths("fnInt(fnInt(X+Y,Y,0,1),X,0,1)", 1);
    paths("fnInt(fnInt(X,X,0,1),X,0,1)", CalcReal(.5));
    paths("sum(fnInt(X^2,X,0,Y),Y,1,3)", 12);
    paths("fnInt(sum(X+Y,Y,1,3),X,0,1)", CalcReal(7.5));
    paths("nDeriv(fnInt(X+Y,Y,0,1),X,2)", 1, narrow ? CalcReal(.002) : CalcReal(1e-7));
    EvalContext context = fresh_context();set_variable(context, 'X', 42, 9);
    const EvalContext before = context;
    for (int x = -3; x <= 3; ++x)
        result_is(evaluate_expression_with_x_readonly("fnInt(X+Y,Y,0,1)", context, CalcReal(x)),
                  "fnInt(X+Y,Y,0,1)", "inner Y sampling retains outer X override", CalcReal(x) + CalcReal(.5));
    check(same_context(context, before), "nested overrides", "scopes restore stored complex X and undefined Y");
    error_is("fnInt(sum(1,Y,1,10000),X,0,1)", EvalError::WorkLimit);
    error_is("fnInt(fnInt(fnInt(fnInt(X,X,0,1),X,0,1),X,0,1),X,0,1)", EvalError::WorkLimit);
    error_is("A=fnInt(sum(1,Y,1,10000),X,0,1)", EvalError::WorkLimit);
    error_is("fnInt(sum(1,Y,1,10000),X,0,1)->A", EvalError::WorkLimit);
    char nested[kExpressionCapacity]{};std::strcpy(nested, "fnInt(X,X,0,1)");
    for (int i = 0; i < 11; ++i) {
        const std::size_t length = std::strlen(nested);
        std::memmove(nested + 2, nested, length + 1);nested[0] = 'A';nested[1] = '=';
    }
    error_is(nested, EvalError::StackOverflow);
    paths("fnInt(X^2,X,0,1)", CalcReal(1) / 3);
}

void analytic_parameter_sweep() {
    section = "independent analytic parameter families";
    const auto verify = [](const char* expression, CalcReal a, CalcReal b, long double reference,
                           bool require_success) {
        EvalContext context = fresh_context();set_variable(context, 'A', a);set_variable(context, 'B', b);
        const EvalContext before = context;
        const EvalResult result = evaluate_expression(expression, context);
        const long double target = 1e-5L * std::fmax(1.L, std::fabs(reference));
        const long double rounding = 2 * std::numeric_limits<CalcReal>::epsilon() * std::fabs(reference);
        const bool accurate = result.ok && result.imag == 0 && std::isfinite(result.value) &&
                              std::fabs(static_cast<long double>(result.value) - reference) <= 1.1L * target + rounding;
        const bool correct = accurate || (!require_success && !result.ok && numerical_refusal(result.error));
        check(correct, expression, require_success ? "ordinary parameter family converges accurately" :
                                                   "difficult parameter family is accurate or explicitly declines");
        if (!correct)
            std::printf("  A=%.17g B=%.17g got %.17g (%s), analytic reference %.21Lg\n",
                        double(a), double(b), double(result.value), eval_error_text(result.error), reference);
        check(same_context(context, before, !result.ok), expression, "parameter sweep retains variables and RNG");
    };
    for (int i = -32; i <= 32; ++i) {
        const CalcReal a = CalcReal(i) / 4;
        const long double exact_a = a;
        const long double reference = i == 0 ? 2.L : 2 * std::sinh(exact_a) / exact_a;
        verify("fnInt(e^(A*X),X,-1,1)", a, 0, reference, true);
    }
    for (int i = 0; i <= 24; ++i) {
        const CalcReal a = i == 0 ? 0 : std::ldexp(CalcReal(1), i - 8);
        const long double root = std::sqrt(static_cast<long double>(a));
        const long double reference = i == 0 ? 2.L : 2 * std::atan(root) / root;
        verify("fnInt(1/(1+A*X^2),X,-1,1)", a, 0, reference, i <= 12);
    }
    for (int frequency = 1; frequency <= 256; frequency += 3) {
        const CalcReal a = CalcReal(frequency);
        const long double reference = (1 - std::cos(static_cast<long double>(a))) / a;
        verify("fnInt(sin(A*X),X,0,1)", a, 0, reference, frequency <= 16);
    }
    const long double root_pi = std::sqrt(std::acos(-1.L));
    for (CalcReal a : {CalcReal(1), CalcReal(10), CalcReal(100), CalcReal(1000), CalcReal(10000)}) {
        const long double root_a = std::sqrt(static_cast<long double>(a));
        for (CalcReal b : {CalcReal(-.25), CalcReal(0), CalcReal(.125), CalcReal(.5),
                          CalcReal(.9), CalcReal(1), CalcReal(1.25)}) {
            const long double reference = root_pi / (2 * root_a) *
                (std::erf(root_a * (1 - static_cast<long double>(b))) +
                 std::erf(root_a * static_cast<long double>(b)));
            verify("fnInt(e^(-A*(X-B)^2),X,0,1)", a, b, reference, a <= 100);
        }
    }
}

struct CallbackState {
    unsigned calls = 0;
    CalcReal lower = 0, upper = 1, value = 1, imag = 0;
    bool all_interior = true;
    unsigned fail_on = 0;
    EvalError error = EvalError::Domain;
};

EvalResult direct_sample(CalcReal x, void* user) {
    auto& state = *static_cast<CallbackState*>(user);
    ++state.calls;
    state.all_interior &= x > state.lower && x < state.upper;
    if (state.fail_on != 0 && state.calls == state.fail_on)
        return {false, 17, -3, state.error, 41};
    return {true, state.value, state.imag, EvalError::None, -1};
}

unsigned work_remaining = 0;
bool limited_work(unsigned units) {
    if (units > work_remaining) return false;
    work_remaining -= units;
    return true;
}

struct NestedState { unsigned depth, calls = 0; };
EvalResult nested_sample(CalcReal, void* user) {
    auto& state = *static_cast<NestedState*>(user);
    ++state.calls;
    if (state.depth == 0) return {true, 1, 0, EvalError::None, -1};
    NestedState child{state.depth - 1};
    return integrate_finite(nested_sample, &child, 0, 1, CalcReal(1e-5));
}

EvalResult linear_inner_sample(CalcReal y, void* user) {
    return {true, *static_cast<CalcReal*>(user) + y, 0, EvalError::None, -1};
}

EvalResult linear_outer_sample(CalcReal x, void*) {
    return integrate_finite(linear_inner_sample, &x, 0, 1, CalcReal(1e-5));
}

EvalResult oscillatory_sample(CalcReal x, void* user) {
    auto& calls = *static_cast<unsigned*>(user);
    ++calls;
    return {true, std::sin(CalcReal(10000) * x), 0, EvalError::None, -1};
}

void direct_workspace_contracts() {
    section = "direct integration callback and workspace lifecycle";
    CallbackState sample{};
    result_is(integrate_finite(direct_sample, &sample, 0, 1, CalcReal(1e-5)),
              "direct constant", "portable callback integration", 1, 0);
    check(sample.calls > 0 && sample.calls <= kIntegrationSampleLimit && sample.all_interior,
          "direct constant", "ordinary nodes are strictly interior and samples bounded");
    result_is(integrate_finite(direct_sample, &sample, 1, 0, CalcReal(1e-5)),
              "direct reversed", "reversed callback integral negates area", -1, 0);

    sample = {};
    sample.fail_on = 1;
    result_is(integrate_finite(direct_sample, &sample, 4, 4, CalcReal(1e-5)),
              "direct zero width", "equal finite bounds skip callback errors", 0, 0);
    check(sample.calls == 0, "direct zero width", "no callback at equal bounds");
    const CalcReal infinity = std::numeric_limits<CalcReal>::infinity();
    const CalcReal nan = std::numeric_limits<CalcReal>::quiet_NaN();
    const struct { CalcReal lower, upper; } invalid_ranges[] = {
        {nan, 1}, {0, infinity}, {-infinity, infinity}
    };
    for (const auto& range : invalid_ranges) {
        const EvalResult result = integrate_finite(direct_sample, &sample, range.lower, range.upper, CalcReal(1e-5));
        check(!result.ok && result.error == EvalError::Domain, "invalid direct bounds", "nonfinite bounds rejected");
    }
    for (CalcReal tolerance : {CalcReal(0), CalcReal(-1), infinity, nan}) {
        const EvalResult result = integrate_finite(direct_sample, &sample, 0, 0, tolerance);
        check(!result.ok && result.error == EvalError::Domain, "invalid direct tolerance", "invalid tolerance rejected before zero width");
    }
    check(sample.calls == 0, "invalid direct parameters", "invalid input never enters callback");
    check(integrate_finite(nullptr, nullptr, 0, 1, CalcReal(1e-5)).error == EvalError::Domain,
          "null callback", "null callback rejected");

    for (EvalError error : {EvalError::UnknownIdentifier, EvalError::DivideByZero, EvalError::Overflow,
                           EvalError::Assignment, EvalError::StackOverflow, EvalError::WorkLimit,
                           EvalError::NoConvergence}) {
        for (unsigned fail_on : {1u, 7u, 15u}) {
            sample = {};sample.error = error;sample.fail_on = fail_on;
            const EvalResult result = integrate_finite(direct_sample, &sample, 0, 1, CalcReal(1e-5));
            check(!result.ok && result.error == error && result.error_pos == 41 && result.value == 17 && result.imag == -3,
                  "direct callback failure", "callback result and position propagate unchanged");
            check(sample.calls == fail_on, "direct callback failure", "sampling stops immediately on callback failure");
            sample = {};
            result_is(integrate_finite(direct_sample, &sample, 0, 1, CalcReal(1e-5)),
                      "after direct callback failure", "failure releases workspace for next integration", 1, 0);
        }
    }
    const struct { CalcReal lower, upper; } unrefinable_ranges[] = {
        {1, std::nextafter(CalcReal(1), CalcReal(2))},
        {0, std::numeric_limits<CalcReal>::denorm_min()}
    };
    for (const auto& range : unrefinable_ranges) {
        for (EvalError error : {EvalError::UnknownIdentifier, EvalError::DivideByZero, EvalError::Overflow,
                               EvalError::Assignment, EvalError::StackOverflow, EvalError::WorkLimit,
                               EvalError::NoConvergence}) {
            sample = {};sample.error = error;sample.fail_on = 1;
            const EvalResult result = integrate_finite(direct_sample, &sample, range.lower, range.upper, CalcReal(1e-5));
            // A driver may refuse before sampling when there are no interior
            // representable points. Once it calls the callback, a global work
            // or evaluator failure must not become local nonconvergence.
            if (sample.calls == 0)
                check(!result.ok && result.error == EvalError::NoConvergence,
                      "unrefinable callback interval", "unrepresentable nodes decline before callback");
            else check(!result.ok && result.error == error && result.error_pos == 41 &&
                       result.value == 17 && result.imag == -3,
                       "unrefinable callback interval", "invoked callback errors remain intact at rounded endpoints");
        }
    }
    for (CalcReal value : {infinity, -infinity, nan}) {
        sample = {};sample.value = value;
        const EvalResult result = integrate_finite(direct_sample, &sample, 0, 1, CalcReal(1e-5));
        check(!result.ok && result.error == EvalError::Overflow, "nonfinite callback value", "invalid real result is an explicit overflow");
    }
    sample = {};sample.imag = std::numeric_limits<CalcReal>::denorm_min();
    check(integrate_finite(direct_sample, &sample, 0, 1, CalcReal(1e-5)).error == EvalError::Domain,
          "complex callback value", "minimum nonzero imaginary component rejected");
    for (unsigned available : {0u, 3u, 14u, 15u}) {
        sample = {};work_remaining = available;
        const EvalResult result = integrate_finite(direct_sample, &sample, 0, 1, CalcReal(1e-5), limited_work);
        check(!result.ok && result.error == EvalError::WorkLimit, "direct work limit", "work denial reports the global work error");
        check(sample.calls <= available, "direct work limit", "samples respect available work");
    }
    result_is(integrate_finite(linear_outer_sample, nullptr, 0, 1, CalcReal(1e-5)),
              "direct nested integration", "nested owner panels retain independent samples", 1);
    for (unsigned repeat = 0; repeat < 20; ++repeat) {
        NestedState nested{64};
        const EvalResult exhausted = integrate_finite(nested_sample, &nested, 0, 1, CalcReal(1e-5));
        check(!exhausted.ok && exhausted.error == EvalError::NoConvergence,
              "direct nested owner exhaustion", "bounded workspace refusal propagates");
        sample = {};
        result_is(integrate_finite(direct_sample, &sample, 0, 1, CalcReal(1e-5)),
                  "after owner exhaustion", "all leases are released after deep callback failure", 1, 0);
    }
    unsigned calls = 0;
    const EvalResult difficult = integrate_finite(oscillatory_sample, &calls, 0, 1, CalcReal(1e-8));
    const CalcReal reference = (1 - std::cos(CalcReal(10000))) / 10000;
    if (difficult.ok) result_is(difficult, "direct oscillatory integration", "accepted result meets requested accuracy", reference, 0, CalcReal(1e-8));
    else check(difficult.error == EvalError::NoConvergence, "direct oscillatory integration", "local resource/refinement exhaustion is explicit");
    check(calls <= kIntegrationSampleLimit, "direct oscillatory integration", "local sample cap holds without evaluator work hook");
    sample = {};
    result_is(integrate_finite(direct_sample, &sample, 0, 1, CalcReal(1e-5)),
              "after difficult quadrature", "subdivision workspace released", 1, 0);
}
}  // namespace

int main() {
    smooth_analytic_integrals();
    tolerance_and_structure();
    singular_and_difficult_integrals();
    scaled_intervals();
    strict_real_and_errors();
    purity_and_transactionality();
    nested_work_and_scopes();
    analytic_parameter_sweep();
    direct_workspace_contracts();
    std::printf("%d independent calculus checks, %d failures (%s)\n", checks, failures, narrow ? "float" : "double");
    return failures ? 1 : 0;
}
