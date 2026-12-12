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
int checks = 0, failures = 0;

void check(bool good, const char* label) {
    ++checks;
    if (!good) { ++failures; std::printf("FAIL: %s\n", label); }
}

void matches(const calc::EvalResult& result, CalcReal value, CalcReal imag, const char* label) {
    const bool good = result.ok && result.value == value && result.imag == imag;
    check(good, label);
    if (!good) std::printf("  actual %.17g + %.17gi (%s), expected %.17g + %.17gi\n",
        double(result.value), double(result.imag), calc::eval_error_text(result.error), double(value), double(imag));
}

void expected(const char* expression, CalcReal value, CalcReal imag = 0) {
    EvalContext context{};
    calc::eval_context_init(context);
    matches(calc::evaluate_expression(expression, context), value, imag, expression);
    matches(calc::evaluate_expression(expression, context), value, imag, expression);
    matches(calc::evaluate_expression_with_x_readonly(expression, context, 3), value, imag, expression);
    calc::CompiledExpression compiled{};
    const bool supported = calc::compile_expression(expression, compiled);
    if (supported) matches(calc::evaluate_compiled_with_x_readonly(compiled, context, 3), value, imag, expression);
    else check(std::strstr(expression, "piecewise") != nullptr || std::strstr(expression, "PIECEWISE") != nullptr ||
               std::strstr(expression, "sum(") != nullptr || std::strstr(expression, "fnInt(") != nullptr,
               "only special expressions require generic fallback");
}

void error(const char* expression, EvalError code) {
    EvalContext context{};
    calc::eval_context_init(context);
    context.ans = 23;
    const auto result = calc::evaluate_expression(expression, context);
    check(!result.ok && result.error == code, expression);
    if (result.ok || result.error != code) std::printf("  actual %s, expected %s\n",
        calc::eval_error_text(result.error), calc::eval_error_text(code));
    check(context.ans == 23, "error preserves Ans");
    calc::CompiledExpression compiled{};
    if (calc::compile_expression(expression, compiled)) {
        const auto fast = calc::evaluate_compiled_with_x_readonly(compiled, context, 0);
        check(!fast.ok && fast.error == code, "compiled error agrees");
    }
}

void operators() {
    struct Case { const char* expression; int value; };
    const Case cases[] = {
        {"1==1",1}, {"1==2",0}, {"1!=2",1}, {"1!=1",0},
        {"1<2",1}, {"1<=1",1}, {"2>1",1}, {"2>=2",1},
        {"2<1",0}, {"2<=1",0}, {"1>2",0}, {"1>=2",0},
        {"1+2==3",1}, {"2*3>5+0",1}, {"-2^2<-3",1}, {"2^-2<=.25",1},
        {"3>2>1",0}, {"3>2>=1",1}, {"1==1<2",1}, {"1<2==1",1},
        {"0 and 1",0}, {"2 and -3",1}, {"0 or 2",1}, {"0 or 0",0},
        {"1 xor 2",0}, {"0 xor -1",1}, {"0 xor 0",0},
        {"1 or 0 and 0",1}, {"1 or 0 xor 1",0}, {"1 xor 1 or 1",1},
        {"2==2 and 3>2",1}, {"2==3 or 4>=4",1}, {"not(0)",1}, {"not(-2)",0},
        {"not(1<2)",0}, {"NOT(0) AND 2",1}, {"(1)and(2)",1},
        {"2not(0)",2}, {"2(1<2)",2}, {"3! ==6",1}, {"3!!=6",0},
        {"i==i",1}, {"i!=1",1}, {"1+2i==1+2i",1}, {"1+i!=1-i",1}
    };
    for (const auto& item : cases) expected(item.expression, CalcReal(item.value));
    for (const char* expression : {"i<2", "1<=i", "i>0", "i>=0", "i and 1", "0 or i", "i xor 0", "not(i)",
                                   "1e-13i and 1", "not(1e-13i)"}) error(expression, EvalError::Domain);
    for (const char* expression : {"0 and (1/0)", "1 or (1/0)", "0 xor (1/0)"}) error(expression, EvalError::DivideByZero);
    for (const char* expression : {"1<>2", "1<", "==1", "1 and", "or 1", "1 or or 2", "not()", "not(1,2)", "not 1"})
        error(expression, EvalError::UnexpectedToken);
    error("1===1", EvalError::InvalidToken);
    for (const char* expression : {"1and2", "XandY", "notable(1)", "random(1)"}) error(expression, EvalError::UnknownIdentifier);
    const char* tiny = sizeof(CalcReal) == sizeof(float) ? "1.401298464324817e-45" : "4.9406564584124654e-324";
    char expression[96]{};
    std::snprintf(expression, sizeof(expression), "%s and 1", tiny);
    expected(expression, 1);
    std::snprintf(expression, sizeof(expression), "not(%s)", tiny);
    expected(expression, 0);
    std::snprintf(expression, sizeof(expression), "piecewise(7,%s,9)", tiny);
    expected(expression, 7);
    std::snprintf(expression, sizeof(expression), "piecewise(7,%si,9)", tiny);
    error(expression, EvalError::Domain);
    EvalContext context{};
    calc::eval_context_init(context);
    context.variables[0] = 2;
    context.variable_valid[0] = true;
    matches(calc::evaluate_expression("A==2", context), 1, 0, "equality does not assign");
    check(context.variables[0] == 2, "equality preserves variable");
    calc::CompiledExpression compiled{};
    check(calc::compile_expression("A==2", compiled) && compiled.real_fast_path, "variable equality compiles");
    matches(calc::evaluate_compiled_with_x_readonly(compiled, context, 0), 1, 0, "compiled variable equality");
    matches(calc::evaluate_expression("A=2<3", context), 1, 0, "assignment can store comparison");
    check(context.variables[0] == 1, "comparison assignment stores exact truth");
    context.variable_imag[0] = 2;
    check(calc::compile_expression("A==A", compiled) && compiled.real_fast_path, "variable comparison retains real candidate path");
    matches(calc::evaluate_compiled_with_x_readonly(compiled, context, 0), 1, 0, "complex variables safely fall back for equality");
    check(calc::compile_expression("A<2", compiled), "ordering with runtime complex variable compiles");
    const auto complex_order = calc::evaluate_compiled_with_x_readonly(compiled, context, 0);
    check(!complex_order.ok && complex_order.error == EvalError::Domain, "complex fallback rejects non-real ordering");
}

