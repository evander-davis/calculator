#include "calc/calculator.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>

namespace {
using calc::CalcReal;
using calc::EvalContext;
using calc::EvalError;
using calc::EvalResult;
constexpr bool kFloat = sizeof(CalcReal) == sizeof(float);
constexpr double kRelativeTolerance = 8 * double(std::numeric_limits<CalcReal>::epsilon());
const char* const names[] = {"sinh", "cosh", "tanh", "asinh", "acosh", "atanh"};
int checks = 0;
int failures = 0;

void check(bool good, const char* label) {
    ++checks;
    if (!good) { ++failures; std::printf("FAIL: %s\n", label); }
}

void matches(EvalResult result, CalcReal expected, const char* label, bool exact = false) {
    const bool good = result.ok && result.imag == 0 && std::isfinite(result.value) &&
        (exact || expected == 0 ? result.value == expected :
         result.value != 0 && std::fabs((double(result.value) - double(expected)) / double(expected)) <= kRelativeTolerance);
    check(good, label);
    if (!good) std::printf("  got %.17g %+.17gi (%s), expected %.17g\n", double(result.value), double(result.imag),
                          calc::eval_error_text(result.error), double(expected));
}

bool same_context(const EvalContext& a, const EvalContext& b) {
    // Compare fields individually, including nonfinite test inputs, without
    // making object padding part of the test's persistence contract.
    return std::memcmp(a.variables, b.variables, sizeof(a.variables)) == 0 &&
        std::memcmp(a.variable_imag, b.variable_imag, sizeof(a.variable_imag)) == 0 &&
        std::memcmp(a.variable_valid, b.variable_valid, sizeof(a.variable_valid)) == 0 &&
        std::memcmp(&a.ans, &b.ans, sizeof(a.ans)) == 0 &&
        std::memcmp(&a.ans_imag, &b.ans_imag, sizeof(a.ans_imag)) == 0 &&
        a.degree_mode == b.degree_mode && a.rng_state == b.rng_state;
}

void expression_paths(const char* expression, const EvalContext& initial, CalcReal expected,
                      bool exact = false, bool can_compile = true) {
    EvalContext context = initial;
    matches(calc::evaluate_expression(expression, context), expected, expression, exact);
    matches(calc::evaluate_expression(expression, context), expected, "cached hyperbolic", exact);
    const auto saved = context;
    matches(calc::evaluate_expression_with_x_readonly(expression, context, initial.variables['X' - 'A']),
            expected, "readonly hyperbolic", exact);
    check(same_context(context, saved), "readonly hyperbolic preserves context");
    calc::CompiledExpression compiled{};
    check(calc::compile_expression(expression, compiled) == can_compile, "hyperbolic compile/fallback policy");
    if (can_compile && compiled.valid) {
        matches(calc::evaluate_compiled_with_x_readonly(compiled, context, initial.variables['X' - 'A']),
                expected, "compiled hyperbolic", exact);
        check(same_context(context, saved), "compiled hyperbolic preserves context");
    }
}

void unary_paths(const char* name, CalcReal argument, CalcReal expected, bool exact = false) {
    for (bool degrees : {false, true}) {
        EvalContext context{};
        calc::eval_context_init(context);
        context.variables[0] = argument;
        context.variable_valid[0] = true;
        context.degree_mode = degrees;
        char expression[48]{};
        std::snprintf(expression, sizeof(expression), "%s(A)", name);
        expression_paths(expression, context, expected, exact);
        calc::CompiledExpression compiled{};
        check(calc::compile_expression(expression, compiled) && compiled.real_fast_path,
              "scalar hyperbolic supports compiled real path");
        std::snprintf(expression, sizeof(expression), "%s(A+0i)", name);
        expression_paths(expression, context, expected, exact);
        check(calc::compile_expression(expression, compiled) && !compiled.real_fast_path,
              "zero-imaginary expression exercises compiled complex RPN");
    }
}

void error_paths(const char* expression, const EvalContext& initial, EvalError error, bool can_compile = true) {
    EvalContext context = initial;
    for (int path = 0; path < 3; ++path) {
        const auto result = path == 0 ? calc::evaluate_expression(expression, context) :
            path == 1 ? calc::evaluate_expression_with_x(expression, context, 2) :
                        calc::evaluate_expression_with_x_readonly(expression, context, 2);
        check(!result.ok && result.error == error, expression);
        check(same_context(context, initial), "hyperbolic error rolls back all context fields");
    }
    calc::CompiledExpression compiled{};
    check(calc::compile_expression(expression, compiled) == can_compile, "error expression compile policy");
    if (can_compile && compiled.valid) {
        const auto result = calc::evaluate_compiled_with_x_readonly(compiled, context, 2);
        check(!result.ok && result.error == error, "compiled hyperbolic error agrees");
        check(same_context(context, initial), "compiled hyperbolic error preserves context");
    }
}

void reference_values() {
    // Independently calculated from exact binary input values with 110-digit
    // Python Decimal exp/ln/sqrt, then rounded to the active CalcReal type.
    struct Reference { const char* name; double argument; double expected; };
    const Reference references[] = {
        {"sinh", .125, .12532577524111545698205754229137156817},
        {"sinh", .5, .52109530549374736162242562641149155910},
        {"sinh", 1, 1.17520119364380145688238185059560081515},
        {"sinh", 2, 3.62686040784701876766821398280126170488},
        {"sinh", 10, 11013.2328747033933772365245548463644029},
        {"cosh", .125, 1.00782267782571085984694968552042230439},
        {"cosh", .5, 1.12762596520638078522622516140267201254},
        {"cosh", 1, 1.54308063481524377847790562075706168260},
        {"cosh", 2, 3.76219569108363145956221347777374610829},
        {"cosh", 10, 11013.2329201033231397213760904378799634},
        {"tanh", .125, .12435300177159620805464727580589270767},
        {"tanh", .5, .46211715726000975850231848364367254873},
        {"tanh", 1, .76159415595576488811945828260479359041},
        {"tanh", 2, .96402758007581688394641372410092315025},
        {"tanh", 10, .99999999587769276361959283713827574105},
        {"asinh", .125, .12467674692144274392571953770500942151},
        {"asinh", .5, .48121182505960344749775891342436842313},
        {"asinh", 1, .88137358701954302523260932497979230902},
        {"asinh", 2, 1.44363547517881034249327674027310526940},
        {"asinh", 10, 2.99822295029796973884659553759645347660},
        {"acosh", 1, 0},
        {"acosh", 1.125, .49493292309452690588956309957671857850},
        {"acosh", 1.5, .96242365011920689499551782684873684627},
        {"acosh", 2, 1.31695789692481670862504634730796844402},
        {"acosh", 10, 2.99322284612638089791266771377418291308},
        {"atanh", .125, .12565721414045303884256886520093583982},
        {"atanh", .5, .54930614433405484569762261846126285232},
        {"atanh", .75, .97295507452765665255267637172158986481},
        {"atanh", .875, 1.35402510055110503299800228507435667208},
    };
    for (const auto& reference : references) {
        unary_paths(reference.name, CalcReal(reference.argument), CalcReal(reference.expected));
        if (std::strcmp(reference.name, "acosh") != 0)
            unary_paths(reference.name, CalcReal(-reference.argument),
                        CalcReal(std::strcmp(reference.name, "cosh") == 0 ? reference.expected : -reference.expected));
    }
}

void extremes() {
    const CalcReal denormal = std::numeric_limits<CalcReal>::denorm_min();
    for (CalcReal tiny : {denormal, std::numeric_limits<CalcReal>::min() / 2, std::numeric_limits<CalcReal>::min()}) {
        for (const char* name : {"sinh", "tanh", "asinh", "atanh"}) {
            unary_paths(name, tiny, tiny, true);
            unary_paths(name, -tiny, -tiny, true);
        }
        unary_paths("cosh", tiny, 1, true);
    }
    for (const char* name : {"sinh", "tanh", "asinh", "atanh"}) unary_paths(name, 0, 0, true);
    unary_paths("cosh", 0, 1, true);
    unary_paths("acosh", 1, 0, true);
    unary_paths("acosh", std::nextafter(CalcReal(1), CalcReal(2)),
                kFloat ? CalcReal(.0004882812451493617206486388134172713) : CalcReal(2.1073424255447015503547803751828e-8));
    const CalcReal near_one = std::nextafter(CalcReal(1), CalcReal(0));
    const CalcReal inverse_edge = kFloat ? CalcReal(8.6643397420981549518231359315658668)
                                        : CalcReal(18.714973875118523326509691663741853);
    unary_paths("atanh", near_one, inverse_edge);
    unary_paths("atanh", -near_one, -inverse_edge);
    const CalcReal maximum = std::numeric_limits<CalcReal>::max();
    const CalcReal inverse_large = kFloat ? CalcReal(89.415986232628298363075408681772219)
                                         : CalcReal(710.47586007394394204164062203211532);
    unary_paths("asinh", maximum, inverse_large);
    unary_paths("asinh", -maximum, -inverse_large);
    unary_paths("acosh", maximum, inverse_large);
    unary_paths("tanh", maximum, 1, true);
    unary_paths("tanh", -maximum, -1, true);
    const CalcReal large_argument = kFloat ? CalcReal(89) : CalcReal(710);
    const CalcReal large_result = kFloat ? CalcReal(2.2448064095871726231421227898226581e38)
                                        : CalcReal(1.116997383080855515626822229058405e308);
    unary_paths("sinh", large_argument, large_result);
    unary_paths("sinh", -large_argument, -large_result);
    unary_paths("cosh", large_argument, large_result);
    unary_paths("cosh", -large_argument, large_result);
}

void invalid_inputs() {
    EvalContext context{};
    calc::eval_context_init(context);
    context.ans = 17; context.ans_imag = -3;
    context.variable_valid[0] = true;
    for (const char* name : names) {
        char expression[48]{};
        std::snprintf(expression, sizeof(expression), "%s()", name);
        error_paths(expression, context, EvalError::UnexpectedToken, false);
        std::snprintf(expression, sizeof(expression), "%s(1,2)", name);
        error_paths(expression, context, EvalError::UnexpectedToken, false);
        std::snprintf(expression, sizeof(expression), "%s(A)", name);
        for (CalcReal imaginary : {CalcReal(1), CalcReal(-1), std::numeric_limits<CalcReal>::denorm_min()}) {
            context.variables[0] = CalcReal(.5);
            context.variable_imag[0] = imaginary;
            error_paths(expression, context, EvalError::Domain);
        }
        context.variable_imag[0] = 0;
        for (CalcReal nonfinite : {std::numeric_limits<CalcReal>::infinity(), -std::numeric_limits<CalcReal>::infinity(),
                                  std::numeric_limits<CalcReal>::quiet_NaN()}) {
            context.variables[0] = nonfinite;
            error_paths(expression, context, EvalError::Domain);
        }
        context.variables[0] = 0;
        std::snprintf(expression, sizeof(expression), "%s(1/0)", name);
        error_paths(expression, context, EvalError::DivideByZero);
    }
    for (CalcReal invalid : {CalcReal(-1), CalcReal(0), std::nextafter(CalcReal(1), CalcReal(0))}) {
        context.variables[0] = invalid;
        error_paths("acosh(A)", context, EvalError::Domain);
    }
    for (CalcReal invalid : {CalcReal(-2), CalcReal(-1), CalcReal(1), CalcReal(2),
                            std::nextafter(CalcReal(1), CalcReal(2))}) {
        context.variables[0] = invalid;
        error_paths("atanh(A)", context, EvalError::Domain);
    }
    for (CalcReal large : {kFloat ? CalcReal(90) : CalcReal(711), std::numeric_limits<CalcReal>::max()}) {
        context.variables[0] = large;
        error_paths("sinh(A)", context, EvalError::Overflow);
        error_paths("cosh(A)", context, EvalError::Overflow);
        context.variables[0] = -large;
        error_paths("sinh(A)", context, EvalError::Overflow);
        error_paths("cosh(A)", context, EvalError::Overflow);
    }
}

void integration_and_state() {
    EvalContext context{};
    calc::eval_context_init(context);
    expression_paths("SiNh(.5)", context, CalcReal(.52109530549374736162242562641149));
    expression_paths("CoSh(1)", context, CalcReal(1.5430806348152437784779056207571));
    expression_paths("TaNh(.5)", context, CalcReal(.46211715726000975850231848364367));
    expression_paths("aSiNh(1)", context, CalcReal(.88137358701954302523260932497979));
    expression_paths("aCoSh(2)", context, CalcReal(1.31695789692481670862504634730797));
    expression_paths("aTaNh(.5)", context, CalcReal(.54930614433405484569762261846126));
    expression_paths("2sinh(.5)", context, CalcReal(1.042190610987494723244851252823));
    expression_paths("asinh(sinh(.5))", context, CalcReal(.5));
    expression_paths("acosh(cosh(1))", context, 1);
    expression_paths("atanh(tanh(.5))", context, CalcReal(.5));
    expression_paths("piecewise(acosh(0),0,sinh(0))", context, 0, true, false);
    expression_paths("sum(cosh(0),X,1,3)", context, 3, true, false);
    expression_paths("fnInt(cosh(X),X,0,1)", context, CalcReal(1.1752011936438014568823818505956), false, false);
    expression_paths("nDeriv(sinh(X),X,0,1)", context, CalcReal(1.1752011936438014568823818505956), false, false);
    expression_paths("fMin(cosh(X),X,-1,1,.001)", context, 0, true, false);
    expression_paths("normalpdf(0)+geometcdf(.5,1)", context, CalcReal(.89894228040143267793994605993438));
    error_paths("piecewise(7,1,sinh())", context, EvalError::UnexpectedToken, false);
    error_paths("fnInt(sinh(rand),X,0,1)", context, EvalError::Domain, false);
    error_paths("fnInt(sinh(A=1),X,0,1)", context, EvalError::Assignment, false);
    error_paths("sum(sum(cosh(0),Y,1,10000),X,1,10000)", context, EvalError::WorkLimit, false);
    expression_paths("sinh(0)", context, 0, true);
    const auto stored = calc::evaluate_expression("E=sinh(1)", context);
    matches(stored, CalcReal(1.1752011936438014568823818505956), "hyperbolic result stores normally");
    check(context.variable_valid['E' - 'A'] && context.variables['E' - 'A'] == stored.value && context.ans == stored.value,
          "hyperbolic assignment commits E and Ans");
    error_paths("E=sinh(rand)+1/0", context, EvalError::DivideByZero, false);
    error_paths("E=atanh(1)", context, EvalError::Domain, false);
    error_paths("E=sinh(1000)", context, EvalError::Overflow, false);
    calc::CompiledExpression compiled{};
    check(calc::compile_expression("sinh(X)", compiled) && compiled.real_fast_path, "hyperbolic graph compiles");
    matches(calc::evaluate_compiled_with_x_readonly(compiled, context, CalcReal(.5)),
            CalcReal(.52109530549374736162242562641149), "compiled graph samples X override");
}
}  // namespace

int main() {
    reference_values();
    extremes();
    invalid_inputs();
    integration_and_state();
    std::printf("Hyperbolic tests: %d checks, %d failures (%s)\n", checks, failures, kFloat ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
