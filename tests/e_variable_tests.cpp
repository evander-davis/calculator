#include "calc/calculator.hpp"

#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <limits>

namespace {
using calc::CalcReal;
using calc::EvalContext;
using calc::EvalError;
using calc::EvalResult;
constexpr bool kFloat = sizeof(CalcReal) == sizeof(float);
constexpr CalcReal kEuler = CalcReal(2.7182818284590452353602874713527);
constexpr double kTolerance = kFloat ? 2e-6 : 2e-13;
constexpr int kE = 'E' - 'A';
constexpr int kX = 'X' - 'A';
int checks = 0;
int failures = 0;

void check(bool good, const char* label) {
    ++checks;
    if (!good) { ++failures; std::printf("FAIL: %s\n", label); }
}

void matches(EvalResult result, CalcReal value, CalcReal imag, double tolerance, const char* label) {
    const bool good = result.ok && std::isfinite(result.value) && std::isfinite(result.imag) &&
        std::fabs(double(result.value) - double(value)) <= tolerance &&
        std::fabs(double(result.imag) - double(imag)) <= tolerance;
    check(good, label);
    if (!good) std::printf("  got %.17g %+.17gi (%s), expected %.17g %+.17gi\n",
        double(result.value), double(result.imag), calc::eval_error_text(result.error), double(value), double(imag));
}

bool same_context(const EvalContext& a, const EvalContext& b) {
    if (a.ans != b.ans || a.ans_imag != b.ans_imag || a.degree_mode != b.degree_mode || a.rng_state != b.rng_state)
        return false;
    for (int i = 0; i < 26; ++i) {
        if (a.variables[i] != b.variables[i] || a.variable_imag[i] != b.variable_imag[i] ||
            a.variable_valid[i] != b.variable_valid[i]) return false;
    }
    return true;
}

void paths(const char* expression, const EvalContext& initial, CalcReal value, CalcReal imag = 0,
           double tolerance = 0, bool can_compile = true) {
    EvalContext context = initial;
    matches(calc::evaluate_expression(expression, context), value, imag, tolerance, expression);
    matches(calc::evaluate_expression(expression, context), value, imag, tolerance, "cached evaluation");
    const auto saved = context;
    matches(calc::evaluate_expression_with_x_readonly(expression, context, initial.variables[kX]),
            value, imag, tolerance, "readonly evaluation");
    check(same_context(context, saved), "readonly evaluation preserves context");
    calc::CompiledExpression compiled{};
    check(calc::compile_expression(expression, compiled) == can_compile, "compilation or numerical fallback policy");
    if (can_compile && compiled.valid) {
        matches(calc::evaluate_compiled_with_x_readonly(compiled, context, initial.variables[kX]),
                value, imag, tolerance, "compiled evaluation");
        check(same_context(context, saved), "compiled evaluation preserves context");
    }
}

void fails(const char* expression, EvalContext& context, EvalError expected) {
    const auto saved = context;
    for (int path = 0; path < 3; ++path) {
        const auto result = path == 0 ? calc::evaluate_expression(expression, context) :
            path == 1 ? calc::evaluate_expression_with_x(expression, context, 7) :
                        calc::evaluate_expression_with_x_readonly(expression, context, 7);
        check(!result.ok && result.error == expected, expression);
        check(same_context(context, saved), "failed evaluation rolls back complete context");
    }
}

void letters_and_constants() {
    EvalContext context{};
    calc::eval_context_init(context);
    fails("E", context, EvalError::UnknownIdentifier);
    paths("e", context, kEuler);
    paths("i", context, 0, 1);
    for (int i = 0; i < 26; ++i) {
        char expression[32]{};
        std::snprintf(expression, sizeof(expression), "%c=%d", 'A' + i, i + 10);
        matches(calc::evaluate_expression(expression, context), CalcReal(i + 10), 0, 0, expression);
        check(context.variable_valid[i] && context.variables[i] == CalcReal(i + 10), "all 26 assignment targets store");
    }
    for (int i = 0; i < 26; ++i) {
        const char expression[2] = {static_cast<char>('A' + i), '\0'};
        paths(expression, context, CalcReal(i + 10));
    }
    paths("e", context, kEuler);
    paths("i", context, 0, 1);
    paths("E-e", context, CalcReal(14) - kEuler);
    paths("E==14 and I==18", context, 1);
    paths("E!=e", context, 1);
    paths("LN(e)", context, 1, 0, kTolerance);
    paths("sIn(0)+CoS(0)", context, 1);
    paths("NoRmAlPdF(E,E,1)", context, CalcReal(1 / std::sqrt(2 * std::acos(-1.))), 0, kTolerance);

    context.variables[kE] = CalcReal(1.25);
    context.variable_imag[kE] = CalcReal(-2.5);
    paths("E", context, CalcReal(1.25), CalcReal(-2.5));
    paths("E+0i", context, CalcReal(1.25), CalcReal(-2.5));
    paths("E*E", context, CalcReal(-4.6875), CalcReal(-6.25));
    paths("E==1.25-2.5i", context, 1);
    paths("e", context, kEuler);
    for (CalcReal value : {std::numeric_limits<CalcReal>::denorm_min(), std::numeric_limits<CalcReal>::min(),
                          std::numeric_limits<CalcReal>::max(), -std::numeric_limits<CalcReal>::max()}) {
        context.variables[kE] = value;
        context.variable_imag[kE] = 0;
        paths("E", context, value);  // Exact comparisons catch a lost subnormal.
        paths("E+0i", context, value);
    }
}

void compiled_binding() {
    EvalContext context{};
    calc::eval_context_init(context);
    context.variables[kE] = 7;
    context.variable_valid[kE] = true;
    context.variables[kX] = 99;
    calc::CompiledExpression compiled{};
    check(calc::compile_expression("E+X", compiled) && compiled.real_fast_path, "E compiles as a runtime real variable");
    matches(calc::evaluate_compiled_with_x_readonly(compiled, context, 2), 9, 0, 0, "compiled E and graph X override");
    context.variables[kE] = 11;
    matches(calc::evaluate_compiled_with_x_readonly(compiled, context, -3), 8, 0, 0, "compiled E is late-bound");
    context.variable_imag[kE] = 4;
    matches(calc::evaluate_compiled_with_x_readonly(compiled, context, 2), 13, 4, 0, "compiled real candidate falls back for complex E");
    context.variable_valid[kE] = false;
    const auto missing = calc::evaluate_compiled_with_x_readonly(compiled, context, 2);
    check(!missing.ok && missing.error == EvalError::UnknownIdentifier, "compiled missing E is not Euler constant");
    context.variable_valid[kE] = true;
    matches(calc::evaluate_compiled_with_x_readonly(compiled, context, 2), 13, 4, 0, "compiled lookup recovers after missing E");
    check(calc::compile_expression("E+i", compiled) && !compiled.real_fast_path, "literal i forces compiled complex path");
    matches(calc::evaluate_compiled_with_x_readonly(compiled, context, 2), 11, 5, 0, "compiled complex path reads E");
    check(calc::compile_expression("e", compiled) && compiled.real_fast_path, "lowercase e compiles as a constant");
    context.variable_valid[kE] = false;
    matches(calc::evaluate_compiled_with_x_readonly(compiled, context, 2), kEuler, 0, 0, "compiled Euler constant ignores E validity");
}

void scientific_literals() {
    EvalContext context{};
    calc::eval_context_init(context);
    context.variables[kE] = 7;
    context.variable_valid[kE] = true;
    struct Literal { const char* text; CalcReal value; };
    const Literal literals[] = {
        {"1E3", 1000}, {"1e3", 1000}, {"1E+3", 1000}, {"1e+3", 1000},
        {"1E-3", CalcReal(.001)}, {"1e-3", CalcReal(.001)}, {".5E+2", 50}, {"1.e2", 100},
        {"2E+3", 2000}, {"2e-3", CalcReal(.002)}, {"1E-9999", 0}, {"1e-9999", 0},
        {"1E3+E", 1007}, {"1e3+E", 1007}, {"2*E+3", 17}, {"2E", 14}, {"E2", 14},
        {"2E+X", 14}, {"2E-X", 14}, {"2e", CalcReal(2) * kEuler}, {"e2", CalcReal(2) * kEuler},
    };
    for (const auto& literal : literals) paths(literal.text, context, literal.value);
    paths("1E3i+E", context, 7, 1000);
    paths("1e-3i+E", context, 7, CalcReal(.001));
    const char* minimum = kFloat ? "1.401298464324817E-45" : "4.9406564584124654E-324";
    const char* normal = kFloat ? "1.1754943508222875E-38" : "2.2250738585072014E-308";
    const char* maximum = kFloat ? "3.4028234663852886E38" : "1.7976931348623157E308";
    paths(minimum, context, std::numeric_limits<CalcReal>::denorm_min());
    paths(normal, context, std::numeric_limits<CalcReal>::min());
    paths(maximum, context, std::numeric_limits<CalcReal>::max());
    fails("1E9999", context, EvalError::Overflow);
    fails("1e9999", context, EvalError::Overflow);
    paths("piecewise(1E9999,0,E)", context, 7, 0, 0, false);
    paths("piecewise(1e9999,0,E)", context, 7, 0, 0, false);
}

void numerical_scopes() {
    EvalContext context{};
    calc::eval_context_init(context);
    for (int i = 0; i < 26; ++i) {
        context.variables[i] = CalcReal(i + 20);
        context.variable_imag[i] = i == kX ? 0 : 3;
        context.variable_valid[i] = true;
    }
    for (int i = 0; i < 26; ++i) {
        char expression[64]{};
        std::snprintf(expression, sizeof(expression), "sum(%c,%c,1,3)", 'A' + i, 'A' + i);
        paths(expression, context, 6, 0, 0, false);
    }
    paths("fnInt(E,E,0,1)", context, CalcReal(.5), 0, kTolerance, false);
    paths("nDeriv(E^2,E,3,1)", context, 6, 0, kTolerance, false);
    paths("nDeriv(E^2,E,3)", context, 6, 0, kFloat ? .006 : 6e-8, false);
    paths("fMin((E-2)^2,E,0,4)", context, 2, 0, 1e-5, false);
    paths("fMax(-(E-1)^2,E,-1,3)", context, 1, 0, 1e-5, false);
    paths("sum(e,E,1,3)", context, CalcReal(3) * kEuler, 0, 3 * kTolerance, false);
    paths("sum(sum(E+Y,Y,1,2),E,1,3)", context, 21, 0, 0, false);
    paths("sum(sum(E,E,1,2)+E,E,3,4)", context, 13, 0, 0, false);
    paths("fnInt(sum(E+Y,Y,1,2),E,0,1)", context, 4, 0, kTolerance, false);
    paths("sum(nDeriv(E^2,E,Y,1),Y,1,3)", context, 12, 0, kTolerance, false);
    paths("SuM(E,E,1,3)", context, 6, 0, 0, false);
    paths("FnInT(E,E,0,1)", context, CalcReal(.5), 0, kTolerance, false);
    const auto saved = context;
    matches(calc::evaluate_expression_with_x_readonly("sum(sum(E+X,E,1,2),Y,1,3)", context, 7),
            51, 0, 0, "nested E retains the outer graph X override");
    check(same_context(context, saved), "nested local E preserves stored complex variables");

    context.variables[kE] = 2;
    context.variable_imag[kE] = 0;
    paths("sum(E,E,E,E+2)", context, 9, 0, 0, false);
    paths("fnInt(E,E,0,E)", context, 2, 0, kTolerance, false);
    paths("nDeriv(E^2,E,E,1)", context, 4, 0, kTolerance, false);
    paths("fMin((E-2)^2,E,0,E+2)", context, 2, 0, 1e-5, false);
    paths("sum(E,e,1,3)", context, 6, 0, 0, false);  // Target normalization is unchanged.
    paths("sum(e,e,1,3)", context, CalcReal(3) * kEuler, 0, 3 * kTolerance, false);
    paths("piecewise(fnInt(E,E,0,1),0,9)", context, 9, 0, 0, false);
    context.variable_valid[kE] = false;
    paths("piecewise(E,0,7)", context, 7, 0, 0, false);
    paths("piecewise(7,1,E)", context, 7, 0, 0, false);
    paths("sum(piecewise(E,E<2,2E),E,1,3)", context, 11, 0, 0, false);
    fails("piecewise(E,1,7)", context, EvalError::UnknownIdentifier);
    fails("piecewise(7,E,8)", context, EvalError::UnknownIdentifier);
    fails("fnInt(E,Y,0,1)", context, EvalError::UnknownIdentifier);
    fails("piecewise(7,1,E+)", context, EvalError::UnexpectedToken);
}

void stores_and_rollback() {
    EvalContext context{};
    calc::eval_context_init(context);
    matches(calc::evaluate_expression("E=7", context), 7, 0, 0, "E assignment");
    check(context.variable_valid[kE] && context.variables[kE] == 7 && context.ans == 7, "E assignment commits variable and Ans");
    matches(calc::evaluate_expression("E=E+1", context), 8, 0, 0, "E reads its prior stored value");
    matches(calc::evaluate_expression("9->E", context), 9, 0, 0, "store arrow targets E");
    matches(calc::evaluate_expression("e=4", context), 4, 0, 0, "legacy lowercase assignment target normalizes to E");
    paths("E", context, 4);
    paths("e", context, kEuler);
    matches(calc::evaluate_expression("5->e", context), 5, 0, 0, "legacy lowercase store target normalizes to E");
    paths("E", context, 5);
    matches(calc::evaluate_expression("E=3+4i", context), 3, 4, 0, "complex E assignment");
    paths("E", context, 3, 4);
    fails("E=rand+1/0", context, EvalError::DivideByZero);
    fails("rand+1/0->E", context, EvalError::DivideByZero);
    fails("E=piecewise(E,0,1/0)", context, EvalError::DivideByZero);
    fails("fnInt(E=1,E,0,1)", context, EvalError::Assignment);
    fails("piecewise(7,1,E=9)", context, EvalError::Assignment);
    context.variable_imag[kE] = 0;
    fails("sum(E=E+1,X,1,2)+1/0", context, EvalError::DivideByZero);
    fails("E=sum(sum(1,Y,1,10000),E,1,10000)", context, EvalError::WorkLimit);
    matches(calc::evaluate_expression("E", context), 3, 0, 0, "E recovers after shared work exhaustion");
    const auto saved = context;
    matches(calc::evaluate_expression_with_x_readonly("E=E+X", context, 7), 10, 0, 0, "readonly E assignment computes locally");
    check(same_context(context, saved), "readonly E assignment never commits");
    matches(calc::evaluate_expression_with_x("E=E+X", context, 7), 10, 0, 0, "mutable X override stores E");
    check(context.variables[kE] == 10 && context.variables[kX] == saved.variables[kX], "E store preserves stored graph X");
    const auto final = context;
    paths("E==10", context, 1);
    check(same_context(context, final), "read-only test helper retains the caller's E state");
}
}  // namespace

int main() {
    letters_and_constants();
    compiled_binding();
    scientific_literals();
    numerical_scopes();
    stores_and_rollback();
    std::printf("E variable tests: %d checks, %d failures (%s)\n", checks, failures, kFloat ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
