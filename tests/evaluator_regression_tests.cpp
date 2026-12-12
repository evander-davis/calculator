#include "calc/calculator.hpp"

#include <cmath>
#include <complex>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <limits>

namespace {

using calc::CalcReal;
using calc::EvalError;

int g_checks = 0;
int g_failures = 0;
constexpr CalcReal kTolerance = sizeof(CalcReal) == sizeof(float) ? CalcReal(3e-5) : CalcReal(2e-12);

void check(bool condition, const char* expression, const char* path) {
    ++g_checks;
    if (!condition) {
        std::printf("FAIL [%s]: %s\n", path, expression);
        ++g_failures;
    }
}

bool close(CalcReal actual, CalcReal expected, CalcReal tolerance = kTolerance) {
    return std::isfinite(actual) && std::fabs(actual - expected) <= tolerance * std::fmax(CalcReal(1), std::fabs(expected));
}

void check_value(calc::EvalResult result, const char* expression, const char* path, CalcReal expected, CalcReal imag) {
    const bool matches = result.ok && close(result.value, expected) && close(result.imag, imag);
    check(matches, expression, path);
    if (!matches) {
        std::printf("  got %.17g + %.17gi (%s); expected %.17g + %.17gi\n",
                    static_cast<double>(result.value), static_cast<double>(result.imag), calc::eval_error_text(result.error),
                    static_cast<double>(expected), static_cast<double>(imag));
    }
}

void expect_value(const char* expression, CalcReal expected, CalcReal imag = 0, bool degrees = false) {
    calc::EvalContext context{};
    calc::eval_context_init(context);
    context.degree_mode = degrees;
    check_value(calc::evaluate_expression(expression, context), expression, "generic", expected, imag);
    check_value(calc::evaluate_expression(expression, context), expression, "cached", expected, imag);
    calc::CompiledExpression compiled{};
    check(calc::compile_expression(expression, compiled), expression, "compile");
    if (compiled.valid) {
        check_value(calc::evaluate_compiled_with_x_readonly(compiled, context, 0), expression, "compiled", expected, imag);
    }
}

void expect_error(const char* expression, EvalError error, bool syntax = false, bool degrees = false) {
    calc::EvalContext context{};
    calc::eval_context_init(context);
    context.ans = CalcReal(123);
    context.ans_imag = CalcReal(4);
    context.degree_mode = degrees;
    const calc::EvalResult result = calc::evaluate_expression(expression, context);
    check(!result.ok && result.error == error, expression, "error");
    check(context.ans == CalcReal(123) && context.ans_imag == CalcReal(4), expression, "failed expression preserves Ans");
    calc::CompiledExpression compiled{};
    const bool compiled_ok = calc::compile_expression(expression, compiled);
    check(syntax ? !compiled_ok : compiled_ok, expression, "error compilation");
    if (compiled_ok) {
        const calc::EvalResult compiled_result = calc::evaluate_compiled_with_x_readonly(compiled, context, 0);
        check(!compiled_result.ok && compiled_result.error == error, expression, "compiled error");
    }
}

void expect_special(const char* expression, CalcReal expected) {
    calc::EvalContext context{};
    calc::eval_context_init(context);
    check_value(calc::evaluate_expression(expression, context), expression, "numeric function", expected, 0);
}

void expect_exact_literal(const char* expression, CalcReal expected) {
    calc::EvalContext context{};
    calc::eval_context_init(context);
    calc::EvalResult result = calc::evaluate_expression(expression, context);
    check(result.ok && result.value == expected && result.imag == 0, expression, "exact literal");
    calc::CompiledExpression compiled{};
    check(calc::compile_expression(expression, compiled), expression, "exact literal compilation");
    if (compiled.valid) {
        result = calc::evaluate_compiled_with_x_readonly(compiled, context, 0);
        check(result.ok && result.value == expected && result.imag == 0, expression, "compiled exact literal");
    }
}

void test_decimal_boundaries() {
    constexpr bool narrow = sizeof(CalcReal) == sizeof(float);
    const CalcReal maximum = std::numeric_limits<CalcReal>::max();
    const CalcReal minimum = std::numeric_limits<CalcReal>::min();
    const CalcReal denormal = std::numeric_limits<CalcReal>::denorm_min();
    expect_exact_literal(narrow ? "3.4028234663852886e38" : "1.7976931348623157e308", maximum);
    expect_exact_literal(narrow ? "-3.4028234663852886e38" : "-1.7976931348623157e308", -maximum);
    expect_exact_literal(narrow ? "1.1754943508222875e-38" : "2.2250738585072014e-308", minimum);
    expect_exact_literal(narrow ? "1.4012984643248171e-45" : "4.9406564584124654e-324", denormal);
    expect_exact_literal(narrow ? "7.006492321624085e-46" : "2.4703282292062327e-324", 0);
    expect_exact_literal(narrow ? "7.006492321624086e-46" : "2.4703282292062328e-324", denormal);
    expect_exact_literal(narrow ? "3.4028235677973366e38" : "1.7976931348623158e308", maximum);
    expect_exact_literal("1e-9999", 0);
    expect_exact_literal(narrow ? "1.000000059604644775390625"
                                : "1.00000000000000011102230246251565404236316680908203125", 1);
    expect_exact_literal(narrow ? "1.000000178813934326171875"
                                : "1.00000000000000033306690738754696212708950042724609375",
                         CalcReal(1) + CalcReal(2) * std::numeric_limits<CalcReal>::epsilon());
    if (narrow) expect_exact_literal("340282346638528859811704183484516925440", maximum);
    const char* overflowing[] = {
        narrow ? "3.4028235677973367e38" : "1.7976931348623159e308",
        narrow ? "3.402824e38" : "1.797694e308", "1e9999",
    };
    for (const char* expression : overflowing) expect_error(expression, EvalError::Overflow, true);

    // The host standard library is an independent decimal-rounding oracle.
    // Only this test uses strtof/strtod; the runtime converter has fixed storage.
    std::uint32_t random = 0x1d872b41u;
    calc::EvalContext context{};
    calc::eval_context_init(context);
    for (int sample = 0; sample < 600; ++sample) {
        char expression[calc::kExpressionCapacity]{};
        random = random * 1664525u + 1013904223u;
        const int digits = 1 + static_cast<int>(random % 72u);
        int at = 0;
        expression[at++] = static_cast<char>('1' + random % 9u);
        expression[at++] = '.';
        for (int digit = 1; digit < digits; ++digit) {
            random = random * 1664525u + 1013904223u;
            expression[at++] = static_cast<char>('0' + random % 10u);
        }
        random = random * 1664525u + 1013904223u;
        const int range = narrow ? 120 : 750;
        const int exponent = static_cast<int>(random % static_cast<unsigned>(range)) - (narrow ? 65 : 390);
        std::snprintf(expression + at, sizeof(expression) - static_cast<std::size_t>(at), "e%d", exponent);
        const CalcReal expected = narrow ? static_cast<CalcReal>(std::strtof(expression, nullptr))
                                         : static_cast<CalcReal>(std::strtod(expression, nullptr));
        const calc::EvalResult result = calc::evaluate_expression(expression, context);
        check(std::isfinite(expected) ? result.ok && result.value == expected && result.imag == 0
                                      : !result.ok && result.error == EvalError::Overflow,
              expression, "decimal reference rounding");
    }
}

void test_precedence() {
    struct Case { const char* expression; CalcReal value; };
    const Case cases[] = {
        {"-2^2", -4}, {"(-2)^2", 4}, {"2^-2", CalcReal(.25)}, {"2^3^2", 512},
        {"(2^3)^2", 64}, {"2^-2^2", CalcReal(.0625)}, {"-2^-2", CalcReal(-.25)},
        {"(-2)^-3", CalcReal(-.125)}, {"--2^2", 4}, {"2^--2", 4}, {"2^(-2)^2", 16},
        {"-2^2*3", -12}, {"2*-3^2", -18}, {"-2*3^2", -18}, {"2--3", 5},
        {"-3!", -6}, {"2^3!", 64}, {"2^-3!", CalcReal(1.0 / 64.0)},
        {"3!^2", 36}, {"-3!^2", -36}, {"8/4/2", 1}, {"8-4-2", 2},
        {"2(3+4)", 14}, {"(2+3)(4-1)", 15}, {"2^-2(3+1)", 1},
        {"abs(-2)^2", 4}, {"sin(-pi/2)", -1},
    };
    for (const Case& entry : cases) expect_value(entry.expression, entry.value);
    expect_value("-i^2", 1);
    expect_value("2^-i", CalcReal(std::cos(std::log(2.0))), CalcReal(-std::sin(std::log(2.0))));
}

void test_roots_and_complex() {
    expect_value("root(3)(-8)", -2);
    expect_value("root(5)(-32)", -2);
    expect_value("root(-3)(-8)", CalcReal(-.5));
    expect_value("root(1)(-12)", -12);
    expect_value("root(3)(0)", 0);
    expect_value("root(2)(81)", 9);
    expect_value("root(2.5)(32)", 4);
    expect_value("Root (3) (-8)", -2);
    expect_value("root(root(2)(9))(-8)", -2);
    expect_value("root(3)(root(3)(-512))", -2);
    expect_value("root(3)(-8)^2", 4);
    expect_value("-root(3)(-8)^2", -4);
    expect_value("2root(3)(-8)", -4);
    expect_value("root(2)(-4)", 0, 2);
    expect_value("root(2)(3+4i)", 2, 1);
    expect_value("sqrt(3+4i)", 2, 1);
    expect_value("sqrt(3-4i)", 2, -1);
    expect_value("(-8)^(1/3)", 1, CalcReal(std::sqrt(3.0)));
    expect_value("real(sqrt(-4))", 0);
    expect_value("imag(sqrt(-4))", 2);
    expect_value("abs((-4)^.5)", 2);
    expect_value("imag(ln(-1))", CalcReal(std::acos(-1.0)));
    expect_value("atan(1)", CalcReal(std::atan(1.0)));
    expect_value("atan(-1)", CalcReal(std::atan(-1.0)));
    expect_value("atan(1)", 45, 0, true);
    expect_value("atan(-1)", -45, 0, true);
    const std::complex<double> inverse = std::atan(std::complex<double>(1, 2));
    expect_value("atan(1+2i)", CalcReal(inverse.real()), CalcReal(inverse.imag()));
    expect_value("atan(2i)", CalcReal(std::acos(-1.0) / 2), CalcReal(std::log(3.0) / 2));
    expect_value("atan(-2i)", CalcReal(-std::acos(-1.0) / 2), CalcReal(-std::log(3.0) / 2));
    expect_value("asin(1e20+i)", CalcReal(std::acos(-1.0) / 2), CalcReal(std::log(2e20)));
    expect_value("acos(1e20+i)", 0, CalcReal(-std::log(2e20)));
    expect_value("asin(-1e20+i)", CalcReal(-std::acos(-1.0) / 2), CalcReal(std::log(2e20)));
    expect_value("asin(.1+1e7i)", CalcReal(1e-8), CalcReal(std::log(2e7)));
    expect_value("acos(.1+1e7i)", CalcReal(std::acos(-1.0) / 2 - 1e-8), CalcReal(-std::log(2e7)));
    expect_value("asin(1+99999999i)", CalcReal(1.0 / 99999999.0), CalcReal(std::log(199999998.0)));
    expect_value("atan(1e-7+i)", CalcReal(std::acos(-1.0) / 4 + std::atan(5e-8) / 2),
                 CalcReal(std::log(std::hypot(1e-7, 2.0) / 1e-7) / 2));
    expect_value("tan(1000i)", 0, 1);
    expect_value("tan(-1000i)", 0, -1);
    expect_value("(3+4i)/(1-2i)", -1, 2);
    expect_value("conj(2-3i)", 2, 3);
    expect_value("angle(-1)", 180, 0, true);
}

void test_arity_and_domains() {
    const char* invalid_arity[] = {
        "sin()", "cos()", "tan()", "asin()", "acos()", "atan()", "sqrt()", "abs()",
        "round()", "iPart()", "fPart()", "int()", "min()", "max()", "ln()", "log()",
        "real()", "imag()", "conj()", "angle()", "root()", "gcd()", "lcm()",
        "remainder()", "logBase()", "randInt()", "randNorm()", "randBin()", "nPr()", "nCr()",
        "sin(1,2)", "sqrt(1,2)", "abs(1,2)", "round(1,2,3)", "gcd(2)", "lcm(2)",
        "remainder(2)", "logBase(2)", "randInt(2)", "randNorm(2)", "randBin(2)",
        "root(3)", "rand(1)", "nPr(3)", "nCr(3)", "root(2,3,4)", "gcd(1,2,3)",
        "randBin(1,.5,4)", "min(,1)", "min(1,)", "sin(+)", "cos(-)", "sqrt(1+)", "(1+)",
        "1.2.3", "1..2", "1 2", "2e2.3",
    };
    for (const char* expression : invalid_arity) expect_error(expression, EvalError::UnexpectedToken, true);
    const char* domain_errors[] = {
        "0^0", "0^i", "ln(0)", "log(0)", "atan(i)", "atan(-i)", "root(0)(4)", "root(i)(4)",
        "round(1,1.5)", "round(1,10)", "round(1,-10)", "round(1,1e20)",
        "gcd(2.5,3)", "gcd(i,3)", "lcm(2.5,3)", "remainder(2.5,3)",
        "gcd(2147483648,2)", "gcd(-2147483648,2)", "logBase(2,1)", "logBase(0,2)",
        "logBase(2,-1)", "(-1)!", "1.5!", "nPr(3,4)", "nCr(3,-1)", "nPr(3.5,2)",
        "randNorm(0,-1)", "randBin(-1,.5)", "randBin(2,1.5)", "randBin(10001,.5)",
        "randInt(1.5,3)", "min(1,i)", "int(i)", "tan(pi/2)", "tan(-pi/2)",
    };
    for (const char* expression : domain_errors) expect_error(expression, EvalError::Domain);
    expect_error("tan(90)", EvalError::Domain, false, true);
    expect_error("tan(270)", EvalError::Domain, false, true);
    const char* divide_by_zero[] = {"1/0", "(1+i)/(0i)", "0^-2", "0^(-.5)", "root(-3)(0)", "remainder(5,0)"};
    for (const char* expression : divide_by_zero) expect_error(expression, EvalError::DivideByZero);
    expect_error("171!", EvalError::Overflow);
    expect_error("nPr(1000000,1000000)", EvalError::Overflow);
    expect_error("nCr(1000000,500000)", EvalError::Overflow);
    expect_value("0^2", 0);
    expect_value("0!", 1);
    expect_value("nCr(0,0)+nPr(0,0)", 2);
    expect_value("round(-1.25,1)", CalcReal(-1.3));
    expect_value("min(7)", 7);
    expect_value("max(1,3,-2,5)", 5);
    expect_value("gcd(-24,18)", 6);
    expect_value("lcm(-50000,50001)", CalcReal(2500050000.0));
    expect_value("remainder(-17,5)", -2);
}

void test_range_stability() {
    // These results remain representable even though naive squared norms,
    // reciprocal powers or decimal rounding can overflow intermediates.
    expect_value("(1e20+1e20i)/(1e20+1e20i)", 1);
    expect_value("(1e-20+1e-20i)/(1e-20+1e-20i)", 1);
    expect_value("1e-20/1e-20", 1);
    expect_value("abs(3e20+4e20i)", CalcReal(5e20));
    expect_value("sqrt(3e20+4e20i)", CalcReal(2e10), CalcReal(1e10));
    expect_value("ln(1e20)", CalcReal(std::log(1e20)));
    expect_value("round(1e30,9)", CalcReal(1e30));
    expect_value("gcd(16777215,5)", 5);
    expect_value("i^1000000", 1);
    expect_value("(1+i)^8", 16);
    expect_value("2147483520", CalcReal(2147483520.0));
    expect_value("1.2345678901234567890123456789", CalcReal(1.234567890123456789));
    expect_value("000000000000000000000000000001", 1);
    expect_value("0e9999", 0);
    expect_value("100000000000000000000000000000000000000000000000000e-50", 1);
    const CalcReal degree_angle = std::remainder(CalcReal(1e20), CalcReal(360)) * (CalcReal(std::acos(-1.0)) / CalcReal(180));
    expect_value("sin(1e20)", std::sin(degree_angle), 0, true);
    expect_value("cos(1e20)", std::cos(degree_angle), 0, true);
    expect_value("tan(1e20)", std::tan(degree_angle), 0, true);

    calc::EvalContext context{};
    calc::eval_context_init(context);
    const calc::EvalResult tiny = calc::evaluate_expression("(1e20)^-2", context);
    const CalcReal expected = CalcReal(1e-40);
    check(tiny.ok && tiny.value > 0 && std::fabs(tiny.value / expected - CalcReal(1)) < CalcReal(1e-4),
          "(1e20)^-2", "representable reciprocal power");
    const calc::EvalResult literal = calc::evaluate_expression("1e-40", context);
    check(literal.ok && literal.value > 0 && std::fabs(literal.value / expected - CalcReal(1)) < CalcReal(1e-4),
          "1e-40", "representable scientific literal");
    const calc::EvalResult exact_complex_power = calc::evaluate_expression("ln(-1)^2", context);
    check(exact_complex_power.ok && exact_complex_power.imag == 0,
          "ln(-1)^2", "integer powers keep exact zero components");
    const calc::EvalResult small_inverse = calc::evaluate_expression("asin(1e-20i)", context);
    check(small_inverse.ok && small_inverse.imag != 0 && std::fabs(small_inverse.imag / CalcReal(1e-20) - CalcReal(1)) < kTolerance,
          "asin(1e-20i)", "small complex inverse preserves imaginary component");
    if (sizeof(CalcReal) != sizeof(float)) {
        const calc::EvalResult fractional = calc::evaluate_expression("(-2)^1.0000000001", context);
        check(fractional.ok && fractional.imag < 0 && std::fabs(fractional.imag) > CalcReal(1e-10),
              "(-2)^1.0000000001", "fractional exponent is not rounded to integer");
    }

    const char* range = sizeof(CalcReal) == sizeof(float)
        ? "randInt(-2147483520,2147483520)" : "randInt(-2147483647,2147483647)";
    for (int i = 0; i < 64; ++i) {
        const calc::EvalResult random = calc::evaluate_expression(range, context);
        check(random.ok && std::isfinite(random.value) && std::fabs(random.value) <= CalcReal(2147483648.0),
              range, "wide random range");
    }
    const char* huge_sum = sizeof(CalcReal) == sizeof(float)
        ? "sum(X,X,-2147483520,2147483520)" : "sum(X,X,-2147483647,2147483647)";
    const calc::EvalResult sum = calc::evaluate_expression(huge_sum, context);
    check(!sum.ok && sum.error == EvalError::Domain, huge_sum, "bounded summation span");

    if (sizeof(CalcReal) != sizeof(float)) {
        expect_value("(1e300+1e300i)/(1e300+1e300i)", 1);
        expect_value("(1e-200+1e-200i)/(1e-200+1e-200i)", 1);
        expect_value("ln(1e300)", CalcReal(std::log(1e300)));
        expect_value("sqrt(3e300+4e300i)", CalcReal(2e150), CalcReal(1e150));
        expect_value("round(1e300,9)", CalcReal(1e300));
        expect_value("nCr(1028,514)", CalcReal(7.156051054877896e307));
        expect_value("(5e-324)/(5e-324+5e-324i)", CalcReal(.5), CalcReal(-.5));
        const calc::EvalResult subnormal = calc::evaluate_expression("1e-320", context);
        check(subnormal.ok && subnormal.value > 0 && std::fabs(subnormal.value / CalcReal(1e-320) - CalcReal(1)) < CalcReal(1e-4),
              "1e-320", "subnormal scientific literal");
    }
}

void test_special_substitution_and_context() {
    expect_special("sum(-X,X,1,2)^2", 9);
    expect_special("2sum(-X,X,1,2)", -6);
    expect_special("2+sum(-X,X,1,2)", -1);
    expect_special("nDeriv(-X,X,0)^2", 1);
    expect_special("sum(X,X,4,1)", 10);

    calc::EvalContext context{};
    calc::eval_context_init(context);
    context.ans = 7;
    context.variables[0] = 3;
    context.variable_valid[0] = true;
    const calc::EvalContext before = context;
    check_value(calc::evaluate_expression_with_x_readonly("A+X+Ans", context, 2),
                "A+X+Ans", "readonly", 12, 0);
    calc::CompiledExpression compiled{};
    check(calc::compile_expression("A+X+Ans", compiled), "A+X+Ans", "readonly compilation");
    check_value(calc::evaluate_compiled_with_x_readonly(compiled, context, 2),
                "A+X+Ans", "compiled readonly", 12, 0);
    check(std::memcmp(&before, &context, sizeof(context)) == 0, "A+X+Ans", "context preserved");
    const calc::EvalResult assigned = calc::evaluate_expression("A=1/0", context);
    check(!assigned.ok && context.variables[0] == 3 && context.ans == 7,
          "A=1/0", "failed assignment preserves state");
}

void test_shared_work_limit() {
    // These fit the calculator's 95-character input but formerly multiplied
    // per-function bounds into millions or billions of body evaluations.
    const char* excessive[] = {
        "sum(sum(1,X,1,10000),X,1,10000)",
        "sum(sum(sum(sum(sum(sum(1,X,1,10000),X,1,10000),X,1,10000),X,1,10000),X,1,10000),X,1,10000)+1+1",
        "fnInt(fnInt(fnInt(fnInt(X,X,0,1),X,0,1),X,0,1),X,0,1)",
        // Expensive pure objectives test shared callback work without
        // depending on how many iterations an easy extremum needs.
        "fMin(sum(sum(1,Y,1,10000),Y,1,10000),X,-1,1)",
        "fMax(sum(sum(1,Y,1,10000),Y,1,10000),X,-1,1)",
        "nDeriv(sum(sum(1,X,1,10000),X,1,10000),X,0)",
        "sum(randBin(10000,.5),X,1,10000)",
        "sum(nCr(30,15),X,1,10000)",
        "sum(nPr(15,15),X,1,10000)",
        "sum(20!,X,1,10000)",
        "sum(A=X,X,1,10000)+sum(sum(1,X,1,10000),X,1,10000)",
        "A=sum(sum(1,X,1,10000),X,1,10000)",
        "sum(sum(1,X,1,10000),X,1,10000)->A",
        // Work in numerical bounds shares the same allowance as body samples.
        "sum(X,X,1,sum(sum(1,X,1,10000),X,1,10000))",
    };
    calc::EvalContext context{};
    calc::eval_context_init(context);
    context.ans = 17;
    context.ans_imag = 2;
    context.variable_valid[0] = true;
    context.variables[0] = 42;
    const calc::EvalContext initial = context;
    for (const char* expression : excessive) {
        check(std::strlen(expression) < calc::kExpressionCapacity, expression, "bounded input");
        const calc::EvalResult ordinary = calc::evaluate_expression(expression, context);
        check(!ordinary.ok && ordinary.error == EvalError::WorkLimit, expression, "shared work limit");
        check(std::memcmp(&initial, &context, sizeof(context)) == 0, expression, "failed work is not committed");
        const calc::EvalResult with_x = calc::evaluate_expression_with_x(expression, context, 3);
        check(!with_x.ok && with_x.error == EvalError::WorkLimit, expression, "X work limit");
        check(std::memcmp(&initial, &context, sizeof(context)) == 0, expression, "failed X work is not committed");
        const calc::EvalResult readonly = calc::evaluate_expression_with_x_readonly(expression, context, 3);
        check(!readonly.ok && readonly.error == EvalError::WorkLimit, expression, "readonly work limit");
        check(std::memcmp(&initial, &context, sizeof(context)) == 0, expression, "readonly failure preserves state");
    }
    check(std::strcmp(calc::eval_error_text(EvalError::WorkLimit), "WORK LIMIT") == 0,
          "exhausted numerical evaluation", "visible work limit error");

    // Every public entry point gets a fresh allowance, including cached RPN and
    // the compiled real path's fallback to complex evaluation.
    check_value(calc::evaluate_expression("6*7", context), "6*7", "recovery", 42, 0);
    check_value(calc::evaluate_expression("6*7", context), "6*7", "cached recovery", 42, 0);
    check_value(calc::evaluate_expression_with_x("X+1", context, 8), "X+1", "X recovery", 9, 0);
    check_value(calc::evaluate_expression_with_x_readonly("X+1", context, 9), "X+1", "readonly recovery", 10, 0);
    calc::CompiledExpression compiled{};
    check(calc::compile_expression("sqrt(X)", compiled), "sqrt(X)", "recovery compilation");
    check_value(calc::evaluate_compiled_with_x_readonly(compiled, context, 4), "sqrt(X)", "compiled recovery", 2, 0);
    check_value(calc::evaluate_compiled_with_x_readonly(compiled, context, -4), "sqrt(X)", "complex fallback recovery", 0, 2);

    expect_special("sum(1,X,1,10000)", 10000);
    expect_special("sum(X-X+1,X,1,10000)", 10000);
    expect_special("sum(X,X,1,100)", 5050);
    expect_special("sum(sum(X,X,1,10),X,1,10)", 550);
    expect_special("fnInt(fnInt(X^2,X,0,1),X,0,1)", CalcReal(1) / CalcReal(3));
    expect_special("fnInt(sum(X,X,1,10),X,0,1)", 55);
    expect_special("nDeriv(X,X,0)", 1);
    expect_special("fMin(X^2,X,-1,1)", 0);
    expect_special("fMax(-(X-2)^2,X,0,4)", 2);
    check_value(calc::evaluate_expression("sum(A=X,X,1,4)", context),
                "sum(A=X,X,1,4)", "successful assignments commit", 10, 0);
    check(context.variables[0] == 4 && context.ans == 10,
          "sum(A=X,X,1,4)", "successful context commits");
    const std::uint32_t old_rng = context.rng_state;
    const calc::EvalResult random = calc::evaluate_expression("randBin(10000,.5)", context);
    check(random.ok && random.value >= 0 && random.value <= 10000 && context.rng_state != old_rng,
          "randBin(10000,.5)", "ordinary random trials commit");
}

void test_evaluation_depth_limit() {
    calc::EvalContext context{};
    calc::eval_context_init(context);
    context.ans = 7;
    context.variables[0] = 3;
    context.variable_valid[0] = true;
    char chain[calc::kExpressionCapacity]{};
    for (int i = 0; i < 47; ++i) {
        chain[2 * i] = 'A';
        chain[2 * i + 1] = '=';
    }
    chain[94] = '1';
    const char* excessive[] = {
        chain,
        "A=A=A=A=A=A=A=A=A=A=A=A=1",  // A thirteenth active evaluation.
        "sum(A=rand,X,1,1)+sum(B=B=B=B=B=B=B=B=B=B=B=B=B=1,X,1,1)",
        "sum(X,X,0,A=A=A=A=A=A=A=A=A=A=A=A=1)",
    };
    const calc::EvalContext initial = context;
    for (const char* expression : excessive) {
        check(std::strlen(expression) < calc::kExpressionCapacity, expression, "bounded depth input");
        const calc::EvalResult result = calc::evaluate_expression(expression, context);
        check(!result.ok && result.error == EvalError::StackOverflow, expression, "recursive stack limit");
        check(std::memcmp(&initial, &context, sizeof(context)) == 0, expression, "stack failure rolls back");
        const calc::EvalResult with_x = calc::evaluate_expression_with_x(expression, context, 3);
        check(!with_x.ok && with_x.error == EvalError::StackOverflow, expression, "X recursive stack limit");
        const calc::EvalResult readonly = calc::evaluate_expression_with_x_readonly(expression, context, 3);
        check(!readonly.ok && readonly.error == EvalError::StackOverflow, expression, "readonly recursive stack limit");
        check(std::memcmp(&initial, &context, sizeof(context)) == 0, expression, "all depth failures preserve context");
    }
    // Eleven assignments plus the final literal reach, but do not exceed, the
    // twelve-frame limit. Early returns must release every admitted frame.
    const char* boundary = "A=A=A=A=A=A=A=A=A=A=A=1";
    check_value(calc::evaluate_expression(boundary, context), boundary, "depth boundary recovery", 1, 0);
    check_value(calc::evaluate_expression(boundary, context), boundary, "repeated depth boundary", 1, 0);
    check_value(calc::evaluate_expression_with_x(boundary, context, 3), boundary, "X depth recovery", 1, 0);
    check_value(calc::evaluate_expression_with_x_readonly(boundary, context, 3), boundary, "readonly depth recovery", 1, 0);

    char nested[calc::kExpressionCapacity] = "1";
    for (int level = 0; level < 8; ++level) {
        char next[calc::kExpressionCapacity]{};
        std::snprintf(next, sizeof(next), "sum(%s,X,1,1)", nested);
        std::memcpy(nested, next, sizeof(nested));
    }
    check_value(calc::evaluate_expression(nested, context), nested, "maximum numerical input nesting", 1, 0);
    const calc::EvalResult ordinary_failure = calc::evaluate_expression("A=A=A=1/0", context);
    check(!ordinary_failure.ok && ordinary_failure.error == EvalError::DivideByZero,
          "A=A=A=1/0", "ordinary error releases recursion frames");
    check_value(calc::evaluate_expression(boundary, context), boundary, "ordinary error depth recovery", 1, 0);
}

}  // namespace

int main() {
    test_precedence();
    test_decimal_boundaries();
    test_roots_and_complex();
    test_arity_and_domains();
    test_range_stability();
    test_special_substitution_and_context();
    test_shared_work_limit();
    test_evaluation_depth_limit();
    std::printf("Evaluator regression checks: %d, failures: %d (%s)\n", g_checks, g_failures,
                sizeof(CalcReal) == sizeof(float) ? "float" : "double");
    return g_failures == 0 ? 0 : 1;
}