void lazy_values() {
    expected("piecewise(11,1)", 11);
    expected("piecewise(11,0,22)", 22);
    expected("piecewise(11,0,22,1)", 22);
    expected("PIECEWISE (11,0,22,-1,33)", 22);
    expected("piecewise(1,0,2,0,3,0,4,0,5,1,6)", 5);
    expected("piecewise(1,0,2,0,3,0,4,0,5,0,6)", 6);
    expected("2+piecewise(3,1)*4", 14);
    expected("2piecewise(3,1)", 6);
    expected("piecewise(1+2i,1,1/0)", 1, 2);
    expected("piecewise(1-2i,1,1/0)", 1, -2);
    expected("piecewise(1/0,0,7)", 7);
    expected("piecewise(ln(0),0,7)", 7);
    expected("piecewise(A,0,7)", 7);
    expected("piecewise(1e9999,0,7)", 7);
    expected("piecewise(7,1,8,1/0)", 7);
    expected("piecewise(7,1,fnInt(1/0,X,0,1),1)", 7);
    expected("piecewise(7,1,sum(rand,X,1,10000),1)", 7);
    expected("piecewise(7,1,sum(sum(1,Y,1,10000),X,1,10000))", 7);
    expected("piecewise(piecewise(3,0,4),1,1/0)", 4);
    expected("piecewise(7,1,piecewise(1/0,1))", 7);
    expected("piecewise(sum(Y,Y,1,3),1,7)", 6);
    expected("piecewise(7,not(0) and 2==2,9)", 7);
    expected("piecewise(7,1e-13,9)", 7);
    error("piecewise(1,0)", EvalError::Domain);
    error("piecewise(1,i,2)", EvalError::Domain);
    error("piecewise(1,1e-13i,2)", EvalError::Domain);
    error("piecewise(1/0,1,2)", EvalError::DivideByZero);
    error("piecewise(1,1/0,2)", EvalError::DivideByZero);
    error("piecewise(1e9999,1,2)", EvalError::Overflow);
    error("piecewise(A,1,2)", EvalError::UnknownIdentifier);
    error("piecewise(sum(sum(1,Y,1,10000),X,1,10000),1,7)", EvalError::WorkLimit);
    for (const char* expression : {"piecewise()", "piecewise(1)", "piecewise(1,,2)", "piecewise(,1,2)",
         "piecewise(1,0,)", "piecewise(1,1,1+)", "piecewise(1,1,sin())", "piecewise(1,1,sin(1,2))",
         "piecewise(1,1,sum(1,X,0))", "piecewise(1,1,piecewise(1))",
         "piecewise(1,0,2,0,3,0,4,0,5,0,6,1)"}) error(expression, EvalError::UnexpectedToken);
    error("piecewise(1,1,unknown(2))", EvalError::UnknownIdentifier);
    error("piecewise(1,1,((2))", EvalError::MismatchedParentheses);
    for (const char* expression : {"piecewise(1,A=2,3)", "piecewise(1,2->A,3)",
         "piecewise(1,piecewise(A=2,0,1),3)", "piecewise(1,1,2,A=2)",
         "piecewise(1,sum(A=2,X,1,2),3)", "piecewise(A=7,1,2)", "piecewise(7,0,9->B)",
         "piecewise(1,1,A=9)", "piecewise(sum(A=1,X,1,2),1,2)"}) error(expression, EvalError::Assignment);
}

