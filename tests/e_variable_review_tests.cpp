#include "calc/calculator.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <limits>

// Independent lexical, evaluator and public-key persistence checks for the
// reserved lowercase e constant versus the ordinary uppercase E variable.
namespace {
using namespace calc;
constexpr bool narrow = sizeof(CalcReal) == sizeof(float);
constexpr CalcReal kTolerance = narrow ? CalcReal(3e-6) : CalcReal(3e-12);
int checks = 0, failures = 0;
const char* current = "setup";
void check(bool condition, const char* message) {
    ++checks;
    if (!condition && ++failures <= 60) std::printf("FAIL [%s]: %s\n", current, message);
}
bool same(const EvalContext& a, const EvalContext& b) {
    return std::memcmp(a.variables, b.variables, sizeof(a.variables)) == 0 &&
           std::memcmp(a.variable_imag, b.variable_imag, sizeof(a.variable_imag)) == 0 &&
           std::memcmp(a.variable_valid, b.variable_valid, sizeof(a.variable_valid)) == 0 &&
           a.ans == b.ans && a.ans_imag == b.ans_imag &&
           a.degree_mode == b.degree_mode && a.rng_state == b.rng_state;
}
EvalContext context() {
    EvalContext c{};
    eval_context_init(c);
    c.ans = 37; c.ans_imag = -2;
    c.variables['E' - 'A'] = 11;
    c.variable_valid['E' - 'A'] = true;
    c.variables['X' - 'A'] = 2;
    c.variables['Y' - 'A'] = 7;
    c.variable_valid['Y' - 'A'] = true;
    return c;
}
bool near(CalcReal actual, CalcReal expected, CalcReal tolerance) {
    return std::isfinite(actual) && std::fabs(actual - expected) <=
           tolerance * std::fmax(CalcReal(1), std::fabs(expected));
}
void value(EvalResult result, CalcReal expected, CalcReal imag = 0,
           CalcReal tolerance = kTolerance) {
    const bool valid = result.ok && near(result.value, expected, tolerance) && near(result.imag, imag, tolerance);
    check(valid, "result agrees with the independent reference");
    if (!valid && failures <= 60) std::printf("  got %.17g%+.17gi (%s), expected %.17g%+.17gi\n",
        double(result.value), double(result.imag), eval_error_text(result.error), double(expected), double(imag));
}
void paths(const char* expression, const EvalContext& initial, CalcReal expected,
           CalcReal imag = 0, CalcReal tolerance = kTolerance, bool compilable = true) {
    current = expression;
    for (int repeat = 0; repeat < 2; ++repeat) {
        EvalContext c = initial;
        value(evaluate_expression(expression, c), expected, imag, tolerance);
        check(c.ans == expected || near(c.ans, expected, tolerance), "successful calculation updates Ans");
    }
    const EvalContext before = initial;
    value(evaluate_expression_with_x_readonly(expression, initial, initial.variables['X' - 'A']), expected, imag, tolerance);
    check(same(initial, before), "read-only evaluation preserves the caller's complete context");
    CompiledExpression compiled{};
    check(compile_expression(expression, compiled) == compilable, "compilation eligibility remains correct");
    if (compiled.valid) {
        value(evaluate_compiled_with_x_readonly(compiled, initial, initial.variables['X' - 'A']), expected, imag, tolerance);
        check(same(initial, before), "compiled evaluation preserves the caller's complete context");
    }
}
void error(const char* expression, EvalError expected, EvalContext initial = context()) {
    current = expression;
    const EvalContext before = initial;
    const EvalResult result = evaluate_expression(expression, initial);
    check(!result.ok && result.error == expected, "failure retains its specific error");
    check(same(initial, before), "failure rolls back variables, Ans and RNG");
}

void variable_and_constant_paths() {
    const CalcReal euler = CalcReal(std::exp(1.0));
    EvalContext c = context();
    paths("e", c, euler);
    paths("E", c, 11);
    paths("E+e", c, 11 + euler);
    paths("E-e", c, 11 - euler);
    paths("E^2+2*E+1", c, 144);
    paths("ln(e)", c, 1);
    paths("e^i", c, CalcReal(std::cos(1.0)), CalcReal(std::sin(1.0)));
    paths("E==e", c, 0);
    paths("E>e", c, 1);
    paths("E and e", c, 1);
    paths("piecewise(E,E>e,e)", c, 11, 0, kTolerance, false);
    paths("SIN(0)+CoS(0)+PI/pi", c, 2);

    c.variable_valid['E' - 'A'] = false;
    paths("e", c, euler);
    paths("2E3", c, 2000);
    error("E", EvalError::UnknownIdentifier, c);
    error("E+e", EvalError::UnknownIdentifier, c);
    paths("piecewise(7,1,E,0)", c, 7, 0, kTolerance, false);
    error("piecewise(E,1,7)", EvalError::UnknownIdentifier, c);
    CompiledExpression compiled{};
    current = "compiled E reads current presence and value";
    check(compile_expression("E+X", compiled), "E remains a compilable variable token");
    check(!evaluate_compiled_with_x_readonly(compiled, c, 3).ok, "unbound E fails in compiled evaluation");
    c.variable_valid['E' - 'A'] = true;
    for (int real = -8; real <= 8; ++real) {
        c.variables['E' - 'A'] = CalcReal(real);
        c.variable_imag['E' - 'A'] = CalcReal(real % 3);
        value(evaluate_compiled_with_x_readonly(compiled, c, 3), CalcReal(real + 3), CalcReal(real % 3));
    }
    c = context(); c.variable_imag['E' - 'A'] = 2;
    paths("E", c, 11, 2);
    paths("conj(E)", c, 11, -2);
    paths("E^2", c, 117, 44);
    paths("E==11+2i", c, 1);
    paths("real(E)+imag(E)", c, 13);
    error("E>0", EvalError::Domain, c);
    for (CalcReal real : {std::numeric_limits<CalcReal>::max(), -std::numeric_limits<CalcReal>::max(),
                         std::numeric_limits<CalcReal>::min(), std::numeric_limits<CalcReal>::denorm_min(),
                         -std::numeric_limits<CalcReal>::denorm_min()}) {
        c.variables[4] = real; c.variable_imag[4] = 0;
        paths("E", c, real, 0, 0);
        c.variable_imag[4] = std::numeric_limits<CalcReal>::denorm_min();
        paths("E", c, real, c.variable_imag[4], 0);
    }

    c = context();
    for (int i = 0; i < 26; ++i) {
        c.variables[i] = CalcReal(i + 31);
        c.variable_imag[i] = i == 'X' - 'A' ? 0 : CalcReal((i % 3) - 1);
        c.variable_valid[i] = true;
    }
    for (int i = 0; i < 26; ++i) {
        char expression[] = {char('A' + i), '\0'};
        paths(expression, c, c.variables[i], c.variable_imag[i]);
    }
    paths("e", c, euler); paths("i", c, 0, 1);
}

void scientific_literal_boundaries() {
    EvalContext c = context();
    const CalcReal euler = CalcReal(std::exp(1.0));
    struct Case { const char* expression; CalcReal expected; };
    const Case cases[] = {
        {"2e3", 2000}, {"2E3", 2000}, {"2e+3", 2000}, {"2E-3", CalcReal(.002)},
        {".25E2", 25}, {"2.E2", 200}, {"001E+02", 100}, {"1E00002", 100},
        {"1E0", 1}, {"0E9999", 0}, {"1E-9999", 0}, {"1e-9999", 0},
        {"2E", 22}, {"2 E", 22}, {"E2", 22}, {"2(E)", 22}, {"2*E+3", 25},
        {"2E+X", 24}, {"2E-X", 20}, {"2e", 2 * euler}, {"2e+X", 2 * euler + 2},
        {"1E2*E", 1100}, {"1e2E", 1100}, {"E*1E2", 1100}, {"2E3+E", 2011},
        {"E+2e3", 2011}, {"2e3e", 2000 * euler}, {"(1E2)E", 1100},
    };
    for (const Case& entry : cases) paths(entry.expression, c, entry.expected);
    const char* boundaries[] = {
        narrow ? "3.4028234663852886E38" : "1.7976931348623157E308",
        narrow ? "1.1754943508222875E-38" : "2.2250738585072014E-308",
        narrow ? "1.4012984643248171E-45" : "4.9406564584124654E-324",
        narrow ? "7.006492321624085E-46" : "2.4703282292062327E-324",
        narrow ? "7.006492321624086E-46" : "2.4703282292062328E-324",
        narrow ? "3.4028235677973366E38" : "1.7976931348623158E308",
    };
    for (const char* text : boundaries) {
        const CalcReal expected = narrow ? CalcReal(std::strtof(text, nullptr)) : CalcReal(std::strtod(text, nullptr));
        paths(text, c, expected, 0, 0);
    }
    error("1E9999", EvalError::Overflow);
    error("1e9999", EvalError::Overflow);
    paths("piecewise(7,1,1E9999,0)", c, 7, 0, kTolerance, false);
    error("piecewise(1E9999,1,7)", EvalError::Overflow);
    for (const char* invalid : {"1E+", "1e-", "1E2.3", "1EE3", "eE", "Efoo"}) {
        current = invalid; EvalContext trial = c;
        check(!evaluate_expression(invalid, trial).ok, "malformed exponent/identifier boundaries are rejected");
        check(same(trial, c), "invalid lexical boundary preserves context");
    }
    std::uint32_t random = 0x5219c43u;
    for (int sample = 0; sample < 160; ++sample) {
        random = random * 1664525u + 1013904223u;
        const int exponent = int(random % (narrow ? 100u : 660u)) - (narrow ? 55 : 340);
        char text[80]{};
        std::snprintf(text, sizeof(text), "%u.%09u%c%+d", 1 + random % 9u, random % 1000000000u,
                      sample % 2 ? 'e' : 'E', exponent);
        const CalcReal expected = narrow ? CalcReal(std::strtof(text, nullptr)) : CalcReal(std::strtod(text, nullptr));
        if (std::isfinite(expected)) paths(text, c, expected, 0, 0);
        else error(text, EvalError::Overflow, c);
    }
}

void scopes_assignments_and_rollback() {
    EvalContext c = context();
    struct Case { const char* expression; CalcReal expected; CalcReal tolerance; };
    const Case cases[] = {
        {"sum(E,E,1,4)", 10, kTolerance}, {"sum(E^2,E,-2,2)", 10, kTolerance},
        {"sum(e,E,1,3)", CalcReal(3 * std::exp(1.0)), kTolerance},
        {"fnInt(E,E,0,2)", 2, CalcReal(1e-5)},
        {"fnInt(e^E,E,0,1)", CalcReal(std::exp(1.0) - 1), CalcReal(1e-5)},
        {"nDeriv(E^2,E,3,1)", 6, kTolerance},
        {"nDeriv(E^2,E,3)", 6, narrow ? CalcReal(.001) : CalcReal(1e-8)},
        {"fMin((E-2)^2,E,-5,5)", 2, CalcReal(1e-5)},
        {"fMax(-(E+1)^2,E,-4,3)", -1, CalcReal(1e-5)},
        {"sum(sum(E+Y,Y,1,2),E,1,2)", 12, kTolerance},
        {"sum(sum(E,E,1,2)+E,E,1,3)", 15, kTolerance},
        {"sum(sum(E,E,1,E),E,1,3)", 10, kTolerance},
        {"sum(E,E,1,E)", 66, kTolerance},
        {"sum(piecewise(E,E>1,0),E,1,3)", 5, kTolerance},
        {"fnInt(E+sum(E+Y,Y,1,2),E,0,1)", CalcReal(4.5), CalcReal(1e-5)},
        {"sum(fnInt(E+Y,Y,0,1),E,1,3)", CalcReal(7.5), CalcReal(1e-5)},
        {"sum(fnInt(E+Y,E,0,1),Y,1,3)", CalcReal(7.5), CalcReal(1e-5)},
    };
    for (const Case& entry : cases) {
        paths(entry.expression, c, entry.expected, 0, entry.tolerance, false);
        EvalContext trial = c;
        evaluate_expression(entry.expression, trial);
        check(trial.variables['E' - 'A'] == 11 && trial.variable_imag['E' - 'A'] == 0,
              "sampled E does not replace stored E");
    }
    for (int i = 0; i < 26; ++i) {
        char expression[48]{};
        std::snprintf(expression, sizeof(expression), "sum(%c,%c,1,3)", 'A' + i, 'A' + i);
        paths(expression, c, 6, 0, kTolerance, false);
    }
    c.variable_imag['E' - 'A'] = 3;
    paths("sum(E,E,1,3)", c, 6, 0, kTolerance, false);
    paths("fnInt(E,E,0,1)", c, CalcReal(.5), 0, CalcReal(1e-5), false);
    // Assignment and sampled-variable target spelling remains case-insensitive;
    // this legacy rule does not change lowercase e's value in an expression.
    paths("sum(E,e,1,3)", c, 6, 0, kTolerance, false);
    paths("sum(e,e,1,3)", c, CalcReal(3 * std::exp(1.0)), 0, kTolerance, false);

    c = context(); current = "E stores and Ans";
    value(evaluate_expression("E=4+3i", c), 4, 3);
    check(c.variable_valid[4] && c.variables[4] == 4 && c.variable_imag[4] == 3 && c.ans == 4 && c.ans_imag == 3,
          "assignment stores both components and updates Ans");
    paths("E", c, 4, 3);
    value(evaluate_expression("E+1->E", c), 5, 3);
    paths("E", c, 5, 3);
    paths("e", c, CalcReal(std::exp(1.0)));
    error("E=Z", EvalError::UnknownIdentifier, c);
    error("E=rand+1/0", EvalError::DivideByZero, c);
    error("sum(E=E+1,E,1,2)+1/0", EvalError::DivideByZero, c);
    error("piecewise(E=2,1,0)", EvalError::Assignment, c);
    error("fnInt(E=2,E,0,1)", EvalError::Assignment, c);
    error("sum(E/0,E,1,3)", EvalError::DivideByZero, c);
    error("sum(1e9999,E,1,3)", EvalError::Overflow, c);
    error("sum(sum(E,E,1,10000),Y,1,10000)", EvalError::WorkLimit, c);
    char deep[64]{};
    for (int i = 0; i < 12; ++i) std::strcat(deep, "E=");
    std::strcat(deep, "rand");
    error(deep, EvalError::StackOverflow, c);
    c = context();
    value(evaluate_expression("sum(E=E+1,E,1,2)", c), 5);
    check(c.variables[4] == 3 && c.variable_imag[4] == 0, "successful legacy sum stores commit to E");
    c = context();
    value(evaluate_expression("fnInt(E,E,A=0,B=2)", c), 2, 0, CalcReal(1e-5));
    check(c.variables[0] == 0 && c.variables[1] == 2 && c.variables[4] == 11,
          "bound assignments commit once without replacing scoped E");
    current = "legacy lowercase assignment targets";
    value(evaluate_expression("e=19", c), 19);
    check(c.variables[4] == 19, "lowercase assignment target continues to address uppercase E");
    paths("E", c, 19); paths("e", c, CalcReal(std::exp(1.0)));
    value(evaluate_expression("23->e", c), 23);
    check(c.variables[4] == 23, "lowercase store-arrow target continues to address uppercase E");
    paths("E", c, 23); paths("e", c, CalcReal(std::exp(1.0)));
}

Color pixels[kLcdWidth * kLcdHeight]{};
unsigned char record[kSessionSnapshotSize]{};
bool record_present = false;
bool read_record(void*, const char* key, void* out, std::size_t size) {
    if (!record_present || std::strcmp(key, "session-v1") || size != sizeof(record)) return false;
    std::memcpy(out, record, size); return true;
}
bool write_record(void*, const char* key, const void* data, std::size_t size) {
    if (std::strcmp(key, "session-v1") || size != sizeof(record)) return false;
    std::memcpy(record, data, size); record_present = true; return true;
}
Platform platform{{pixels, kLcdWidth, kLcdHeight}, {nullptr, read_record, write_record}, {}, {}};
void press(Key key) { calc_key_down(key); calc_key_up(key); }
void save() {
    const auto status = calc_save_state();
    check(status == PersistenceStatus::Saved || status == PersistenceStatus::Unchanged, "session stays valid");
}
CalcReal number(std::size_t offset) {
    std::uint64_t bits = 0;
    for (std::size_t i = 0; i < sizeof(CalcReal); ++i) bits |= std::uint64_t(record[offset + i]) << (i * 8);
    CalcReal result{};
    if constexpr (narrow) { const std::uint32_t small = std::uint32_t(bits); std::memcpy(&result, &small, sizeof(result)); }
    else std::memcpy(&result, &bits, sizeof(result));
    return result;
}
constexpr std::size_t kAns = 24 + 26 * (1 + 2 * sizeof(CalcReal));
const Key alpha_keys[] = {
    Key::Math, Key::Apps, Key::Program, Key::Power, Key::Sin, Key::Cos, Key::Tan,
    Key::FracDecimal, Key::Square, Key::Comma, Key::LParen, Key::RParen, Key::Divide,
    Key::Log, Key::Digit7, Key::Digit8, Key::Digit9, Key::Multiply, Key::Ln,
    Key::Digit4, Key::Digit5, Key::Digit6, Key::Subtract, Key::Store, Key::Digit1, Key::Digit2
};
void integer(int input) {
    char text[16]{}; std::snprintf(text, sizeof(text), "%d", input);
    for (const char* p = text; *p; ++p) press(static_cast<Key>(int(Key::Digit0) + *p - '0'));
}
void physical_storage_and_restart() {
    current = "all 26 physical alpha-variable stores";
    record_present = false; calc_init(platform);
    for (int i = 0; i < 26; ++i) {
        integer(100 + i); press(Key::Store); press(Key::Alpha); press(alpha_keys[i]); press(Key::Enter); save();
        const std::size_t offset = 24 + i * (1 + 2 * sizeof(CalcReal));
        check(record[offset] == 1 && number(offset + 1) == 100 + i && number(offset + 1 + sizeof(CalcReal)) == 0,
              "the physical store key writes the requested variable slot");
        check(calc_debug_home_expression()[0] == '\0', "successful store clears the Home draft");
    }
    calc_init(platform); check(calc_persistence_status() == PersistenceStatus::Restored, "all variable slots restore through session-v1");
    for (int i = 0; i < 26; ++i) {
        press(Key::Alpha); press(alpha_keys[i]); press(Key::Enter); save();
        check(number(kAns) == 100 + i && number(kAns + sizeof(CalcReal)) == 0,
              "every restored variable is readable through its physical alpha key");
    }
    current = "Euler and E remain distinct after restart";
    press(Key::Second); press(Key::Divide); press(Key::Add); press(Key::Alpha); press(Key::Sin); press(Key::Enter); save();
    check(near(number(kAns), CalcReal(std::exp(1.0) + 104), kTolerance), "physical Euler plus variable E evaluates distinctly");
    integer(2); press(Key::Multiply); press(Key::Alpha); press(Key::Sin); press(Key::Add); integer(1); press(Key::Enter); save();
    check(number(kAns) == 209, "explicit multiplication separates physical variable E from scientific notation");
    integer(2); press(Key::Multiply); press(Key::Second); press(Key::Divide); press(Key::Multiply); integer(3); press(Key::Enter); save();
    check(near(number(kAns), CalcReal(6 * std::exp(1.0)), kTolerance), "explicit multiplication separates Euler from scientific notation");
    integer(3); press(Key::Add); integer(4); press(Key::Imaginary); press(Key::Store); press(Key::Alpha); press(Key::Sin); press(Key::Enter); save();
    calc_init(platform); press(Key::Alpha); press(Key::Sin); press(Key::Enter); save();
    check(number(kAns) == 3 && number(kAns + sizeof(CalcReal)) == 4, "complex E survives restart and physical recall");
    press(Key::Second); press(Key::Divide); press(Key::Enter); save();
    check(near(number(kAns), CalcReal(std::exp(1.0)), kTolerance) && number(kAns + sizeof(CalcReal)) == 0,
          "restored complex E does not change the Euler constant");
}
} // namespace

int main() {
    variable_and_constant_paths(); scientific_literal_boundaries(); scopes_assignments_and_rollback();
    physical_storage_and_restart();
    std::printf("%d independent E-variable checks, %d failures (%s)\n", checks, failures, narrow ? "float" : "double");
    return failures ? 1 : 0;
}
