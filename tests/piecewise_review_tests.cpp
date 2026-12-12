#include "calc/calculator.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

// Independent evaluator review: mathematical truth tables and public API state
// comparisons, without reaching into the parser or its shared workspaces.
namespace {
using namespace calc;
int checks = 0;
int failures = 0;
const char* section = "setup";
constexpr bool narrow = sizeof(CalcReal) == sizeof(float);

void check(bool condition, const char* expression, const char* detail) {
    ++checks;
    if (!condition) {
        ++failures;
        std::printf("FAIL [%s] %s: %s\n", section, expression, detail);
    }
}

bool same_context(const EvalContext& a, const EvalContext& b) {
    if (a.ans != b.ans || a.ans_imag != b.ans_imag || a.degree_mode != b.degree_mode ||
        a.rng_state != b.rng_state) return false;
    for (int i = 0; i < 26; ++i) {
        if (a.variables[i] != b.variables[i] || a.variable_imag[i] != b.variable_imag[i] ||
            a.variable_valid[i] != b.variable_valid[i]) return false;
    }
    return true;
}

void set_variable(EvalContext& context, char name, CalcReal value, CalcReal imag = 0) {
    const int i = name - 'A';
    context.variables[i] = value;
    context.variable_imag[i] = imag;
    context.variable_valid[i] = true;
}

EvalContext fresh_context() {
    EvalContext context{};
    eval_context_init(context);
    context.ans = 13;
    context.ans_imag = -2;
    set_variable(context, 'A', 7);
    set_variable(context, 'B', -3);
    set_variable(context, 'X', 42);
    return context;
}

bool close(CalcReal actual, CalcReal expected, CalcReal tolerance) {
    return std::isfinite(actual) && (actual == expected ||
           std::fabs(actual - expected) <= tolerance * std::fmax(CalcReal(1), std::fabs(expected)));
}

void value_is(EvalResult result, const char* expression, const char* path,
              CalcReal expected, CalcReal imag = 0, CalcReal tolerance = 0) {
    const bool correct = result.ok && close(result.value, expected, tolerance) && close(result.imag, imag, tolerance);
    check(correct, expression, path);
    if (!correct) {
        std::printf("  got %.17g + %.17gi (%s); expected %.17g + %.17gi\n",
                    double(result.value), double(result.imag), eval_error_text(result.error), double(expected), double(imag));
    }
}

void paths(const char* expression, CalcReal expected, CalcReal imag = 0,
           bool require_compiled = false, CalcReal tolerance = 0) {
    EvalContext context = fresh_context();
    value_is(evaluate_expression(expression, context), expression, "ordinary", expected, imag, tolerance);
    value_is(evaluate_expression(expression, context), expression, "repeat/cache", expected, imag, tolerance);
    const EvalContext before = context;
    value_is(evaluate_expression_with_x_readonly(expression, context, 42), expression,
             "read-only graph fallback", expected, imag, tolerance);
    check(same_context(context, before), expression, "read-only evaluation preserves every context field");
    CompiledExpression compiled{};
    const bool compiled_ok = compile_expression(expression, compiled);
    if (require_compiled) check(compiled_ok, expression, "ordinary comparison/Boolean expression compiles");
    if (compiled_ok) {
        value_is(evaluate_compiled_with_x_readonly(compiled, context, 42), expression,
                 "compiled", expected, imag, tolerance);
        check(same_context(context, before), expression, "compiled evaluation preserves every context field");
    }
}

void error_is(const char* expression, EvalError expected) {
    EvalContext context = fresh_context();
    const EvalContext before = context;
    const EvalResult result = evaluate_expression(expression, context);
    check(!result.ok && result.error == expected, expression, eval_error_text(expected));
    if (result.ok || result.error != expected)
        std::printf("  got %.17g + %.17gi (%s)\n", double(result.value), double(result.imag), eval_error_text(result.error));
    check(same_context(context, before), expression, "error rolls back variables, Ans and RNG");
    value_is(evaluate_expression("2+3", context), expression, "ordinary arithmetic recovers after error", 5);
}

void syntax_error(const char* expression) {
    EvalContext context = fresh_context();
    const EvalContext before = context;
    const EvalResult result = evaluate_expression(expression, context);
    check(!result.ok, expression, "malformed syntax is rejected even in an inactive branch");
    check(same_context(context, before), expression, "syntax rejection preserves state");
}

void comparisons_and_precedence() {
    section = "comparison and Boolean precedence";
    struct Case { const char* expression; CalcReal expected; };
    const Case cases[] = {
        {"2+2==2+3", 0}, {"2+(2==2)+3", 6}, {"A==7", 1}, {"A != 7", 0},
        {"-2^2<-3", 1}, {"2^-2==.25", 1}, {"3! != 5", 1}, {"3! == 6", 1}, {"3!!=6", 0},
        {"1+2<4 and 3*2==6", 1}, {"0 or 1 and 0", 0}, {"1 or 0 and 0", 1},
        {"1 or 1 xor 1", 0}, {"1 xor 1 or 1", 1}, {"not(1 or 0)", 0},
        {"not(0) + 3==4", 1}, {"not(2-2)", 1}, {"not(-7)", 0},
        {"-2<X and X<50", 1}, {"3<2<1", 1}, {"1<2==1", 1},
        {"2==2<1", 0}, {"2<=2 and 2>=2", 1}, {"2 < 2 or 2 > 2", 0},
        {"2(1<3)+3not(0)", 5}, {"2 AND 3", 1}, {"0 Or 0", 0},
        {"2 xOr 0", 1}, {"NoT(0)", 1}, {"1e-2<.1", 1},
        {"(1+i)==(1+i)", 1}, {"(1+i)!=(1-i)", 1}, {"i==0", 0},
        {"i!=1", 1}, {"-0==0", 1}, {"(2+i)*((1+i)==(1+i))==2+i", 1},
    };
    for (const Case& item : cases) paths(item.expression, item.expected, 0, true);

    // Relations compare the represented operands, with no equality tolerance.
    EvalContext context = fresh_context();
    set_variable(context, 'B', std::nextafter(CalcReal(7), CalcReal(8)));
    value_is(evaluate_expression("A==B", context), "A==B", "adjacent represented reals differ", 0);
    value_is(evaluate_expression("A!=B", context), "A!=B", "adjacent represented reals are unequal", 1);
    set_variable(context, 'B', 7, std::numeric_limits<CalcReal>::denorm_min());
    value_is(evaluate_expression("A==B", context), "A==B", "subnormal imaginary component is significant", 0);
    value_is(evaluate_expression("A!=B", context), "A!=B", "strict complex component inequality", 1);
    CompiledExpression complex_test{};
    check(compile_expression("A==B", complex_test), "A==B", "variable equality compiles before complex fallback");
    if (complex_test.valid)
        value_is(evaluate_compiled_with_x_readonly(complex_test, context, 0), "A==B", "compiled equality checks tiny imaginary component", 0);
    const char* ordered[] = {"A<B", "A<=B", "A>B", "A>=B"};
    for (const char* expression : ordered) {
        const EvalResult result = evaluate_expression(expression, context);
        check(!result.ok && result.error == EvalError::Domain, expression, "ordering rejects every nonzero imaginary component");
    }
    const CalcReal nonfinite[] = {std::numeric_limits<CalcReal>::infinity(),
                                 -std::numeric_limits<CalcReal>::infinity(),
                                 std::numeric_limits<CalcReal>::quiet_NaN()};
    const char* finite_only[] = {"A==A", "A!=A", "A<0", "A and 1", "A or 0", "not(A)", "piecewise(7,A,8)"};
    for (CalcReal value : nonfinite) {
        set_variable(context, 'A', value);
        for (const char* expression : finite_only) {
            const EvalResult result = evaluate_expression(expression, context);
            check(!result.ok, expression, "nonfinite operands never become an ordinary truth value");
        }
    }
    context = fresh_context();

    const CalcReal values[] = {-std::numeric_limits<CalcReal>::max(), -2,
        -std::numeric_limits<CalcReal>::denorm_min(), -CalcReal(0), CalcReal(0),
        std::numeric_limits<CalcReal>::denorm_min(), 2, std::numeric_limits<CalcReal>::max()};
    const char* relation[] = {"A==B", "A!=B", "A<B", "A<=B", "A>B", "A>=B"};
    const char* logical[] = {"A and B", "A or B", "A xor B"};
    for (CalcReal a : values) for (CalcReal b : values) {
        set_variable(context, 'A', a);set_variable(context, 'B', b);
        const bool comparisons[] = {a == b, a != b, a < b, a <= b, a > b, a >= b};
        const bool booleans[] = {a != 0 && b != 0, a != 0 || b != 0, (a != 0) != (b != 0)};
        for (int i = 0; i < 6; ++i) {
            value_is(evaluate_expression(relation[i], context), relation[i], "finite extreme truth table", comparisons[i]);
            CompiledExpression compiled{};
            check(compile_expression(relation[i], compiled), relation[i], "truth table compiles");
            if (compiled.valid) value_is(evaluate_compiled_with_x_readonly(compiled, context, 0), relation[i],
                                        "compiled finite extreme truth table", comparisons[i]);
        }
        for (int i = 0; i < 3; ++i) value_is(evaluate_expression(logical[i], context), logical[i], "zero/nonzero truth table", booleans[i]);
        value_is(evaluate_expression("not(A)", context), "not(A)", "strict zero truth table", a == 0);
    }
    error_is("i<1", EvalError::Domain);
    error_is("not(1e-30*i)", EvalError::Domain);
    error_is("1 and 1e-30*i", EvalError::Domain);
    error_is("0 and (1/0)", EvalError::DivideByZero);
    error_is("1 or (1/0)", EvalError::DivideByZero);
    error_is("0 xor (1/0)", EvalError::DivideByZero);
    const char* malformed[] = {"1===1", "1!==1", "1<=>2", "1<", "<1", "1and2", "1 or", "and 1",
                               "not()", "not(1,2)", "1&&1", "1||0", "1 nand 1", "A = = 7"};
    for (const char* expression : malformed) syntax_error(expression);
}

void selection_and_composition() {
    section = "piecewise selection and composition";
    const struct { const char* expression; CalcReal expected; CalcReal imag; } cases[] = {
        {"piecewise(11,1)", 11, 0}, {"piecewise(11,-3,22)", 11, 0},
        {"piecewise(11,0,22)", 22, 0}, {"piecewise(11,0,22,1)", 22, 0},
        {"piecewise(11,1,22,1,33)", 11, 0}, {"piecewise(11,0,22,0,33)", 33, 0},
        {"piecewise(1,0,2,0,3,0,4,0,5,1)", 5, 0},
        {"piecewise(1,0,2,0,3,0,4,0,5,0,6)", 6, 0},
        {"PiEcEwIsE(11,0,22,1)", 22, 0}, {"piecewise (11,0,22,1)", 22, 0},
        {"piecewise(7,1,1/0,0)", 7, 0}, {"piecewise(1/0,0,7,1)", 7, 0},
        {"piecewise(7,1,Z,0)", 7, 0}, {"piecewise(7,1,8,Z)", 7, 0},
        {"piecewise(7,1,Z)", 7, 0}, {"piecewise(Z,0,7)", 7, 0},
        {"piecewise(7,1,1e9999,0)", 7, 0},
        {"piecewise(7,1,sum(sum(X,X,1,10000),Y,1,10000),1)", 7, 0},
        {"piecewise(7,1,piecewise(1,0),1)", 7, 0},
        {"piecewise(1+i,1,0)", 1, 1}, {"piecewise(0,0,2-3i)", 2, -3},
        {"piecewise(1,0,piecewise(2,0,3,1),1)", 3, 0},
        {"2+3piecewise(5,0,7,1)^2", 149, 0},
        {"piecewise(piecewise(3,1),piecewise(1,1),8)", 3, 0},
        {"piecewise(5,piecewise(i,0,1),9)", 5, 0},
        {"abs(piecewise(3+4i,1))", 5, 0},
        {"min(9,piecewise(3,0,4))", 4, 0},
        {"piecewise(2,1)+piecewise(3,0,5)", 7, 0},
        {"not(piecewise(0,1,2))", 1, 0},
        {"piecewise(5,2<3 and 4>=4,8)", 5, 0},
        {"piecewise(5,(1+i)==(1+i),8)", 5, 0},
        {"sum(piecewise(X,X<2,10),X,0,3)", 21, 0},
        {"sum(piecewise(X,X<2,10),X,0,3)==21", 1, 0},
        {"nDeriv(piecewise(X^2,X<0,X^3),X,-2)", -4, 0},
        {"fnInt(piecewise(X,X<0,2X),X,-1,1)", CalcReal(.5), 0},
    };
    for (const auto& item : cases) paths(item.expression, item.expected, item.imag, false,
        narrow ? CalcReal(3e-4) : CalcReal(2e-8));

    error_is("piecewise(1,0)", EvalError::Domain);
    error_is("piecewise(1,0,2,0)", EvalError::Domain);
    error_is("piecewise(1/0,1,7,1)", EvalError::DivideByZero);
    error_is("piecewise(7,0,1/0)", EvalError::DivideByZero);
    error_is("piecewise(7,1/0,8)", EvalError::DivideByZero);
    error_is("piecewise(7,Z,8)", EvalError::UnknownIdentifier);
    error_is("piecewise(7,1e-30*i,8)", EvalError::Domain);
    error_is("piecewise(7,1+1e-30*i,8)", EvalError::Domain);
    error_is("piecewise(7,piecewise(i,1,0),8)", EvalError::Domain);

    EvalContext context = fresh_context();
    set_variable(context, 'C', std::numeric_limits<CalcReal>::denorm_min());
    value_is(evaluate_expression("piecewise(7,C,8)", context), "piecewise(7,C,8)", "minimum subnormal condition is true", 7);
    set_variable(context, 'C', -std::numeric_limits<CalcReal>::denorm_min());
    value_is(evaluate_expression("piecewise(7,C,8)", context), "piecewise(7,C,8)", "negative subnormal condition is true", 7);
    set_variable(context, 'C', -CalcReal(0));
    value_is(evaluate_expression("piecewise(7,C,8)", context), "piecewise(7,C,8)", "negative zero condition is false", 8);
}

void syntax_and_assignment() {
    section = "piecewise syntax and assignment compatibility";
    const char* malformed[] = {
        "piecewise()", "piecewise(1)", "piecewise(1,)", "piecewise(,1)",
        "piecewise(1,1,)", "piecewise(1,1,,0)", "piecewise(1,1,2,,3)",
        "piecewise(1,1,2,0,3,0,4,0,5,0,6,0)",
        "piecewise(1,1,2+)", "piecewise(1,1,2+*3,0)", "piecewise(1,1,sin(),0)",
        "piecewise(1,1,min(1,),0)", "piecewise(1,1,normalpdf(),0)",
        "piecewise(1,1,unknown(2),0)", "piecewise(1,1,piecewise(3),0)",
        "piecewise(1,1,2,0", "piecewise(1,1,2,0))", "piecewise(1,1,(2)),0)",
        "piecewise(1,1,3,1<)", "piecewise(1,1,3,not())",
        "piecewise(7,A=1,8)", "piecewise(7,1->A,8)",
        "piecewise(7,sum(A=1,X,1,1),8)", "piecewise(7,piecewise(A=1,1),8)",
        "piecewise(7,1,8,A=1)", "piecewise(A=9,1,12)", "piecewise(9,0,B=12)",
        "piecewise(A=9,0,B=12)", "piecewise(4+i->B,1)", "piecewise(sum(A=X,X,1,2),1)",
    };
    for (const char* expression : malformed) syntax_error(expression);

    EvalContext context = fresh_context();
    value_is(evaluate_expression("A==7", context), "A==7", "comparison at leading assignment position", 1);
    check(context.variables[0] == 7, "A==7", "leading comparison never stores");
    value_is(evaluate_expression("A=4", context), "A=4", "single equals retains assignment", 4);
    check(context.variables[0] == 4, "A=4", "assignment changed the requested variable");
    value_is(evaluate_expression("A=piecewise(11,0,12)", context), "A=piecewise(11,0,12)", "outer assignment evaluates chosen result", 12);
    check(context.variables[0] == 12, "A=piecewise(11,0,12)", "outer assignment commits chosen value");
    value_is(evaluate_expression("piecewise(2+3i,1)->B", context), "piecewise(2+3i,1)->B", "outer store preserves complex value", 2, 3);
    check(context.variables[1] == 2 && context.variable_imag[1] == 3,
          "piecewise(2+3i,1)->B", "outer store commits both components");
    error_is("A+piecewise(A=1,1)", EvalError::Assignment);
    error_is("piecewise(A=9,0,B=12)", EvalError::Assignment);
    error_is("piecewise(4+i->B,1)", EvalError::Assignment);
}

void state_and_limits() {
    section = "state, limits and shared workspaces";
    EvalContext context = fresh_context();
    EvalContext expected = context;
    const EvalResult first = evaluate_expression("rand", expected);
    const std::uint32_t once = expected.rng_state;
    value_is(evaluate_expression("piecewise(rand,1,rand)", context), "piecewise(rand,1,rand)",
             "selected random branch runs exactly once", first.value);
    check(context.rng_state == once, "piecewise(rand,1,rand)", "inactive default consumes no RNG");
    context = fresh_context();expected = context;
    value_is(evaluate_expression("piecewise(rand,0,7)", context), "piecewise(rand,0,7)", "inactive first branch", 7);
    check(context.rng_state == expected.rng_state, "piecewise(rand,0,7)", "inactive random branch consumes no RNG");
    context = fresh_context();expected = context;
    const EvalResult condition_random = evaluate_expression("rand", expected);
    const EvalResult branch_random = evaluate_expression("rand", expected);
    check(condition_random.ok && condition_random.value != 0, "rand fixture", "condition draw is nonzero");
    value_is(evaluate_expression("piecewise(rand,rand,rand)", context), "piecewise(rand,rand,rand)",
             "condition precedes selected branch", branch_random.value);
    check(context.rng_state == expected.rng_state, "piecewise(rand,rand,rand)", "condition and selected branch consume exactly two draws");
    error_is("piecewise(rand,1)+1/0", EvalError::DivideByZero);
    error_is("A=piecewise(rand,1)+1/0", EvalError::DivideByZero);
    error_is("piecewise(A=rand,1)+1/0", EvalError::Assignment);
    error_is("piecewise(1,0,rand+1/0)", EvalError::DivideByZero);
    error_is("piecewise(sum(sum(X,X,1,10000),Y,1,10000),1)", EvalError::WorkLimit);

    // Special calls run before surrounding ordinary RPN, as for the existing
    // numerical functions. Check the documented sequence instead of assuming
    // ordinary left-to-right RNG order across that preprocessing boundary.
    context = fresh_context();expected = context;
    const CalcReal preprocessed_draw = evaluate_expression("rand", expected).value;
    const CalcReal surrounding_draw = evaluate_expression("rand", expected).value;
    value_is(evaluate_expression("rand-piecewise(rand,1)", context), "rand-piecewise(rand,1)",
             "special preprocessing consumes its random draw before surrounding RPN", surrounding_draw - preprocessed_draw);
    check(context.rng_state == expected.rng_state, "rand-piecewise(rand,1)", "documented mixed-expression RNG continuation");
    context = fresh_context();expected = context;
    evaluate_expression("rand", expected);
    const CalcReal left_value = evaluate_expression("rand", expected).value;
    evaluate_expression("rand", expected);
    const CalcReal right_value = evaluate_expression("rand", expected).value;
    value_is(evaluate_expression("piecewise(rand,rand)-piecewise(rand,rand)", context),
             "piecewise(rand,rand)-piecewise(rand,rand)", "sibling conditions and values run in source order", left_value - right_value);
    check(context.rng_state == expected.rng_state, "sibling random branches", "sibling RNG continuation consumes four draws");

    // Recursion is counted across assignment wrappers and lazy branch calls.
    // It must fail explicitly, recover, and never retain an exhausted budget.
    char nested[kExpressionCapacity]{};
    std::strcpy(nested, "piecewise(2,1,3)");
    for (int i = 0; i < 10; ++i) {
        const std::size_t length = std::strlen(nested);
        std::memmove(nested + 2, nested, length + 1);nested[0] = 'A';nested[1] = '=';
    }
    context = fresh_context();
    value_is(evaluate_expression(nested, context), nested, "bounded active recursion remains usable", 2);
    const std::size_t length = std::strlen(nested);
    std::memmove(nested + 2, nested, length + 1);nested[0] = 'A';nested[1] = '=';
    error_is(nested, EvalError::StackOverflow);

    // Compile handles refer to one shared workspace. Recursive special work
    // may invalidate a handle; it must never silently evaluate the wrong RPN.
    context = fresh_context();
    for (int i = 0; i < 40; ++i) {
        CompiledExpression original{};
        check(compile_expression("X+3", original), "X+3", "compile original cache resident");
        value_is(evaluate_expression("piecewise(sum(X,X,1,4),1)+piecewise(2,0,5)", context),
                 "nested cache users", "independent branch results survive nested cache changes", 15);
        const EvalResult old = evaluate_compiled_with_x_readonly(original, context, 8);
        check(!old.ok || (old.value == 11 && old.imag == 0), "X+3", "stale compiled handle is rejected or still correct");
        CompiledExpression renewed{};
        check(compile_expression("X+3", renewed), "X+3", "cache recompiles after nested evaluation");
        value_is(evaluate_compiled_with_x_readonly(renewed, context, 8), "X+3", "new compiled handle has original expression", 11);
        value_is(evaluate_expression("A==7 and B<0", context), "A==7 and B<0", "comparison RPN survives alternate special calls", 1);
    }
    const char* rejected[] = {"piecewise(7,1,2+)", "piecewise(7,1/0,8)", "piecewise(7,0)",
                              "piecewise(7,1,sin(),0)", "piecewise(7,A=1,8)"};
    for (const char* expression : rejected) {
        CompiledExpression original{};
        check(compile_expression("X+3", original), "X+3", "compile before failing lazy evaluation");
        const EvalResult failed = evaluate_expression(expression, context);
        check(!failed.ok, expression, "fixture fails during validation or selection");
        const EvalResult old = evaluate_compiled_with_x_readonly(original, context, 8);
        check(!old.ok || (old.value == 11 && old.imag == 0), expression,
              "failed validation cannot leave a wrong RPN behind a valid compiled handle");
    }
}

std::uint64_t next_bits(std::uint64_t& state) {
    state ^= state >> 12;state ^= state << 25;state ^= state >> 27;
    return state * UINT64_C(2685821657736338717);
}

CalcReal random_finite(std::uint64_t& state) {
    for (;;) {
        CalcReal value;
        const std::uint64_t bits = next_bits(state);
        if (narrow) {
            const std::uint32_t float_bits = static_cast<std::uint32_t>(bits);
            float rounded;
            std::memcpy(&rounded, &float_bits, sizeof(rounded));value = rounded;
        } else {
            double rounded;
            std::memcpy(&rounded, &bits, sizeof(rounded));value = rounded;
        }
        if (std::isfinite(value)) return value;
    }
}

bool relation(int index, CalcReal a, CalcReal b) {
    switch (index) {
        case 0: return a == b;
        case 1: return a != b;
        case 2: return a < b;
        case 3: return a <= b;
        case 4: return a > b;
        default: return a >= b;
    }
}

void generated_choices_and_relations() {
    section = "generated mathematical choices and relation chains";
    std::uint64_t random = UINT64_C(0x6a09e667f3bcc909);
    EvalContext context = fresh_context();
    for (int i = 0; i < 256; ++i) {
        const CalcReal a = CalcReal(int(next_bits(random) % 41) - 20);
        const CalcReal b = CalcReal(int(next_bits(random) % 41) - 20);
        const CalcReal x = CalcReal(int(next_bits(random) % 41) - 20);
        set_variable(context, 'A', a);set_variable(context, 'B', b);
        value_is(evaluate_expression("piecewise(A+B,A<B,A-B,A==B,A*B)", context),
                 "piecewise(A+B,A<B,A-B,A==B,A*B)", "changing variables select the mathematical case",
                 a < b ? a + b : a == b ? a - b : a * b);
        value_is(evaluate_expression("piecewise(A/B,B!=0,0)", context),
                 "piecewise(A/B,B!=0,0)", "guarded division evaluates only defined branch", b != 0 ? a / b : 0);
        value_is(evaluate_expression_with_x_readonly("piecewise(X^2,X>A,piecewise(-X,X<0,X))", context, x),
                 "piecewise(X^2,X>A,piecewise(-X,X<0,X))", "nested changing graph branches",
                 x > a ? x * x : x < 0 ? -x : x);
    }

    const char* operators[] = {"==", "!=", "<", "<=", ">", ">="};
    for (int first = 0; first < 6; ++first) for (int second = 0; second < 6; ++second) {
        char expression[32]{};
        std::snprintf(expression, sizeof(expression), "A%sB%sC", operators[first], operators[second]);
        CompiledExpression compiled{};
        check(compile_expression(expression, compiled), expression, "relation chain compiles");
        for (int a = -2; a <= 2; ++a) for (int b = -2; b <= 2; ++b) for (int c = -2; c <= 2; ++c) {
            set_variable(context, 'A', CalcReal(a));set_variable(context, 'B', CalcReal(b));set_variable(context, 'C', CalcReal(c));
            const CalcReal expected = relation(second, CalcReal(relation(first, CalcReal(a), CalcReal(b))), CalcReal(c));
            value_is(evaluate_expression(expression, context), expression, "all comparisons associate left-to-right", expected);
            if (compiled.valid)
                value_is(evaluate_compiled_with_x_readonly(compiled, context, 0), expression,
                         "compiled relation chain agrees with mathematical composition", expected);
        }
    }
}

void exact_complex_results() {
    section = "exact selected complex components";
    std::uint64_t random = UINT64_C(0x7170617076736263);
    EvalContext context = fresh_context();
    for (int i = 0; i < 512; ++i) {
        const CalcReal re = random_finite(random), im = random_finite(random);
        set_variable(context, 'A', re, im);
        value_is(evaluate_expression("piecewise(A,1,0)", context), "piecewise(A,1,0)",
                 "random finite components survive lazy substitution exactly", re, im);
        value_is(evaluate_expression("piecewise(0,0,A)", context), "piecewise(0,0,A)",
                 "random finite default components survive exactly", re, im);
        const EvalContext before = context;
        value_is(evaluate_expression_with_x_readonly("piecewise(A,X<0,0)", context, -1), "piecewise(A,X<0,0)",
                 "read-only branch preserves exact random components", re, im);
        check(same_context(context, before), "random complex selected value", "read-only result retains context");
    }
    const CalcReal boundaries[] = {0, -CalcReal(0), std::numeric_limits<CalcReal>::denorm_min(),
        -std::numeric_limits<CalcReal>::denorm_min(), std::numeric_limits<CalcReal>::min(),
        -std::numeric_limits<CalcReal>::min(), std::numeric_limits<CalcReal>::max(),
        -std::numeric_limits<CalcReal>::max()};
    for (CalcReal re : boundaries) for (CalcReal im : boundaries) {
        set_variable(context, 'A', re, im);
        value_is(evaluate_expression("piecewise(A,1)", context), "piecewise(A,1)",
                 "extreme finite real and imaginary components survive exactly", re, im);
    }
}

void overrides_and_graph_samples() {
    section = "override context and graph sampling";
    EvalContext context = fresh_context();
    set_variable(context, 'X', 42, 9);
    const EvalContext before = context;
    const char* expression = "piecewise(X^2,X<0,X+10)";
    for (int x = -100; x <= 100; ++x) {
        value_is(evaluate_expression_with_x_readonly(expression, context, CalcReal(x)), expression,
                 "graph samples follow changing override", x < 0 ? CalcReal(x * x) : CalcReal(x + 10));
        check(same_context(context, before), expression, "sampling retains stored complex X and context");
    }
    const char* nested = "sum(piecewise(Y,X<0,2Y),Y,1,3)";
    value_is(evaluate_expression_with_x_readonly(nested, context, -1), nested,
             "inner Y sampling preserves negative outer X override", 6);
    value_is(evaluate_expression_with_x_readonly(nested, context, 1), nested,
             "inner Y sampling preserves positive outer X override", 12);
    check(same_context(context, before), nested, "nested override scopes do not alter stored X or Y");
    const char* shadowed = "sum(piecewise(X,X<0,2X),X,-2,2)";
    value_is(evaluate_expression_with_x_readonly(shadowed, context, 100), shadowed,
             "inner sampling of X shadows outer X only inside body", 3);
    check(same_context(context, before), shadowed, "shadowed override is restored");

    CompiledExpression compiled{};
    check(compile_expression("X<0 or X==2", compiled), "X<0 or X==2", "comparison graph compiles");
    if (compiled.valid) {
        for (int x = -20; x <= 20; ++x)
            value_is(evaluate_compiled_with_x_readonly(compiled, context, CalcReal(x)), "X<0 or X==2",
                     "compiled changing X relation", x < 0 || x == 2);
        check(same_context(context, before), "X<0 or X==2", "compiled relation graph preserves context");
    }
}
}  // namespace

int main() {
    comparisons_and_precedence();
    selection_and_composition();
    syntax_and_assignment();
    state_and_limits();
    generated_choices_and_relations();
    exact_complex_results();
    overrides_and_graph_samples();
    std::printf("%d independent piecewise checks, %d failures (%s)\n", checks, failures, narrow ? "float" : "double");
    return failures ? 1 : 0;
}