void state_and_graphs() {
    EvalContext context{};
    calc::eval_context_init(context);
    context.ans = 17;
    const std::uint32_t initial_rng = context.rng_state;
    matches(calc::evaluate_expression("piecewise(7,1,rand)", context), 7, 0, "inactive randomness is skipped");
    check(context.rng_state == initial_rng, "inactive random generator unchanged");
    EvalContext oracle = context;
    const auto random = calc::evaluate_expression("rand", oracle);
    matches(calc::evaluate_expression("piecewise(rand,1,rand)", context), random.value, 0, "chosen randomness runs exactly once");
    check(context.rng_state == oracle.rng_state, "selected random state agrees");
    oracle = context;
    const auto first = calc::evaluate_expression("rand", oracle);
    const auto second = calc::evaluate_expression("rand", oracle);
    matches(calc::evaluate_expression("rand-piecewise(rand,1)", context), second.value - first.value, 0,
            "special-call randomness precedes surrounding RPN randomness");
    check(context.rng_state == oracle.rng_state, "preprocessing draws each selected random exactly once");
    matches(calc::evaluate_expression("C=piecewise(4,1,8)", context), 4, 0, "outer assignment");
    matches(calc::evaluate_expression("piecewise(4,0,8)->D", context), 8, 0, "outer store");
    check(context.variables[2] == 4 && context.variables[3] == 8, "outer assignments commit");
    const EvalContext saved = context;
    const auto failed = calc::evaluate_expression("A=piecewise(rand,1,3)+(1/0)", context);
    check(!failed.ok && failed.error == EvalError::DivideByZero, "later error survives piecewise");
    check(std::memcmp(&context, &saved, sizeof(context)) == 0, "whole transaction rolls back chosen assignment and RNG");
    const auto malformed = calc::evaluate_expression("piecewise(rand,1,not())", context);
    check(!malformed.ok && malformed.error == EvalError::UnexpectedToken && context.rng_state == saved.rng_state,
          "syntax validation precedes selection and randomness");
    context.variables['X'-'A'] = 42;
    for (int x = -3; x <= 3; ++x) {
        const char* expression = "piecewise(X^2,X<0,2X,X>0,7)";
        const CalcReal value = x < 0 ? CalcReal(x*x) : x > 0 ? CalcReal(2*x) : CalcReal(7);
        matches(calc::evaluate_expression_with_x_readonly(expression, context, CalcReal(x)), value, 0, "piecewise graph fallback");
        matches(calc::evaluate_expression_with_x_readonly("sum(piecewise(Y,X<0,2Y),Y,1,3)", context, CalcReal(x)),
                x < 0 ? 6 : 12, 0, "nested sample preserves outer graph X");
        matches(calc::evaluate_expression_with_x_readonly("sum(sum(X+Y,Y,1,2),X,1,2)", context, CalcReal(x)),
                12, 0, "nested same-name override shadows and releases");
    }
    check(context.variables['X'-'A'] == 42, "readonly graph binding preserves stored X");
    for (const CalcReal value : {std::numeric_limits<CalcReal>::infinity(), std::numeric_limits<CalcReal>::quiet_NaN()}) {
        const auto condition = calc::evaluate_expression_with_x_readonly("piecewise(1,X,2)", context, value);
        check(!condition.ok && condition.error == EvalError::Domain, "nonfinite piecewise condition rejected");
    }
    calc::CompiledExpression compiled{};
    check(!calc::compile_expression("piecewise(X,X>0,0)", compiled), "piecewise explicitly uses safe graph fallback");
    check(calc::compile_expression("X>0 and X<3", compiled) && compiled.real_fast_path, "comparisons compile for graphing");
    matches(calc::evaluate_compiled_with_x_readonly(compiled, context, 2), 1, 0, "compiled Boolean graph");
    matches(calc::evaluate_expression("piecewise(2,1)+piecewise(3,1)", context), 5, 0, "sibling lazy calls preserve outer RPN");
    const auto stale = calc::evaluate_compiled_with_x_readonly(compiled, context, 2);
    check(!stale.ok && stale.error == EvalError::InvalidToken, "lazy preprocessing invalidates stale compiled handle");
    check(calc::compile_expression("X>0 and X<3", compiled), "compiled graph recovers after lazy evaluation");
    matches(calc::evaluate_compiled_with_x_readonly(compiled, context, 2), 1, 0, "recompiled Boolean graph");
}
}  // namespace

int main() {
    operators();
    lazy_values();
    state_and_graphs();
    std::printf("Piecewise: %d checks, %d failures (%s)\n", checks, failures,
                sizeof(CalcReal) == sizeof(float) ? "float" : "double");
    return failures ? 1 : 0;
}
