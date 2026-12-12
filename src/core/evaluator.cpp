#include "calc/calculator.hpp"
#include "calc/distributions.hpp"
#include "calc/integration.hpp"
#include "calc/differentiation.hpp"
#include "calc/extrema.hpp"
#include "calc/number_format.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

namespace calc {
namespace {

constexpr int kMaxTokens = 96;
constexpr int kMaxStack = 32;
constexpr char kAutoOpenParen = '\x1c';
constexpr char kAutoCloseParen = '\x1d';

constexpr CalcReal real(double value) {
    return static_cast<CalcReal>(value);
}

constexpr CalcReal kPi = real(3.1415926535897932384626433832795);
constexpr CalcReal kE = real(2.7182818284590452353602874713527);

enum class TokenKind : std::uint8_t {
    Number,
    Variable,
    Operator,
    Function,
    LParen
};

enum class Function : std::uint8_t {
    Sin,
    Cos,
    Tan,
    ASin,
    ACos,
    ATan,
    Sqrt,
    Root,
    Log,
    Ln,
    Abs,
    Round,
    IPart,
    FPart,
    Int,
    Min,
    Max,
    Lcm,
    Gcd,
    Remainder,
    LogBase,
    Conj,
    Real,
    Imag,
    Angle,
    Rand,
    RandInt,
    RandNorm,
    RandBin,
    RandIntNoRep,
    NPr,
    NCr,
    Factorial,
    Not,
    NormalPdf, NormalCdf, InvNorm,
    TPdf, TCdf, InvT,
    ChiSquarePdf, ChiSquareCdf,
    FPdf, FCdf,
    BinomialPdf, BinomialCdf, InvBinom,
    PoissonPdf, PoissonCdf,
    GeometricPdf, GeometricCdf,
    Sinh, Cosh, Tanh, ASinh, ACosh, ATanh
};

bool is_distribution(Function function) {
    return function >= Function::NormalPdf && function <= Function::GeometricCdf;
}

bool is_hyperbolic(Function function) {
    return function >= Function::Sinh && function <= Function::ATanh;
}

EvalError hyperbolic_value(Function function, CalcReal argument, CalcReal& value) {
    if (!std::isfinite(argument)) return EvalError::Domain;
    // These scalar functions are real-only and independent of angle mode.
    // libm preserves tiny arguments and avoids premature overflow in exp/log
    // identities, including sinh/cosh just beyond log(maximum finite value).
    switch (function) {
        case Function::Sinh: value = std::sinh(argument); break;
        case Function::Cosh: value = std::cosh(argument); break;
        case Function::Tanh: value = std::tanh(argument); break;
        case Function::ASinh: value = std::asinh(argument); break;
        case Function::ACosh:
            if (argument < real(1.0)) return EvalError::Domain;
            value = std::acosh(argument);
            break;
        case Function::ATanh:
            if (argument <= real(-1.0) || argument >= real(1.0)) return EvalError::Domain;
            value = std::atanh(argument);
            break;
        default: return EvalError::UnexpectedToken;
    }
    return std::isfinite(value) ? EvalError::None : EvalError::Overflow;
}

Distribution distribution_function(Function function) {
    return static_cast<Distribution>(static_cast<unsigned>(function) - static_cast<unsigned>(Function::NormalPdf));
}

struct Token {
    TokenKind kind;
    CalcReal number;
    CalcReal imag;
    char op;
    char variable;
    Function function;
    int arity;
    int pos;
};

struct ParseState {
    Token output[kMaxTokens];
    int output_count;
    Token operators[kMaxTokens];
    int operator_count;
    EvalError error;
    int error_pos;
};

// Evaluation is single-threaded. Keep the large fixed workspaces out of the
// RP2350 core stack and reuse compiled RPN for graph samples.
ParseState g_cached_parse{};
char g_cached_source[kExpressionCapacity]{};
bool g_cached_parse_valid = false;
std::uint32_t g_compile_generation = 0;

// Numerical functions may recursively evaluate other numerical functions. Their
// individual loop limits do not bound the product of those loops, so every
// public evaluation shares this work allowance across all of its samples.
// Units count expression entries, RPN tokens, and variable-length math loops;
// this is a deterministic work bound, not a device wall-clock deadline.
constexpr unsigned kEvaluationWorkLimit = 100000;
// Twelve active frames leave stack space for numerical-sample helpers, the
// context transaction, and libm on the RP2350's 16 KB calculator stack.
constexpr unsigned kEvaluationDepthLimit = 12;
unsigned g_evaluation_work_remaining = 0;
unsigned g_evaluation_depth = 0;
char g_override_variables[kEvaluationDepthLimit]{};
CalcReal g_override_values[kEvaluationDepthLimit]{};
EvalError g_evaluation_limit_error = EvalError::None;

void reset_evaluation_work() {
    g_evaluation_work_remaining = kEvaluationWorkLimit;
    g_evaluation_depth = 0;
    g_evaluation_limit_error = EvalError::None;
}

bool consume_evaluation_work(unsigned units) {
    if (g_evaluation_limit_error != EvalError::None) return false;
    if (units > g_evaluation_work_remaining) {
        g_evaluation_limit_error = EvalError::WorkLimit;
        return false;
    }
    g_evaluation_work_remaining -= units;
    return true;
}

struct EvaluationFrame {
    bool active = false;

    EvaluationFrame(char variable = '\0', CalcReal value = real(0.0)) {
        // A 95-character assignment chain otherwise reaches 48 frames. Cap
        // recursive stack use independently of the arithmetic work allowance.
        if (g_evaluation_depth >= kEvaluationDepthLimit) {
            g_evaluation_limit_error = EvalError::StackOverflow;
        } else if (consume_evaluation_work(1)) {
            g_override_variables[g_evaluation_depth] = variable;
            g_override_values[g_evaluation_depth] = value;
            ++g_evaluation_depth;
            active = true;
        }
    }

    ~EvaluationFrame() {
        if (active) --g_evaluation_depth;
    }
};

bool inherited_override(char variable, CalcReal& value) {
    for (unsigned i = g_evaluation_depth; i > 0; --i) {
        if (g_override_variables[i - 1] == variable) {
            value = g_override_values[i - 1];
            return true;
        }
    }
    return false;
}

bool same_word(const char* text, int len, const char* word) {
    const int word_len = static_cast<int>(std::strlen(word));
    if (len != word_len) {
        return false;
    }
    for (int i = 0; i < len; ++i) {
        if (std::tolower(static_cast<unsigned char>(text[i])) != word[i]) {
            return false;
        }
    }
    return true;
}

bool is_open_paren(char ch) {
    return ch == '(' || ch == kAutoOpenParen;
}

bool is_close_paren(char ch) {
    return ch == ')' || ch == kAutoCloseParen;
}

bool is_right_assoc(char op) {
    return op == '^' || op == '~';
}

int precedence(char op) {
    switch (op) {
        case '^': return 7;
        case '~': return 6;
        case '*':
        case '/': return 5;
        case '+':
        case '-': return 4;
        case '=': case '!': case '<': case '>': case '[': case ']': return 3;
        case '&': return 2;
        case '|': case '#': return 1;
        default: return 0;
    }
}

void set_error(ParseState& state, EvalError error, int pos) {
    if (state.error == EvalError::None) {
        state.error = error;
        state.error_pos = pos;
    }
}

bool valid_arity(Function function, int arity);

bool push_output(ParseState& state, const Token& token) {
    if (token.kind == TokenKind::Function && !valid_arity(token.function, token.arity)) {
        set_error(state, EvalError::UnexpectedToken, token.pos);
        return false;
    }
    if (state.output_count >= kMaxTokens) {
        set_error(state, EvalError::TooManyTokens, token.pos);
        return false;
    }
    state.output[state.output_count++] = token;
    return true;
}

bool push_operator(ParseState& state, const Token& token) {
    if (state.operator_count >= kMaxTokens) {
        set_error(state, EvalError::TooManyTokens, token.pos);
        return false;
    }
    state.operators[state.operator_count++] = token;
    return true;
}

bool pop_operator_to_output(ParseState& state) {
    if (state.operator_count <= 0) {
        set_error(state, EvalError::UnexpectedToken, 0);
        return false;
    }
    return push_output(state, state.operators[--state.operator_count]);
}

bool push_binary_operator(ParseState& state, char op, int pos) {
    Token token{};
    token.kind = TokenKind::Operator;
    token.op = op;
    token.pos = pos;

    // A prefix sign starts an operand. In particular, the minus in 2^-2
    // must not pop the waiting power before its right operand exists.
    while (op != '~' && state.operator_count > 0) {
        const Token top = state.operators[state.operator_count - 1];
        if (top.kind != TokenKind::Operator && top.kind != TokenKind::Function) {
            break;
        }
        if (top.kind == TokenKind::Function ||
            precedence(top.op) > precedence(op) ||
            (precedence(top.op) == precedence(op) && !is_right_assoc(op))) {
            if (!pop_operator_to_output(state)) {
                return false;
            }
        } else {
            break;
        }
    }

    return push_operator(state, token);
}

bool parse_function(const char* name, int len, Function& function) {
    static constexpr struct { const char* name; Function function; } distributions[] = {
        {"normalpdf", Function::NormalPdf}, {"normalcdf", Function::NormalCdf}, {"invnorm", Function::InvNorm},
        {"tpdf", Function::TPdf}, {"tcdf", Function::TCdf}, {"invt", Function::InvT},
        {"chi2pdf", Function::ChiSquarePdf}, {"chi2cdf", Function::ChiSquareCdf},
        {"chipdf", Function::ChiSquarePdf}, {"chicdf", Function::ChiSquareCdf},
        {"fpdf", Function::FPdf}, {"fcdf", Function::FCdf},
        {"binompdf", Function::BinomialPdf}, {"binomcdf", Function::BinomialCdf}, {"invbinom", Function::InvBinom},
        {"poissonpdf", Function::PoissonPdf}, {"poissoncdf", Function::PoissonCdf},
        {"geometpdf", Function::GeometricPdf}, {"geometcdf", Function::GeometricCdf},
    };
    for (const auto& entry : distributions) {
        if (same_word(name, len, entry.name)) { function = entry.function; return true; }
    }
    static constexpr struct { const char* name; Function function; } hyperbolics[] = {
        {"sinh", Function::Sinh}, {"cosh", Function::Cosh}, {"tanh", Function::Tanh},
        {"asinh", Function::ASinh}, {"acosh", Function::ACosh}, {"atanh", Function::ATanh},
    };
    for (const auto& entry : hyperbolics) {
        if (same_word(name, len, entry.name)) { function = entry.function; return true; }
    }
    if (same_word(name, len, "sin")) {
        function = Function::Sin;
        return true;
    }
    if (same_word(name, len, "cos")) {
        function = Function::Cos;
        return true;
    }
    if (same_word(name, len, "tan")) {
        function = Function::Tan;
        return true;
    }
    if (same_word(name, len, "asin")) {
        function = Function::ASin;
        return true;
    }
    if (same_word(name, len, "acos")) {
        function = Function::ACos;
        return true;
    }
    if (same_word(name, len, "atan")) {
        function = Function::ATan;
        return true;
    }
    if (same_word(name, len, "sqrt")) {
        function = Function::Sqrt;
        return true;
    }
    if (same_word(name, len, "root")) {
        function = Function::Root;
        return true;
    }
    if (same_word(name, len, "log")) {
        function = Function::Log;
        return true;
    }
    if (same_word(name, len, "ln")) {
        function = Function::Ln;
        return true;
    }
    if (same_word(name, len, "abs")) {
        function = Function::Abs;
        return true;
    }
    if (same_word(name, len, "round")) {
        function = Function::Round;
        return true;
    }
    if (same_word(name, len, "ipart")) {
        function = Function::IPart;
        return true;
    }
    if (same_word(name, len, "fpart")) {
        function = Function::FPart;
        return true;
    }
    if (same_word(name, len, "int")) {
        function = Function::Int;
        return true;
    }
    if (same_word(name, len, "min")) {
        function = Function::Min;
        return true;
    }
    if (same_word(name, len, "max")) {
        function = Function::Max;
        return true;
    }
    if (same_word(name, len, "lcm")) {
        function = Function::Lcm;
        return true;
    }
    if (same_word(name, len, "gcd")) {
        function = Function::Gcd;
        return true;
    }
    if (same_word(name, len, "remainder")) {
        function = Function::Remainder;
        return true;
    }
    if (same_word(name, len, "logbase")) {
        function = Function::LogBase;
        return true;
    }
    if (same_word(name, len, "conj")) {
        function = Function::Conj;
        return true;
    }
    if (same_word(name, len, "real")) {
        function = Function::Real;
        return true;
    }
    if (same_word(name, len, "imag")) {
        function = Function::Imag;
        return true;
    }
    if (same_word(name, len, "angle")) {
        function = Function::Angle;
        return true;
    }
    if (same_word(name, len, "rand")) {
        function = Function::Rand;
        return true;
    }
    if (same_word(name, len, "randint")) {
        function = Function::RandInt;
        return true;
    }
    if (same_word(name, len, "randnorm")) {
        function = Function::RandNorm;
        return true;
    }
    if (same_word(name, len, "randbin")) {
        function = Function::RandBin;
        return true;
    }
    if (same_word(name, len, "randintnorep")) {
        function = Function::RandIntNoRep;
        return true;
    }
    if (same_word(name, len, "npr")) {
        function = Function::NPr;
        return true;
    }
    if (same_word(name, len, "ncr")) {
        function = Function::NCr;
        return true;
    }
    if (same_word(name, len, "not")) { function = Function::Not; return true; }
    return false;
}

// Enough bits for every decimal mantissa accepted by the expression buffer,
// plus the shift needed to round its smallest representable binary result.
constexpr int kDecimalWords = (4 * kExpressionCapacity -
    (std::numeric_limits<CalcReal>::min_exponent - std::numeric_limits<CalcReal>::digits) + 63) / 32;

struct DecimalInteger {
    std::uint32_t words[kDecimalWords]{};
    int used = 0;

    bool multiply_ten_add(unsigned digit) {
        std::uint64_t carry = digit;
        for (int i = 0; i < used; ++i) {
            const std::uint64_t next = static_cast<std::uint64_t>(words[i]) * 10u + carry;
            words[i] = static_cast<std::uint32_t>(next);
            carry = next >> 32;
        }
        if (carry != 0u) {
            if (used == kDecimalWords) return false;
            words[used++] = static_cast<std::uint32_t>(carry);
        }
        return true;
    }

    int bits() const {
        if (used == 0) return 0;
        int count = (used - 1) * 32;
        for (std::uint32_t high = words[used - 1]; high != 0u; high >>= 1) ++count;
        return count;
    }

    std::uint32_t shifted_word(int index, int shift) const {
        const int source = index - shift / 32;
        const int part = shift % 32;
        const std::uint32_t low = source >= 0 && source < used ? words[source] : 0u;
        const std::uint32_t high = part != 0 && source > 0 && source <= used ? words[source - 1] : 0u;
        return part == 0 ? low : (low << part) | (high >> (32 - part));
    }

    // Compare this integer to other * 2^shift without a third workspace.
    int compare_shifted(const DecimalInteger& other, int shift) const {
        const int own_bits = bits();
        const int other_bits = other.used == 0 ? 0 : other.bits() + shift;
        if (own_bits != other_bits) return own_bits < other_bits ? -1 : 1;
        for (int i = used - 1; i >= 0; --i) {
            const std::uint32_t rhs = other.shifted_word(i, shift);
            if (words[i] != rhs) return words[i] < rhs ? -1 : 1;
        }
        return 0;
    }

    bool shift_left(int shift) {
        if (used == 0 || shift == 0) return true;
        const int total_bits = bits() + shift;
        if (total_bits > 32 * kDecimalWords) return false;
        const int next_used = (total_bits + 31) / 32;
        for (int i = next_used - 1; i >= 0; --i) words[i] = shifted_word(i, shift);
        used = next_used;
        return true;
    }

    void subtract_shifted(const DecimalInteger& other, int shift) {
        std::uint64_t borrow = 0;
        for (int i = 0; i < used; ++i) {
            const std::uint64_t rhs = static_cast<std::uint64_t>(other.shifted_word(i, shift)) + borrow;
            const std::uint32_t previous = words[i];
            words[i] = static_cast<std::uint32_t>(static_cast<std::uint64_t>(previous) - rhs);
            borrow = static_cast<std::uint64_t>(previous) < rhs ? 1u : 0u;
        }
        while (used > 0 && words[used - 1] == 0u) --used;
    }
};

bool decimal_to_real(DecimalInteger& numerator, int decimal_exponent, int significant_digits, CalcReal& value) {
    value = real(0.0);
    if (numerator.used == 0) return true;
    const int magnitude = significant_digits + decimal_exponent - 1;
    if (magnitude > std::numeric_limits<CalcReal>::max_exponent10) {
        value = std::numeric_limits<CalcReal>::infinity();
        return false;
    }
    // Below these decimal decades even rounding up cannot reach half the
    // minimum subnormal. Reject huge exponents before constructing powers.
    constexpr int smallest_decade = sizeof(CalcReal) == sizeof(float) ? -46 : -324;
    if (magnitude < smallest_decade) return true;
    if (decimal_exponent == 0 && numerator.used <= 2) {
        const std::uint64_t integer = numerator.words[0] |
            (numerator.used == 2 ? static_cast<std::uint64_t>(numerator.words[1]) << 32 : 0u);
        value = static_cast<CalcReal>(integer);
        return true;
    }

    DecimalInteger denominator{};
    denominator.words[0] = 1u;
    denominator.used = 1;
    DecimalInteger& scaled = decimal_exponent < 0 ? denominator : numerator;
    const int scale_digits = decimal_exponent < 0 ? -decimal_exponent : decimal_exponent;
    for (int i = 0; i < scale_digits; ++i) {
        if (!scaled.multiply_ten_add(0u)) return false;
    }

    int exponent = numerator.bits() - denominator.bits();
    const int comparison = exponent >= 0 ? numerator.compare_shifted(denominator, exponent)
                                         : -denominator.compare_shifted(numerator, -exponent);
    if (comparison < 0) --exponent;
    constexpr int precision = std::numeric_limits<CalcReal>::digits;
    constexpr int subnormal_exponent = std::numeric_limits<CalcReal>::min_exponent - precision;
    int unit_exponent = exponent - (precision - 1);
    if (unit_exponent < subnormal_exponent) unit_exponent = subnormal_exponent;
    if (unit_exponent < 0) {
        if (!numerator.shift_left(-unit_exponent)) return false;
    } else if (!denominator.shift_left(unit_exponent)) {
        return false;
    }

    std::uint64_t significand = 0;
    for (int bit = numerator.bits() - denominator.bits(); bit >= 0; --bit) {
        if (bit > precision) return false;
        if (numerator.compare_shifted(denominator, bit) >= 0) {
            numerator.subtract_shifted(denominator, bit);
            significand |= std::uint64_t(1) << bit;
        }
    }
    // The remainder resolves the final bit exactly, including midpoint ties.
    const int halfway = denominator.compare_shifted(numerator, 1);
    if (halfway < 0 || (halfway == 0 && (significand & 1u) != 0u)) ++significand;
    value = std::ldexp(static_cast<CalcReal>(significand), unit_exponent);
    return std::isfinite(value);
}

bool parse_number(const char* text, int& pos, CalcReal& value, bool syntax_only = false) {
    const int start = pos;
    DecimalInteger mantissa{};
    int significant_digits = 0;
    int decimal_exponent = 0;
    bool saw_digit = false;
    bool fraction = false;
    value = real(0.0);
    while (std::isdigit(static_cast<unsigned char>(text[pos])) || (!fraction && text[pos] == '.')) {
        if (text[pos] == '.') {
            fraction = true;
            ++pos;
            continue;
        }
        saw_digit = true;
        if (!syntax_only && !mantissa.multiply_ten_add(static_cast<unsigned>(text[pos] - '0'))) return false;
        if (mantissa.used != 0) ++significant_digits;
        if (fraction) --decimal_exponent;
        ++pos;
    }
    if (!saw_digit) {
        pos = start;
        return false;
    }
    int exponent = 0;
    int exponent_sign = 1;
    if (text[pos] == 'e' || text[pos] == 'E') {
        const int exponent_start = pos;
        ++pos;
        if (text[pos] == '+' || text[pos] == '-') {
            exponent_sign = text[pos] == '-' ? -1 : 1;
            ++pos;
        }
        bool saw_exponent_digit = false;
        while (std::isdigit(static_cast<unsigned char>(text[pos]))) {
            saw_exponent_digit = true;
            if (exponent < 1000) exponent = exponent * 10 + (text[pos] - '0');
            ++pos;
        }
        if (!saw_exponent_digit) pos = exponent_start;
    }
    return syntax_only || decimal_to_real(mantissa, decimal_exponent + exponent * exponent_sign, significant_digits, value);
}

bool append_char(char* out, int& pos, int cap, char ch) {
    if (pos + 1 >= cap) {
        return false;
    }
    out[pos++] = ch;
    out[pos] = '\0';
    return true;
}

bool append_text(char* out, int& pos, int cap, const char* text) {
    for (int i = 0; text[i] != '\0'; ++i) {
        if (!append_char(out, pos, cap, text[i])) {
            return false;
        }
    }
    return true;
}

int matching_paren_local(const char* expr, int open, int end) {
    int depth = 0;
    for (int i = open; i < end; ++i) {
        if (is_open_paren(expr[i])) {
            ++depth;
        } else if (is_close_paren(expr[i])) {
            --depth;
            if (depth == 0) {
                return i;
            }
        }
    }
    return -1;
}

bool expand_roots_range(const char* expr, int start, int end, char* out, int& pos, int cap) {
    for (int i = start; i < end;) {
        if (i + 4 < end && same_word(expr + i, 4, "root") &&
            (i == start || !std::isalpha(static_cast<unsigned char>(expr[i - 1])))) {
            int index_open = i + 4;
            while (index_open < end && std::isspace(static_cast<unsigned char>(expr[index_open]))) {
                ++index_open;
            }
            if (index_open >= end || !is_open_paren(expr[index_open])) {
                if (!append_char(out, pos, cap, expr[i++])) return false;
                continue;
            }
            const int index_close = matching_paren_local(expr, index_open, end);
            int rad_open = index_close + 1;
            while (index_close > 0 && rad_open < end &&
                   std::isspace(static_cast<unsigned char>(expr[rad_open]))) {
                ++rad_open;
            }
            if (index_close > 0 && rad_open < end && is_open_paren(expr[rad_open])) {
                const int rad_close = matching_paren_local(expr, rad_open, end);
                if (rad_close > 0) {
                    if (!append_text(out, pos, cap, "root(") ||
                        !expand_roots_range(expr, index_open + 1, index_close, out, pos, cap) ||
                        !append_char(out, pos, cap, ',') ||
                        !expand_roots_range(expr, rad_open + 1, rad_close, out, pos, cap) ||
                        !append_char(out, pos, cap, ')')) {
                        return false;
                    }
                    i = rad_close + 1;
                    continue;
                }
            }
        }
        if (!append_char(out, pos, cap, expr[i])) {
            return false;
        }
        ++i;
    }
    return true;
}

bool expand_roots(const char* expression, char* out, int cap) {
    out[0] = '\0';
    const int len = static_cast<int>(std::strlen(expression));
    int pos = 0;
    return expand_roots_range(expression, 0, len, out, pos, cap);
}

struct ComplexValue {
    CalcReal real;
    CalcReal imag;
};

ComplexValue g_eval_stack[kMaxStack]{};
CalcReal g_real_eval_stack[kMaxStack]{};

EvalResult fail(EvalError error, int pos) {
    EvalResult result{};
    result.ok = false;
    result.value = real(0.0);
    result.imag = real(0.0);
    result.error = error;
    result.error_pos = pos;
    return result;
}

EvalResult ok(ComplexValue value) {
    EvalResult result{};
    result.ok = true;
    result.value = value.real;
    result.imag = value.imag;
    result.error = EvalError::None;
    result.error_pos = -1;
    return result;
}

EvalResult evaluate_impl(const char* expression,
                         EvalContext& context,
                         char override_variable,
                         CalcReal override_value,
                         bool update_ans);

ComplexValue make_complex(CalcReal real_part, CalcReal imag_part) {
    return {real_part, imag_part};
}

bool finite_complex(ComplexValue value) {
    return std::isfinite(value.real) && std::isfinite(value.imag);
}

bool zero_complex(ComplexValue value) {
    return value.real == real(0.0) && value.imag == real(0.0);
}

bool is_test_operator(char op) {
    return op == '=' || op == '!' || op == '<' || op == '>' || op == '[' || op == ']' ||
           op == '&' || op == '|' || op == '#';
}

bool scalar_test(char op, CalcReal lhs, CalcReal rhs) {
    switch (op) {
        case '=': return lhs == rhs;
        case '!': return lhs != rhs;
        case '<': return lhs < rhs;
        case '>': return lhs > rhs;
        case '[': return lhs <= rhs;
        case ']': return lhs >= rhs;
        case '&': return lhs != real(0.0) && rhs != real(0.0);
        case '|': return lhs != real(0.0) || rhs != real(0.0);
        case '#': return (lhs != real(0.0)) != (rhs != real(0.0));
        default: return false;
    }
}

CalcReal clean_zero(CalcReal value) {
    return value == real(0.0) ? real(0.0) : value;
}

ComplexValue add_complex(ComplexValue lhs, ComplexValue rhs) {
    return {lhs.real + rhs.real, lhs.imag + rhs.imag};
}

ComplexValue sub_complex(ComplexValue lhs, ComplexValue rhs) {
    return {lhs.real - rhs.real, lhs.imag - rhs.imag};
}

ComplexValue mul_complex(ComplexValue lhs, ComplexValue rhs) {
    return {lhs.real * rhs.real - lhs.imag * rhs.imag, lhs.real * rhs.imag + lhs.imag * rhs.real};
}

ComplexValue scale_complex(ComplexValue value, CalcReal scale) {
    return {value.real * scale, value.imag * scale};
}

ComplexValue div_complex(ComplexValue lhs, ComplexValue rhs) {
    if (rhs.imag == real(0.0)) {
        return {lhs.real / rhs.real, lhs.imag / rhs.real};
    }
    if (rhs.real == real(0.0)) {
        return {lhs.imag / rhs.imag, -lhs.real / rhs.imag};
    }
    const CalcReal lhs_scale = std::fmax(std::fabs(lhs.real), std::fabs(lhs.imag));
    if (lhs_scale == real(0.0)) return make_complex(real(0.0), real(0.0));
    const CalcReal rhs_scale = std::fmax(std::fabs(rhs.real), std::fabs(rhs.imag));
    const CalcReal lhs_re = lhs.real / lhs_scale;
    const CalcReal lhs_im = lhs.imag / lhs_scale;
    const CalcReal rhs_re = rhs.real / rhs_scale;
    const CalcReal rhs_im = rhs.imag / rhs_scale;
    const CalcReal norm = rhs_re * rhs_re + rhs_im * rhs_im;
    // Keep the ratio of operand magnitudes as a mantissa and an exponent.
    // Scaling only the final components avoids both overflow in squared norms
    // and premature underflow when the answer is a representable subnormal.
    int lhs_exponent = 0;
    int rhs_exponent = 0;
    const CalcReal ratio = std::frexp(lhs_scale, &lhs_exponent) / std::frexp(rhs_scale, &rhs_exponent);
    const int exponent = lhs_exponent - rhs_exponent;
    return {std::ldexp((lhs_re * rhs_re + lhs_im * rhs_im) / norm * ratio, exponent),
            std::ldexp((lhs_im * rhs_re - lhs_re * rhs_im) / norm * ratio, exponent)};
}

ComplexValue neg_complex(ComplexValue value) {
    return {clean_zero(-value.real), clean_zero(-value.imag)};
}

ComplexValue sqrt_complex(ComplexValue value) {
    if (value.imag == real(0.0)) {
        return value.real >= real(0.0) ? make_complex(std::sqrt(value.real), real(0.0))
                                       : make_complex(real(0.0), std::sqrt(-value.real));
    }
    const CalcReal scale = std::fmax(std::fabs(value.real), std::fabs(value.imag));
    const CalcReal re = value.real / scale;
    const CalcReal im = value.imag / scale;
    const CalcReal large = std::sqrt(scale) * std::sqrt((std::hypot(re, im) + std::fabs(re)) / real(2.0));
    const CalcReal small = value.imag / (real(2.0) * large);
    return value.real >= real(0.0) ? make_complex(large, small)
                                   : make_complex(std::fabs(small), std::copysign(large, value.imag));
}

ComplexValue exp_complex(ComplexValue value) {
    const CalcReal scale = std::exp(value.real);
    return {scale * std::cos(value.imag), scale * std::sin(value.imag)};
}

ComplexValue log_complex(ComplexValue value) {
    const CalcReal scale = std::fmax(std::fabs(value.real), std::fabs(value.imag));
    const CalcReal magnitude_log = scale == real(0.0) ? std::log(scale)
        : std::log(scale) + std::log(std::hypot(value.real / scale, value.imag / scale));
    return {magnitude_log,
            std::atan2(clean_zero(value.imag), clean_zero(value.real))};
}

bool is_integer_exponent(CalcReal value, int& integer);

ComplexValue pow_complex(ComplexValue lhs, ComplexValue rhs) {
    if (zero_complex(lhs)) {
        return zero_complex(rhs) ? make_complex(real(1.0), real(0.0)) : make_complex(real(0.0), real(0.0));
    }
    int exponent = 0;
    if (rhs.imag == real(0.0) && is_integer_exponent(rhs.real, exponent)) {
        ComplexValue value = make_complex(real(1.0), real(0.0));
        ComplexValue factor = exponent < 0 ? div_complex(value, lhs) : lhs;
        unsigned count = static_cast<unsigned>(exponent < 0 ? -exponent : exponent);
        while (count != 0u) {
            if ((count & 1u) != 0u) value = mul_complex(value, factor);
            count >>= 1u;
            if (count != 0u) factor = mul_complex(factor, factor);
        }
        return value;
    }
    return exp_complex(mul_complex(rhs, log_complex(lhs)));
}

ComplexValue sin_complex(ComplexValue value) {
    return {std::sin(value.real) * std::cosh(value.imag), std::cos(value.real) * std::sinh(value.imag)};
}

ComplexValue cos_complex(ComplexValue value) {
    return {std::cos(value.real) * std::cosh(value.imag), -std::sin(value.real) * std::sinh(value.imag)};
}

ComplexValue tan_complex(ComplexValue value) {
    if (std::fabs(value.imag) > real(20.0)) {
        const CalcReal decay = std::exp(-real(2.0) * std::fabs(value.imag));
        const CalcReal sine = std::sin(value.real);
        const CalcReal cosine = std::cos(value.real);
        const CalcReal denom = real(1.0) + real(2.0) * (cosine * cosine - sine * sine) * decay + decay * decay;
        return {real(4.0) * sine * cosine * decay / denom,
                std::copysign((real(1.0) - decay * decay) / denom, value.imag)};
    }
    return div_complex(sin_complex(value), cos_complex(value));
}

ComplexValue asin_complex(ComplexValue value) {
    if (value.imag == real(0.0)) {
        if (std::fabs(value.real) <= real(1.0)) return {std::asin(value.real), real(0.0)};
        return {std::copysign(kPi / real(2.0), value.real),
                -std::copysign(std::acosh(std::fabs(value.real)), value.real)};
    }
    const CalcReal small_limit = sizeof(CalcReal) == sizeof(float) ? real(0.0001) : real(0.00000001);
    if (std::fmax(std::fabs(value.real), std::fabs(value.imag)) <= small_limit) return value;
    // The direct logarithmic identity subtracts nearly equal terms for large
    // complex arguments. Its asymptote is accurate to machine precision here
    // and also avoids squaring values near the maximum finite magnitude.
    const CalcReal large_limit = sizeof(CalcReal) == sizeof(float) ? real(10000.0) : real(100000000.0);
    if (std::fmax(std::fabs(value.real), std::fabs(value.imag)) >= large_limit) {
        return {std::atan2(value.real, std::fabs(value.imag)),
                std::copysign(log_complex(value).real + std::log(real(2.0)), value.imag)};
    }
    const ComplexValue iz = {-value.imag, value.real};
    const ComplexValue root = sqrt_complex(sub_complex(make_complex(real(1.0), real(0.0)), mul_complex(value, value)));
    const ComplexValue sum = add_complex(iz, root);
    const ComplexValue difference = sub_complex(iz, root);
    if (std::fmax(std::fabs(sum.real), std::fabs(sum.imag)) <
        std::fmax(std::fabs(difference.real), std::fabs(difference.imag))) {
        // (iz + root) * (iz - root) = -1. Use the larger factor to
        // evaluate the logarithm without losing its small counterpart.
        const ComplexValue logged = log_complex(neg_complex(difference));
        return {-logged.imag, logged.real};
    }
    const ComplexValue logged = log_complex(sum);
    return {logged.imag, -logged.real};
}

ComplexValue acos_complex(ComplexValue value) {
    const ComplexValue asin_value = asin_complex(value);
    return {kPi / real(2.0) - asin_value.real, -asin_value.imag};
}

ComplexValue atan_complex(ComplexValue value) {
    if (value.imag == real(0.0)) {
        return {std::atan(value.real), real(0.0)};
    }
    const CalcReal scale = std::fmax(real(1.0), std::fmax(std::fabs(value.real), std::fabs(value.imag)));
    const CalcReal re = value.real / scale;
    const CalcReal im = value.imag / scale;
    const CalcReal inverse_scale = real(1.0) / scale;
    const CalcReal angle = std::atan2(real(2.0) * re * inverse_scale,
                                     (inverse_scale - im) * (inverse_scale + im) - re * re) / real(2.0);
    const CalcReal upper = log_complex(make_complex(value.real, value.imag + real(1.0))).real;
    const CalcReal lower = log_complex(make_complex(value.real, value.imag - real(1.0))).real;
    return {angle, (upper - lower) / real(2.0)};
}

bool is_near_integer(CalcReal value, int& integer) {
    // Use exactly representable limits in float builds, and exclude INT_MIN
    // because the integer helpers also need to represent its absolute value.
    if (!std::isfinite(value) || value <= real(-2147483648.0) || value >= real(2147483648.0)) {
        return false;
    }
    const CalcReal rounded = std::round(value);
    if (std::fabs(value - rounded) > real(0.000000001)) {
        return false;
    }
    integer = static_cast<int>(rounded);
    return true;
}

bool is_integer_exponent(CalcReal value, int& integer) {
    return is_near_integer(value, integer) && value == static_cast<CalcReal>(integer);
}

CalcReal pow_integer(CalcReal base, int exponent) {
    if (exponent == 0) {
        return real(1.0);
    }
    bool negative = exponent < 0;
    unsigned int count = negative ? static_cast<unsigned int>(-exponent) : static_cast<unsigned int>(exponent);
    CalcReal result = real(1.0);
    CalcReal factor = negative ? real(1.0) / base : base;
    while (count > 0u) {
        if ((count & 1u) != 0u) {
            result *= factor;
        }
        factor *= factor;
        count >>= 1u;
    }
    return result;
}

CalcReal round_decimal(CalcReal value, CalcReal scale) {
    const CalcReal scaled = value * scale;
    // If scaling a finite number overflows, its representable spacing is
    // already larger than the requested decimal place, so it is unchanged.
    return std::isfinite(scaled) ? std::round(scaled) / scale : value;
}

CalcReal pow_fast(CalcReal lhs, CalcReal rhs) {
    int exponent = 0;
    if (is_integer_exponent(rhs, exponent) && exponent >= -16 && exponent <= 16) {
        return pow_integer(lhs, exponent);
    }
    return std::pow(lhs, rhs);
}

bool near_zero(CalcReal value) {
    return std::fabs(value) <= real(0.000000000001);
}

bool tangent_pole(CalcReal value, bool degree_mode) {
    const CalcReal period = degree_mode ? real(180.0) : kPi;
    return std::fabs(std::remainder(value, period)) == period / real(2.0);
}

CalcReal trig_radians(CalcReal value, bool degree_mode) {
    return degree_mode ? std::remainder(value, real(360.0)) * (kPi / real(180.0)) : value;
}

bool scalar_value(ComplexValue value, CalcReal& out) {
    if (!near_zero(value.imag)) {
        return false;
    }
    out = value.real;
    return true;
}

bool integer_value(ComplexValue value, int& out) {
    CalcReal scalar = real(0.0);
    return scalar_value(value, scalar) && is_near_integer(scalar, out);
}

int abs_int(int value) {
    return value < 0 ? -value : value;
}

int gcd_int(int lhs, int rhs) {
    lhs = abs_int(lhs);
    rhs = abs_int(rhs);
    while (rhs != 0) {
        const int rem = lhs % rhs;
        lhs = rhs;
        rhs = rem;
    }
    return lhs;
}

bool valid_arity(Function function, int arity) {
    if (is_distribution(function)) return distribution_arity_valid(distribution_function(function), arity);
    if (is_hyperbolic(function)) return arity == 1;
    switch (function) {
        case Function::Sin:
        case Function::Cos:
        case Function::Tan:
        case Function::ASin:
        case Function::ACos:
        case Function::ATan:
        case Function::Sqrt:
        case Function::Log:
        case Function::Ln:
        case Function::Abs:
        case Function::IPart:
        case Function::FPart:
        case Function::Int:
        case Function::Conj:
        case Function::Real:
        case Function::Imag:
        case Function::Angle:
        case Function::Factorial:
        case Function::Not:
            return arity == 1;
        case Function::Round:
            return arity == 1 || arity == 2;
        case Function::Min:
        case Function::Max:
            return arity >= 1;
        case Function::Lcm:
        case Function::Root:
        case Function::Gcd:
        case Function::Remainder:
        case Function::LogBase:
        case Function::RandInt:
        case Function::RandNorm:
        case Function::NPr:
        case Function::NCr:
            return arity == 2;
        case Function::Rand:
            return arity == 0;
        case Function::RandBin:
            return arity == 2;
        case Function::RandIntNoRep:
            return arity == 2;
        default: break;
    }
    return false;
}

std::uint32_t next_random_u32(EvalContext& context) {
    if (context.rng_state == 0u) {
        context.rng_state = 0x1234abcdU;
    }
    context.rng_state = context.rng_state * 1664525u + 1013904223u;
    return context.rng_state;
}

CalcReal random_unit(EvalContext& context) {
    return static_cast<CalcReal>((next_random_u32(context) >> 8) & 0x00ffffffu) / real(16777216.0);
}

CalcReal factorial_value(int n) {
    CalcReal result = real(1.0);
    for (int i = 2; i <= n; ++i) {
        result *= static_cast<CalcReal>(i);
    }
    return result;
}

bool permutation_value(int n, int r, CalcReal& out) {
    if (n < 0 || r < 0 || r > n) {
        return false;
    }
    out = real(1.0);
    for (int i = 0; i < r; ++i) {
        if (!consume_evaluation_work(1)) return false;
        out *= static_cast<CalcReal>(n - i);
        if (!std::isfinite(out)) return false;
    }
    return std::isfinite(out);
}

bool combination_value(int n, int r, CalcReal& out) {
    if (n < 0 || r < 0 || r > n) {
        return false;
    }
    if (r > n - r) {
        r = n - r;
    }
    out = real(1.0);
    for (int i = 1; i <= r; ++i) {
        if (!consume_evaluation_work(1)) return false;
        out *= static_cast<CalcReal>(n - r + i) / static_cast<CalcReal>(i);
        if (!std::isfinite(out)) return false;
    }
    return std::isfinite(out);
}

enum class SpecialFunction : std::uint8_t {
    None,
    FMin,
    FMax,
    NDeriv,
    FnInt,
    Sum,
    Piecewise
};

struct ArgRange {
    int start;
    int end;
};

bool same_word_at(const char* text, int pos, const char* word) {
    for (int i = 0; word[i] != '\0'; ++i) {
        if (std::tolower(static_cast<unsigned char>(text[pos + i])) != word[i]) {
            return false;
        }
    }
    return true;
}

SpecialFunction special_function_at(const char* expr, int pos, int end, int& name_len) {
    if (pos > 0 && std::isalpha(static_cast<unsigned char>(expr[pos - 1]))) return SpecialFunction::None;
    struct SpecialName {
        const char* name;
        SpecialFunction function;
    };
    constexpr SpecialName names[] = {
        {"fmin", SpecialFunction::FMin},
        {"fmax", SpecialFunction::FMax},
        {"nderiv", SpecialFunction::NDeriv},
        {"fnint", SpecialFunction::FnInt},
        {"sum", SpecialFunction::Sum},
        {"piecewise", SpecialFunction::Piecewise},
    };
    for (const SpecialName& entry : names) {
        const int len = static_cast<int>(std::strlen(entry.name));
        int open = pos + len;
        while (open < end && std::isspace(static_cast<unsigned char>(expr[open]))) ++open;
        if (pos + len < end && same_word_at(expr, pos, entry.name) && open < end && is_open_paren(expr[open])) {
            name_len = open - pos;
            return entry.function;
        }
    }
    name_len = 0;
    return SpecialFunction::None;
}

bool contains_special_function(const char* expression) {
    const int len = static_cast<int>(std::strlen(expression));
    for (int pos = 0; pos < len; ++pos) {
        int name_len = 0;
        if (special_function_at(expression, pos, len, name_len) != SpecialFunction::None) {
            return true;
        }
    }
    return false;
}

bool split_args(const char* expr, int start, int end, ArgRange* args, int max_args, int& count) {
    count = 0;
    int depth = 0;
    int arg_start = start;
    for (int i = start; i <= end; ++i) {
        const bool at_end = i == end;
        const char ch = at_end ? ',' : expr[i];
        if (!at_end && is_open_paren(ch)) {
            ++depth;
        } else if (!at_end && is_close_paren(ch)) {
            if (depth <= 0) {
                return false;
            }
            --depth;
        } else if ((at_end || ch == ',') && depth == 0) {
            if (count >= max_args) {
                return false;
            }
            int arg_end = i;
            while (arg_start < arg_end && std::isspace(static_cast<unsigned char>(expr[arg_start]))) {
                ++arg_start;
            }
            while (arg_end > arg_start && std::isspace(static_cast<unsigned char>(expr[arg_end - 1]))) {
                --arg_end;
            }
            if (arg_start == arg_end) {
                return false;
            }
            args[count++] = {arg_start, arg_end};
            arg_start = i + 1;
        }
    }
    return depth == 0;
}

bool copy_range(const char* expr, ArgRange range, char* out, int cap) {
    const int len = range.end - range.start;
    if (len <= 0 || len >= cap) {
        return false;
    }
    for (int i = 0; i < len; ++i) {
        out[i] = expr[range.start + i];
    }
    out[len] = '\0';
    return true;
}

enum class SyntaxPolicy : std::uint8_t { NoAssignments, PureIntegrand };
bool validate_expression_syntax(const char* expression, SyntaxPolicy policy = SyntaxPolicy::NoAssignments);

bool nested_error(EvalError error) {
    if (g_evaluation_limit_error == EvalError::None) g_evaluation_limit_error = error;
    return false;
}

EvalResult evaluate_range(const char* expression, ArgRange range, EvalContext& context,
                          char override_variable, CalcReal override_value) {
    char buffer[kExpressionCapacity]{};
    if (!copy_range(expression, range, buffer, sizeof(buffer))) return fail(EvalError::TooManyTokens, range.start);
    return evaluate_impl(buffer, context, override_variable, override_value, false);
}

EvalResult compute_piecewise(const char* expression, const ArgRange* args, int count,
                             EvalContext& context, char override_variable, CalcReal override_value) {
    if (count < 2 || count > 11) return fail(EvalError::UnexpectedToken, 0);
    const int pairs = count / 2;
    // Validate every branch before any predicate can consume randomness or
    // select a value. This pass parses syntax only, including nested lazy and
    // numerical calls; it never computes an inactive expression or literal.
    for (int i = 0; i < count; ++i) {
        char buffer[kExpressionCapacity]{};
        if (!copy_range(expression, args[i], buffer, sizeof(buffer))) return fail(EvalError::TooManyTokens, args[i].start);
        if (!validate_expression_syntax(buffer))
            return fail(g_evaluation_limit_error, args[i].start);
    }
    int selected = count % 2 != 0 ? count - 1 : -1;
    for (int pair = 0; pair < pairs; ++pair) {
        const EvalResult condition = evaluate_range(expression, args[pair * 2 + 1], context,
                                                     override_variable, override_value);
        if (!condition.ok) return condition;
        if (condition.imag != real(0.0) || !std::isfinite(condition.value)) return fail(EvalError::Domain, args[pair * 2 + 1].start);
        if (condition.value != real(0.0)) { selected = pair * 2; break; }
    }
    if (selected < 0) return fail(EvalError::Domain, 0);
    return evaluate_range(expression, args[selected], context, override_variable, override_value);
}

bool parse_variable_arg(const char* expr, ArgRange range, char& variable) {
    int pos = range.start;
    while (pos < range.end && std::isspace(static_cast<unsigned char>(expr[pos]))) {
        ++pos;
    }
    if (pos >= range.end || !std::isalpha(static_cast<unsigned char>(expr[pos]))) {
        return false;
    }
    variable = static_cast<char>(std::toupper(static_cast<unsigned char>(expr[pos])));
    ++pos;
    while (pos < range.end && std::isspace(static_cast<unsigned char>(expr[pos]))) {
        ++pos;
    }
    return pos == range.end && variable >= 'A' && variable <= 'Z';
}

bool evaluate_real_range(const char* expr,
                         ArgRange range,
                         EvalContext& context,
                         char override_variable,
                         CalcReal override_value,
                         CalcReal& out) {
    const EvalResult result = evaluate_range(expr, range, context, override_variable, override_value);
    if (!result.ok) return nested_error(result.error);
    if (result.imag != real(0.0)) return nested_error(EvalError::Domain);
    if (!std::isfinite(result.value)) return nested_error(EvalError::Overflow);
    out = result.value;
    return true;
}

bool evaluate_real_expression_at(const char* expr,
                                 ArgRange range,
                                 EvalContext& context,
                                 char variable,
                                 CalcReal x,
                                 CalcReal& out) {
    return evaluate_real_range(expr, range, context, variable, x, out);
}

struct NumericalSample {
    const char* expression;
    EvalContext* context;
    char variable;
};

EvalResult sample_integral(CalcReal x, void* user) {
    const auto& sample = *static_cast<NumericalSample*>(user);
    return evaluate_impl(sample.expression, *sample.context, sample.variable, x, false);
}

bool retryable_derivative_error(EvalError error) {
    return error == EvalError::Domain || error == EvalError::DivideByZero || error == EvalError::Overflow;
}

EvalResult sample_derivative(CalcReal x, void* user) {
    const EvalError previous = g_evaluation_limit_error;
    const EvalResult result = sample_integral(x, user);
    // Only the derivative driver may retry these off-center numerical
    // failures. Keep its provisional error from poisoning a later valid
    // stencil; hard work/depth failures remain sticky. The driver returns
    // center and fixed-endpoint errors, which the caller records again.
    if (!result.ok && retryable_derivative_error(result.error) &&
        retryable_derivative_error(g_evaluation_limit_error)) g_evaluation_limit_error = previous;
    return result;
}

bool compute_special_function(const char* expr,
                              SpecialFunction function,
                              const ArgRange* args,
                              int arg_count,
                              EvalContext& context,
                              char override_variable,
                              CalcReal override_value,
                              CalcReal& out) {
    if (function == SpecialFunction::NDeriv) {
        if (arg_count != 3 && arg_count != 4) return nested_error(EvalError::UnexpectedToken);
        char variable = '\0';
        if (!parse_variable_arg(expr, args[1], variable)) return nested_error(EvalError::UnexpectedToken);
        char body[kExpressionCapacity]{};
        if (!copy_range(expr, args[0], body, sizeof(body))) return nested_error(EvalError::TooManyTokens);
        if (!validate_expression_syntax(body, SyntaxPolicy::PureIntegrand)) return false;
        CalcReal x = real(0.0);
        CalcReal step = real(0.001);
        if (!evaluate_real_range(expr, args[2], context, override_variable, override_value, x) ||
            (arg_count == 4 && !evaluate_real_range(expr, args[3], context, override_variable, override_value, step))) return false;
        NumericalSample sample{body, &context, variable};
        const EvalResult result = differentiate_finite(sample_derivative, &sample, x, step,
            arg_count == 4 ? DerivativeMode::FixedStep : DerivativeMode::Adaptive, consume_evaluation_work);
        if (!result.ok) return nested_error(result.error);
        out = result.value;
        return true;
    }

    if (function == SpecialFunction::FnInt) {
        if (arg_count != 4 && arg_count != 5) return nested_error(EvalError::UnexpectedToken);
        char variable = '\0';
        if (!parse_variable_arg(expr, args[1], variable)) return nested_error(EvalError::UnexpectedToken);
        char integrand[kExpressionCapacity]{};
        if (!copy_range(expr, args[0], integrand, sizeof(integrand))) return nested_error(EvalError::TooManyTokens);
        if (!validate_expression_syntax(integrand, SyntaxPolicy::PureIntegrand)) return false;
        CalcReal lo = real(0.0);
        CalcReal hi = real(0.0);
        CalcReal tolerance = real(0.00001);
        if (!evaluate_real_range(expr, args[2], context, override_variable, override_value, lo) ||
            !evaluate_real_range(expr, args[3], context, override_variable, override_value, hi) ||
            (arg_count == 5 && !evaluate_real_range(expr, args[4], context, override_variable, override_value, tolerance))) {
            return false;
        }
        NumericalSample sample{integrand, &context, variable};
        const EvalResult result = integrate_finite(sample_integral, &sample, lo, hi, tolerance, consume_evaluation_work);
        if (!result.ok) return nested_error(result.error);
        out = result.value;
        return true;
    }

    if (function == SpecialFunction::FMin || function == SpecialFunction::FMax) {
        if (arg_count != 4 && arg_count != 5) return nested_error(EvalError::UnexpectedToken);
        char variable = '\0';
        if (!parse_variable_arg(expr, args[1], variable)) return nested_error(EvalError::UnexpectedToken);
        char body[kExpressionCapacity]{};
        if (!copy_range(expr, args[0], body, sizeof(body))) return nested_error(EvalError::TooManyTokens);
        if (!validate_expression_syntax(body, SyntaxPolicy::PureIntegrand)) return false;
        CalcReal lo = real(0.0);
        CalcReal hi = real(0.0);
        CalcReal tolerance = real(0.00001);
        if (!evaluate_real_range(expr, args[2], context, override_variable, override_value, lo) ||
            !evaluate_real_range(expr, args[3], context, override_variable, override_value, hi) ||
            (arg_count == 5 && !evaluate_real_range(expr, args[4], context, override_variable, override_value, tolerance))) return false;
        NumericalSample sample{body, &context, variable};
        const EvalResult result = extremum_finite(sample_integral, &sample, lo, hi, tolerance,
            function == SpecialFunction::FMin ? ExtremumMode::Minimum : ExtremumMode::Maximum, consume_evaluation_work);
        if (!result.ok) return nested_error(result.error);
        out = result.value;
        return true;
    }

    if (function == SpecialFunction::Sum) {
        if (arg_count != 4) {
            return false;
        }
        char variable = '\0';
        CalcReal start_value = real(0.0);
        CalcReal end_value = real(0.0);
        int start_int = 0;
        int end_int = 0;
        if (!parse_variable_arg(expr, args[1], variable) ||
            !evaluate_real_range(expr, args[2], context, override_variable, override_value, start_value) ||
            !evaluate_real_range(expr, args[3], context, override_variable, override_value, end_value) ||
            !is_near_integer(start_value, start_int) || !is_near_integer(end_value, end_int)) {
            return false;
        }
        const int direction = end_int >= start_int ? 1 : -1;
        const std::int64_t terms = direction > 0 ? static_cast<std::int64_t>(end_int) - start_int + 1
                                                 : static_cast<std::int64_t>(start_int) - end_int + 1;
        if (terms > 10000) {
            return false;
        }
        out = real(0.0);
        for (int i = start_int;; i += direction) {
            CalcReal term = real(0.0);
            if (!evaluate_real_expression_at(expr, args[0], context, variable, static_cast<CalcReal>(i), term)) {
                return false;
            }
            out += term;
            if (i == end_int) {
                break;
            }
        }
        return std::isfinite(out) || nested_error(EvalError::Overflow);
    }

    return false;
}

bool append_number_text(char* out, int& pos, int cap, CalcReal value) {
    char text[kNumberBufferCapacity]{};
    return format_number(value, text, sizeof(text)) && append_text(out, pos, cap, text);
}

bool expand_special_functions_range(const char* expr,
                                    int start,
                                    int end,
                                    EvalContext& context,
                                    char override_variable,
                                    CalcReal override_value,
                                    char* out,
                                    int& pos,
                                    int cap) {
    for (int i = start; i < end;) {
        int name_len = 0;
        const SpecialFunction function = special_function_at(expr, i, end, name_len);
        if (function != SpecialFunction::None) {
            const int open = i + name_len;
            const int close = matching_paren_local(expr, open, end);
            if (close > open) {
                ArgRange args[11]{};
                int arg_count = 0;
                CalcReal value = real(0.0);
                if (!split_args(expr, open + 1, close, args, 11, arg_count))
                    return nested_error(EvalError::UnexpectedToken);
                if (function == SpecialFunction::Piecewise) {
                    const EvalResult selected = compute_piecewise(expr, args, arg_count, context,
                                                                  override_variable, override_value);
                    if (!selected.ok) return nested_error(selected.error);
                    if (!std::isfinite(selected.value) || !std::isfinite(selected.imag)) return nested_error(EvalError::Overflow);
                    if (!append_char(out, pos, cap, '(') || !append_number_text(out, pos, cap, selected.value) ||
                        (selected.imag != real(0.0) &&
                         (!append_char(out, pos, cap, '+') || !append_number_text(out, pos, cap, selected.imag) ||
                          !append_text(out, pos, cap, "*i"))) || !append_char(out, pos, cap, ')'))
                        return nested_error(EvalError::TooManyTokens);
                    i = close + 1;
                    continue;
                }
                if (
                    !compute_special_function(expr,
                                              function,
                                              args,
                                              arg_count,
                                              context,
                                              override_variable,
                                              override_value,
                                              value) ||
                    !append_char(out, pos, cap, '(') ||
                    !append_number_text(out, pos, cap, value) ||
                    !append_char(out, pos, cap, ')')) {
                    return false;
                }
                i = close + 1;
                continue;
            }
            return nested_error(EvalError::MismatchedParentheses);
        }
        if (!append_char(out, pos, cap, expr[i])) {
            return false;
        }
        ++i;
    }
    return true;
}

bool expand_special_functions(const char* expression,
                              EvalContext& context,
                              char override_variable,
                              CalcReal override_value,
                              char* out,
                              int cap) {
    out[0] = '\0';
    int pos = 0;
    const int len = static_cast<int>(std::strlen(expression));
    return expand_special_functions_range(expression, 0, len, context, override_variable, override_value, out, pos, cap);
}

bool parse_to_rpn(const char* expression, ParseState& state, bool syntax_only = false) {
    bool expect_operand = true;
    int i = 0;
    bool saw_any = false;

    while (expression[i] != '\0') {
        const unsigned char ch = static_cast<unsigned char>(expression[i]);
        if (std::isspace(ch)) {
            ++i;
            continue;
        }

        saw_any = true;

        if (std::isdigit(ch) || expression[i] == '.') {
            int previous = i - 1;
            while (previous >= 0 && std::isspace(static_cast<unsigned char>(expression[previous]))) --previous;
            if (!expect_operand && previous >= 0 &&
                (std::isdigit(static_cast<unsigned char>(expression[previous])) || expression[previous] == '.')) {
                set_error(state, EvalError::UnexpectedToken, i);
                return false;
            }
            if (!expect_operand && !push_binary_operator(state, '*', i)) {
                return false;
            }
            CalcReal value = 0.0;
            const int start = i;
            if (!parse_number(expression, i, value, syntax_only)) {
                set_error(state, std::isinf(value) ? EvalError::Overflow : EvalError::InvalidToken, start);
                return false;
            }
            Token token{};
            token.kind = TokenKind::Number;
            token.number = value;
            token.imag = real(0.0);
            token.pos = start;
            if (!push_output(state, token)) {
                return false;
            }
            expect_operand = false;
            continue;
        }

        if (std::isalpha(ch)) {
            const int start = i;
            while (std::isalpha(static_cast<unsigned char>(expression[i]))) {
                ++i;
            }
            // chi2pdf/chi2cdf have ASCII digits in their names. Recognize a
            // complete distribution identifier without changing X2's usual
            // implicit multiplication into a new variable name.
            int extended = i;
            while (std::isalnum(static_cast<unsigned char>(expression[extended]))) ++extended;
            Function extended_function{};
            if (extended > i && parse_function(expression + start, extended - start, extended_function) &&
                is_distribution(extended_function)) i = extended;
            const int len = i - start;
            char logical = '\0';
            if (same_word(expression + start, len, "and")) logical = '&';
            if (same_word(expression + start, len, "or")) logical = '|';
            if (same_word(expression + start, len, "xor")) logical = '#';
            if (logical != '\0' && (start == 0 || !std::isalnum(static_cast<unsigned char>(expression[start - 1]))) &&
                !std::isalnum(static_cast<unsigned char>(expression[i]))) {
                if (expect_operand || !push_binary_operator(state, logical, start)) {
                    set_error(state, EvalError::UnexpectedToken, start);
                    return false;
                }
                expect_operand = true;
                continue;
            }
            if (!expect_operand && !push_binary_operator(state, '*', start)) return false;

            Function fn{};
            if (same_word(expression + start, len, "pi")) {
                Token token{};
                token.kind = TokenKind::Number;
                token.number = kPi;
                token.imag = real(0.0);
                token.pos = start;
                if (!push_output(state, token)) {
                    return false;
                }
                expect_operand = false;
                continue;
            }
            // Lowercase constants leave all uppercase letters available as
            // variables, including scoped numerical variables E and I.
            if (len == 1 && expression[start] == 'e') {
                Token token{};
                token.kind = TokenKind::Number;
                token.number = kE;
                token.imag = real(0.0);
                token.pos = start;
                if (!push_output(state, token)) {
                    return false;
                }
                expect_operand = false;
                continue;
            }
            if (len == 1 && expression[start] == 'i') {
                Token token{};
                token.kind = TokenKind::Number;
                token.number = real(0.0);
                token.imag = real(1.0);
                token.pos = start;
                if (!push_output(state, token)) {
                    return false;
                }
                expect_operand = false;
                continue;
            }
            if (same_word(expression + start, len, "ans")) {
                Token token{};
                token.kind = TokenKind::Variable;
                token.variable = '@';
                token.pos = start;
                if (!push_output(state, token)) {
                    return false;
                }
                expect_operand = false;
                continue;
            }
            if (parse_function(expression + start, len, fn)) {
                Token token{};
                token.kind = TokenKind::Function;
                token.function = fn;
                token.arity = 1;
                token.pos = start;
                int next = i;
                while (std::isspace(static_cast<unsigned char>(expression[next]))) {
                    ++next;
                }
                if (fn == Function::Not && !is_open_paren(expression[next])) {
                    set_error(state, EvalError::UnexpectedToken, start);
                    return false;
                }
                if (fn == Function::Rand && !is_open_paren(expression[next])) {
                    token.arity = 0;
                    if (!push_output(state, token)) {
                        return false;
                    }
                    expect_operand = false;
                    continue;
                }
                if (!push_operator(state, token)) {
                    return false;
                }
                expect_operand = true;
                continue;
            }
            if (len == 1) {
                Token token{};
                token.kind = TokenKind::Variable;
                token.variable = static_cast<char>(std::toupper(static_cast<unsigned char>(expression[start])));
                token.pos = start;
                if (!push_output(state, token)) {
                    return false;
                }
                expect_operand = false;
                continue;
            }

            set_error(state, EvalError::UnknownIdentifier, start);
            return false;
        }

        if (is_open_paren(expression[i])) {
            if (!expect_operand && !push_binary_operator(state, '*', i)) {
                return false;
            }
            Token token{};
            token.kind = TokenKind::LParen;
            token.pos = i;
            if (!push_operator(state, token)) {
                return false;
            }
            ++i;
            expect_operand = true;
            continue;
        }

        if (expression[i] == ',') {
            if (expect_operand) {
                set_error(state, EvalError::UnexpectedToken, i);
                return false;
            }
            bool found_lparen = false;
            while (state.operator_count > 0) {
                const Token top = state.operators[state.operator_count - 1];
                if (top.kind == TokenKind::LParen) {
                    found_lparen = true;
                    break;
                }
                if (!pop_operator_to_output(state)) {
                    return false;
                }
            }
            if (!found_lparen || state.operator_count < 2 ||
                state.operators[state.operator_count - 2].kind != TokenKind::Function) {
                set_error(state, EvalError::UnexpectedToken, i);
                return false;
            }
            ++state.operators[state.operator_count - 2].arity;
            ++i;
            expect_operand = true;
            continue;
        }

        if (is_close_paren(expression[i])) {
            const bool empty_argument = expect_operand;
            int previous = i - 1;
            while (previous >= 0 && std::isspace(static_cast<unsigned char>(expression[previous]))) {
                --previous;
            }
            if (empty_argument && (previous < 0 || !is_open_paren(expression[previous]))) {
                set_error(state, EvalError::UnexpectedToken, i);
                return false;
            }
            bool found_lparen = false;
            while (state.operator_count > 0) {
                const Token top = state.operators[state.operator_count - 1];
                if (top.kind == TokenKind::LParen) {
                    --state.operator_count;
                    found_lparen = true;
                    break;
                }
                if (!pop_operator_to_output(state)) {
                    return false;
                }
            }
            if (!found_lparen) {
                set_error(state, EvalError::MismatchedParentheses, i);
                return false;
            }
            if (state.operator_count > 0 && state.operators[state.operator_count - 1].kind == TokenKind::Function) {
                if (empty_argument) {
                    if (state.operators[state.operator_count - 1].arity == 1) {
                        state.operators[state.operator_count - 1].arity = 0;
                    } else {
                        set_error(state, EvalError::UnexpectedToken, i);
                        return false;
                    }
                }
                if (!pop_operator_to_output(state)) {
                    return false;
                }
            } else if (empty_argument) {
                set_error(state, EvalError::UnexpectedToken, i);
                return false;
            }
            ++i;
            expect_operand = false;
            continue;
        }

        if (expression[i] == '<' || expression[i] == '>' ||
            ((expression[i] == '=' || expression[i] == '!') && expression[i + 1] == '=')) {
            if (expect_operand) {
                set_error(state, EvalError::UnexpectedToken, i);
                return false;
            }
            char op = expression[i];
            const bool paired = expression[i + 1] == '=';
            if (paired && op == '<') op = '[';
            if (paired && op == '>') op = ']';
            if (!push_binary_operator(state, op, i)) return false;
            i += paired ? 2 : 1;
            expect_operand = true;
            continue;
        }

        if (expression[i] == '!') {
            if (expect_operand) {
                set_error(state, EvalError::UnexpectedToken, i);
                return false;
            }
            Token token{};
            token.kind = TokenKind::Function;
            token.function = Function::Factorial;
            token.arity = 1;
            token.pos = i;
            if (!push_output(state, token)) {
                return false;
            }
            ++i;
            expect_operand = false;
            continue;
        }

        if (expression[i] == '+' || expression[i] == '-' || expression[i] == '*' || expression[i] == '/' ||
            expression[i] == '^') {
            char op = expression[i];
            if (expect_operand) {
                if (op == '+') {
                    ++i;
                    continue;
                }
                if (op == '-') {
                    op = '~';
                } else {
                    set_error(state, EvalError::UnexpectedToken, i);
                    return false;
                }
            }

            if (!push_binary_operator(state, op, i)) {
                return false;
            }
            ++i;
            expect_operand = true;
            continue;
        }

        set_error(state, EvalError::InvalidToken, i);
        return false;
    }

    if (!saw_any) {
        set_error(state, EvalError::EmptyExpression, 0);
        return false;
    }
    if (expect_operand) {
        set_error(state, EvalError::UnexpectedToken, i);
        return false;
    }

    while (state.operator_count > 0) {
        if (state.operators[state.operator_count - 1].kind == TokenKind::LParen) {
            set_error(state, EvalError::MismatchedParentheses, state.operators[state.operator_count - 1].pos);
            return false;
        }
        if (!pop_operator_to_output(state)) {
            return false;
        }
    }

    return true;
}

const char* skip_spaces(const char* text);

bool validate_expression_syntax(const char* expression, SyntaxPolicy policy) {
    const EvaluationFrame frame;
    if (!frame.active) return false;
    const char* start = skip_spaces(expression);
    for (int i = 0; start[i] != '\0'; ++i) {
        if ((start[i] == '-' && start[i + 1] == '>') ||
            (start[i] == '=' && start[i + 1] != '=' &&
             (i == 0 || (start[i - 1] != '=' && start[i - 1] != '!' && start[i - 1] != '<' && start[i - 1] != '>'))))
            return nested_error(EvalError::Assignment);
    }
    char neutral[kExpressionCapacity]{};
    int written = 0;
    const int length = static_cast<int>(std::strlen(start));
    for (int i = 0; i < length;) {
        int name_length = 0;
        const SpecialFunction function = special_function_at(start, i, length, name_length);
        if (function == SpecialFunction::None) {
            if (!append_char(neutral, written, sizeof(neutral), start[i++])) return nested_error(EvalError::TooManyTokens);
            continue;
        }
        const int open = i + name_length, close = matching_paren_local(start, open, length);
        if (close <= open) return nested_error(EvalError::MismatchedParentheses);
        ArgRange args[11]{};
        int count = 0;
        if (!split_args(start, open + 1, close, args, 11, count)) return nested_error(EvalError::UnexpectedToken);
        if (function == SpecialFunction::Piecewise ? count < 2 || count > 11 :
            (function == SpecialFunction::FnInt || function == SpecialFunction::FMin || function == SpecialFunction::FMax) ? count != 4 && count != 5 :
            function == SpecialFunction::NDeriv ? count != 3 && count != 4 : count != 4)
            return nested_error(EvalError::UnexpectedToken);
        if (function != SpecialFunction::Piecewise) {
            char variable = '\0';
            if (!parse_variable_arg(start, args[1], variable)) return nested_error(EvalError::UnexpectedToken);
        }
        for (int a = 0; a < count; ++a) {
            char argument[kExpressionCapacity]{};
            if (!copy_range(start, args[a], argument, sizeof(argument))) return nested_error(EvalError::TooManyTokens);
            const SyntaxPolicy child = (function == SpecialFunction::FnInt || function == SpecialFunction::NDeriv ||
                function == SpecialFunction::FMin || function == SpecialFunction::FMax) && a == 0 ?
                SyntaxPolicy::PureIntegrand : policy;
            if (!validate_expression_syntax(argument, child)) return false;
        }
        if (!append_text(neutral, written, sizeof(neutral), "(0)")) return nested_error(EvalError::TooManyTokens);
        i = close + 1;
    }
    char expanded[kExpressionCapacity]{};
    if (!expand_roots(neutral, expanded, sizeof(expanded))) return nested_error(EvalError::TooManyTokens);
    // Preprocessing precedes every RPN execution. The single parse workspace
    // can be reused here, but old compiled handles must become invalid.
    g_cached_parse_valid = false;
    g_cached_parse.output_count = 0;
    g_cached_parse.operator_count = 0;
    g_cached_parse.error = EvalError::None;
    g_cached_parse.error_pos = -1;
    if (!parse_to_rpn(expanded, g_cached_parse, true)) return nested_error(g_cached_parse.error);
    if (!consume_evaluation_work(static_cast<unsigned>(g_cached_parse.output_count))) return false;
    int operands = 0;
    for (int i = 0; i < g_cached_parse.output_count; ++i) {
        const Token& token = g_cached_parse.output[i];
        if (policy == SyntaxPolicy::PureIntegrand && token.kind == TokenKind::Function &&
            token.function >= Function::Rand && token.function <= Function::RandIntNoRep)
            return nested_error(EvalError::Domain);
        const int arity = token.kind == TokenKind::Function ? token.arity :
            token.kind == TokenKind::Operator ? (token.op == '~' ? 1 : 2) : 0;
        if (operands < arity) return nested_error(EvalError::UnexpectedToken);
        operands += 1 - arity;
    }
    return operands == 1 || nested_error(EvalError::UnexpectedToken);
}

EvalResult evaluate_rpn(const ParseState& state, EvalContext& context, char override_variable, CalcReal override_value) {
    if (!consume_evaluation_work(static_cast<unsigned>(state.output_count))) {
        return fail(g_evaluation_limit_error, 0);
    }
    ComplexValue* stack = g_eval_stack;
    int stack_count = 0;

    for (int i = 0; i < state.output_count; ++i) {
        const Token& token = state.output[i];
        if (token.kind == TokenKind::Number) {
            if (stack_count >= kMaxStack) {
                return fail(EvalError::StackOverflow, token.pos);
            }
            stack[stack_count++] = make_complex(token.number, token.imag);
            continue;
        }

        if (token.kind == TokenKind::Variable) {
            ComplexValue value{};
            if (token.variable == '@') {
                value = make_complex(context.ans, context.ans_imag);
            } else {
                const int idx = token.variable - 'A';
                if (idx < 0 || idx >= 26) {
                    return fail(EvalError::UnknownIdentifier, token.pos);
                }
                CalcReal inherited = real(0.0);
                if (override_variable != '\0' && token.variable == override_variable) {
                    value = make_complex(override_value, real(0.0));
                } else if (inherited_override(token.variable, inherited)) {
                    value = make_complex(inherited, real(0.0));
                } else if (context.variable_valid[idx]) {
                    value = make_complex(context.variables[idx], context.variable_imag[idx]);
                } else {
                    return fail(EvalError::UnknownIdentifier, token.pos);
                }
            }
            if (stack_count >= kMaxStack) {
                return fail(EvalError::StackOverflow, token.pos);
            }
            stack[stack_count++] = value;
            continue;
        }

        if (token.kind == TokenKind::Operator) {
            if (token.op == '~') {
                if (stack_count < 1) {
                    return fail(EvalError::UnexpectedToken, token.pos);
                }
                stack[stack_count - 1] = neg_complex(stack[stack_count - 1]);
            } else {
                if (stack_count < 2) {
                    return fail(EvalError::UnexpectedToken, token.pos);
                }
                const ComplexValue rhs = stack[--stack_count];
                const ComplexValue lhs = stack[--stack_count];
                ComplexValue value{};
                if (is_test_operator(token.op)) {
                    if (!finite_complex(lhs) || !finite_complex(rhs)) return fail(EvalError::Domain, token.pos);
                    bool result;
                    if (token.op == '=' || token.op == '!') {
                        result = lhs.real == rhs.real && lhs.imag == rhs.imag;
                        if (token.op == '!') result = !result;
                    } else {
                        if (lhs.imag != real(0.0) || rhs.imag != real(0.0)) return fail(EvalError::Domain, token.pos);
                        result = scalar_test(token.op, lhs.real, rhs.real);
                    }
                    value = make_complex(result ? real(1.0) : real(0.0), real(0.0));
                } else switch (token.op) {
                    case '+': value = add_complex(lhs, rhs); break;
                    case '-': value = sub_complex(lhs, rhs); break;
                    case '*': value = mul_complex(lhs, rhs); break;
                    case '/':
                        if (zero_complex(rhs)) {
                            return fail(EvalError::DivideByZero, token.pos);
                        }
                        value = div_complex(lhs, rhs);
                        break;
                    case '^':
                        if (zero_complex(lhs)) {
                            if (zero_complex(rhs) || rhs.imag != real(0.0)) {
                                return fail(EvalError::Domain, token.pos);
                            }
                            if (rhs.real < real(0.0)) {
                                return fail(EvalError::DivideByZero, token.pos);
                            }
                        }
                        if (lhs.imag == real(0.0) && rhs.imag == real(0.0)) {
                            int integer = 0;
                            if (lhs.real >= real(0.0) || is_integer_exponent(rhs.real, integer)) {
                                value = make_complex(pow_fast(lhs.real, rhs.real), real(0.0));
                            } else {
                                value = pow_complex(lhs, rhs);
                            }
                        } else {
                            value = pow_complex(lhs, rhs);
                        }
                        break;
                    default: return fail(EvalError::InvalidToken, token.pos);
                }
                stack[stack_count++] = value;
            }
            if (!finite_complex(stack[stack_count - 1])) {
                return fail(EvalError::Overflow, token.pos);
            }
            continue;
        }

        if (token.kind == TokenKind::Function) {
            if (!valid_arity(token.function, token.arity) || stack_count < token.arity) {
                return fail(EvalError::UnexpectedToken, token.pos);
            }
            ComplexValue* args = stack + stack_count - token.arity;
            ComplexValue value{};
            if (is_hyperbolic(token.function)) {
                if (args[0].imag != real(0.0)) return fail(EvalError::Domain, token.pos);
                const EvalError error = hyperbolic_value(token.function, args[0].real, value.real);
                if (error != EvalError::None) return fail(error, token.pos);
            } else if (is_distribution(token.function)) {
                CalcReal scalars[4]{};
                for (int i = 0; i < token.arity; ++i) {
                    if (args[i].imag != real(0.0)) return fail(EvalError::Domain, token.pos);
                    scalars[i] = args[i].real;
                }
                const EvalResult result = evaluate_distribution(distribution_function(token.function), scalars,
                                                                 token.arity, consume_evaluation_work);
                if (!result.ok) {
                    if (result.error == EvalError::NoConvergence) g_evaluation_limit_error = result.error;
                    return fail(result.error, token.pos);
                }
                value = make_complex(result.value, real(0.0));
            } else switch (token.function) {
                case Function::Not:
                    if (args[0].imag != real(0.0) || !finite_complex(args[0])) return fail(EvalError::Domain, token.pos);
                    value = make_complex(args[0].real == real(0.0) ? real(1.0) : real(0.0), real(0.0));
                    break;
                case Function::Sin: {
                    ComplexValue arg = args[0];
                    if (context.degree_mode) {
                        arg = make_complex(trig_radians(arg.real, true), arg.imag * (kPi / real(180.0)));
                    }
                    value = sin_complex(arg);
                    break;
                }
                case Function::Cos: {
                    ComplexValue arg = args[0];
                    if (context.degree_mode) {
                        arg = make_complex(trig_radians(arg.real, true), arg.imag * (kPi / real(180.0)));
                    }
                    value = cos_complex(arg);
                    break;
                }
                case Function::Tan: {
                    ComplexValue arg = args[0];
                    if (arg.imag == real(0.0) && tangent_pole(arg.real, context.degree_mode)) {
                        return fail(EvalError::Domain, token.pos);
                    }
                    if (context.degree_mode) {
                        arg = make_complex(trig_radians(arg.real, true), arg.imag * (kPi / real(180.0)));
                    }
                    value = tan_complex(arg);
                    break;
                }
                case Function::ASin:
                    value = asin_complex(args[0]);
                    if (context.degree_mode) {
                        value = scale_complex(value, real(180.0) / kPi);
                    }
                    break;
                case Function::ACos:
                    value = acos_complex(args[0]);
                    if (context.degree_mode) {
                        value = scale_complex(value, real(180.0) / kPi);
                    }
                    break;
                case Function::ATan:
                    if (args[0].real == real(0.0) && std::fabs(args[0].imag) == real(1.0)) {
                        return fail(EvalError::Domain, token.pos);
                    }
                    value = atan_complex(args[0]);
                    if (context.degree_mode) {
                        value = scale_complex(value, real(180.0) / kPi);
                    }
                    break;
                case Function::Sqrt:
                    value = sqrt_complex(args[0]);
                    break;
                case Function::Root: {
                    CalcReal index = real(0.0);
                    if (!scalar_value(args[0], index) || index == real(0.0)) {
                        return fail(EvalError::Domain, token.pos);
                    }
                    if (zero_complex(args[1]) && index < real(0.0)) {
                        return fail(EvalError::DivideByZero, token.pos);
                    }
                    int integer = 0;
                    if (args[1].imag == real(0.0) && args[1].real < real(0.0) &&
                        is_near_integer(index, integer) && integer % 2 != 0) {
                        value = make_complex(-pow_fast(-args[1].real, real(1.0) / index), real(0.0));
                    } else if (args[1].imag == real(0.0) && args[1].real >= real(0.0)) {
                        value = make_complex(pow_fast(args[1].real, real(1.0) / index), real(0.0));
                    } else {
                        value = pow_complex(args[1], make_complex(real(1.0) / index, real(0.0)));
                    }
                    break;
                }
                case Function::Log:
                    if (zero_complex(args[0])) return fail(EvalError::Domain, token.pos);
                    value = div_complex(log_complex(args[0]), make_complex(std::log(real(10.0)), real(0.0)));
                    break;
                case Function::Ln:
                    if (zero_complex(args[0])) return fail(EvalError::Domain, token.pos);
                    value = log_complex(args[0]);
                    break;
                case Function::Abs:
                    value = make_complex(std::hypot(args[0].real, args[0].imag), real(0.0));
                    break;
                case Function::Round: {
                    int digits = 0;
                    if (token.arity == 2 && !integer_value(args[1], digits)) {
                        return fail(EvalError::Domain, token.pos);
                    }
                    if (digits < -9 || digits > 9) {
                        return fail(EvalError::Domain, token.pos);
                    }
                    const CalcReal scale = pow_integer(real(10.0), digits);
                    value = make_complex(round_decimal(args[0].real, scale),
                                         round_decimal(args[0].imag, scale));
                    break;
                }
                case Function::IPart: {
                    CalcReal scalar = real(0.0);
                    if (!scalar_value(args[0], scalar)) {
                        return fail(EvalError::Domain, token.pos);
                    }
                    value = make_complex(scalar >= real(0.0) ? std::floor(scalar) : std::ceil(scalar), real(0.0));
                    break;
                }
                case Function::FPart: {
                    CalcReal scalar = real(0.0);
                    if (!scalar_value(args[0], scalar)) {
                        return fail(EvalError::Domain, token.pos);
                    }
                    const CalcReal whole = scalar >= real(0.0) ? std::floor(scalar) : std::ceil(scalar);
                    value = make_complex(scalar - whole, real(0.0));
                    break;
                }
                case Function::Int: {
                    CalcReal scalar = real(0.0);
                    if (!scalar_value(args[0], scalar)) {
                        return fail(EvalError::Domain, token.pos);
                    }
                    value = make_complex(std::floor(scalar), real(0.0));
                    break;
                }
                case Function::Min:
                case Function::Max: {
                    CalcReal best = real(0.0);
                    if (!scalar_value(args[0], best)) {
                        return fail(EvalError::Domain, token.pos);
                    }
                    for (int a = 1; a < token.arity; ++a) {
                        CalcReal scalar = real(0.0);
                        if (!scalar_value(args[a], scalar)) {
                            return fail(EvalError::Domain, token.pos);
                        }
                        if ((token.function == Function::Min && scalar < best) ||
                            (token.function == Function::Max && scalar > best)) {
                            best = scalar;
                        }
                    }
                    value = make_complex(best, real(0.0));
                    break;
                }
                case Function::Lcm:
                case Function::Gcd:
                case Function::Remainder: {
                    int lhs = 0;
                    int rhs = 0;
                    if (!integer_value(args[0], lhs) || !integer_value(args[1], rhs)) {
                        return fail(EvalError::Domain, token.pos);
                    }
                    if (token.function == Function::Gcd) {
                        value = make_complex(static_cast<CalcReal>(gcd_int(lhs, rhs)), real(0.0));
                    } else if (token.function == Function::Lcm) {
                        const int gcd = gcd_int(lhs, rhs);
                        if (gcd == 0) {
                            value = make_complex(real(0.0), real(0.0));
                        } else {
                            value = make_complex(std::fabs(static_cast<CalcReal>(lhs / gcd) * static_cast<CalcReal>(rhs)),
                                                 real(0.0));
                        }
                    } else {
                        if (rhs == 0) {
                            return fail(EvalError::DivideByZero, token.pos);
                        }
                        value = make_complex(static_cast<CalcReal>(lhs % rhs), real(0.0));
                    }
                    break;
                }
                case Function::LogBase: {
                    CalcReal value_arg = real(0.0);
                    CalcReal base = real(0.0);
                    if (!scalar_value(args[0], value_arg) || !scalar_value(args[1], base) ||
                        value_arg <= real(0.0) || base <= real(0.0) || base == real(1.0)) {
                        return fail(EvalError::Domain, token.pos);
                    }
                    value = make_complex(std::log(value_arg) / std::log(base), real(0.0));
                    break;
                }
                case Function::Conj:
                    value = make_complex(args[0].real, -args[0].imag);
                    break;
                case Function::Real:
                    value = make_complex(args[0].real, real(0.0));
                    break;
                case Function::Imag:
                    value = make_complex(args[0].imag, real(0.0));
                    break;
                case Function::Angle: {
                    CalcReal angle = std::atan2(clean_zero(args[0].imag), clean_zero(args[0].real));
                    if (context.degree_mode) {
                        angle *= real(180.0) / kPi;
                    }
                    value = make_complex(angle, real(0.0));
                    break;
                }
                case Function::Rand:
                    value = make_complex(random_unit(context), real(0.0));
                    break;
                case Function::RandInt:
                case Function::RandIntNoRep: {
                    int lo = 0;
                    int hi = 0;
                    if (!integer_value(args[0], lo) || !integer_value(args[1], hi)) {
                        return fail(EvalError::Domain, token.pos);
                    }
                    if (hi < lo) {
                        const int tmp = hi;
                        hi = lo;
                        lo = tmp;
                    }
                    const std::uint32_t span = static_cast<std::uint32_t>(static_cast<std::int64_t>(hi) - lo + 1);
                    value = make_complex(static_cast<CalcReal>(static_cast<std::int64_t>(lo) + next_random_u32(context) % span),
                                         real(0.0));
                    break;
                }
                case Function::RandNorm: {
                    CalcReal mean = real(0.0);
                    CalcReal sd = real(0.0);
                    if (!scalar_value(args[0], mean) || !scalar_value(args[1], sd) || sd < real(0.0)) {
                        return fail(EvalError::Domain, token.pos);
                    }
                    CalcReal u1 = random_unit(context);
                    const CalcReal u2 = random_unit(context);
                    if (u1 <= real(0.0)) {
                        u1 = real(1.0) / real(16777216.0);
                    }
                    const CalcReal z = std::sqrt(real(-2.0) * std::log(u1)) * std::cos(real(2.0) * kPi * u2);
                    value = make_complex(mean + sd * z, real(0.0));
                    break;
                }
                case Function::RandBin: {
                    int trials = 0;
                    CalcReal p = real(0.0);
                    if (!integer_value(args[0], trials) || !scalar_value(args[1], p) ||
                        trials < 0 || trials > 10000 || p < real(0.0) || p > real(1.0)) {
                        return fail(EvalError::Domain, token.pos);
                    }
                    if (!consume_evaluation_work(static_cast<unsigned>(trials))) {
                        return fail(g_evaluation_limit_error, token.pos);
                    }
                    int count = 0;
                    for (int trial = 0; trial < trials; ++trial) {
                        if (random_unit(context) < p) {
                            ++count;
                        }
                    }
                    value = make_complex(static_cast<CalcReal>(count), real(0.0));
                    break;
                }
                case Function::NPr:
                case Function::NCr: {
                    int n = 0;
                    int r = 0;
                    if (!integer_value(args[0], n) || !integer_value(args[1], r) || n < 0 || r < 0 || r > n) {
                        return fail(EvalError::Domain, token.pos);
                    }
                    CalcReal computed = real(0.0);
                    const bool ok = token.function == Function::NPr ? permutation_value(n, r, computed)
                                                                     : combination_value(n, r, computed);
                    if (!ok) {
                        return fail(g_evaluation_limit_error != EvalError::None ? g_evaluation_limit_error : EvalError::Overflow,
                                    token.pos);
                    }
                    value = make_complex(computed, real(0.0));
                    break;
                }
                case Function::Factorial: {
                    int n = 0;
                    if (!integer_value(args[0], n) || n < 0) {
                        return fail(EvalError::Domain, token.pos);
                    }
                    if (n > (sizeof(CalcReal) == sizeof(float) ? 34 : 170)) {
                        return fail(EvalError::Overflow, token.pos);
                    }
                    if (!consume_evaluation_work(static_cast<unsigned>(n > 1 ? n - 1 : 0))) {
                        return fail(g_evaluation_limit_error, token.pos);
                    }
                    value = make_complex(factorial_value(n), real(0.0));
                    break;
                }
                default: return fail(EvalError::UnknownIdentifier, token.pos);
            }
            if (!finite_complex(value)) {
                return fail(EvalError::Overflow, token.pos);
            }
            stack_count -= token.arity;
            if (stack_count >= kMaxStack) {
                return fail(EvalError::StackOverflow, token.pos);
            }
            stack[stack_count++] = value;
            continue;
        }
    }

    if (stack_count != 1) {
        return fail(EvalError::UnexpectedToken, 0);
    }
    return ok(stack[0]);
}

bool supports_real_fast_path(const ParseState& state) {
    for (int i = 0; i < state.output_count; ++i) {
        const Token& token = state.output[i];
        if (token.kind == TokenKind::Number && token.imag != real(0.0)) {
            return false;
        }
        if (token.kind != TokenKind::Function) {
            continue;
        }
        switch (token.function) {
            case Function::Sin:
            case Function::Cos:
            case Function::Tan:
            case Function::ASin:
            case Function::ACos:
            case Function::ATan:
            case Function::Sqrt:
            case Function::Root:
            case Function::Log:
            case Function::Ln:
            case Function::Abs:
            case Function::Round:
            case Function::IPart:
            case Function::FPart:
            case Function::Int:
            case Function::Min:
            case Function::Max:
            case Function::LogBase:
            case Function::Conj:
            case Function::Real:
            case Function::Imag:
            case Function::Angle: break;
            case Function::Not: break;
            default: if (!is_distribution(token.function) && !is_hyperbolic(token.function)) return false; break;
        }
    }
    return true;
}

EvalResult evaluate_rpn_real(const ParseState& state,
                             EvalContext& context,
                             char override_variable,
                             CalcReal override_value,
                             bool& used) {
    used = true;
    if (!consume_evaluation_work(static_cast<unsigned>(state.output_count))) {
        return fail(g_evaluation_limit_error, 0);
    }
    int stack_count = 0;
    for (int i = 0; i < state.output_count; ++i) {
        const Token& token = state.output[i];
        if (token.kind == TokenKind::Number) {
            if (token.imag != real(0.0) || stack_count >= kMaxStack) {
                used = token.imag == real(0.0);
                return used ? fail(EvalError::StackOverflow, token.pos) : fail(EvalError::Domain, token.pos);
            }
            g_real_eval_stack[stack_count++] = token.number;
            continue;
        }
        if (token.kind == TokenKind::Variable) {
            CalcReal value = real(0.0);
            CalcReal imag = real(0.0);
            if (token.variable == '@') {
                value = context.ans;
                imag = context.ans_imag;
            } else {
                const int idx = token.variable - 'A';
                if (idx < 0 || idx >= 26) {
                    return fail(EvalError::UnknownIdentifier, token.pos);
                }
                if (override_variable != '\0' && token.variable == override_variable) {
                    value = override_value;
                } else if (inherited_override(token.variable, value)) {
                    imag = real(0.0);
                } else if (context.variable_valid[idx]) {
                    value = context.variables[idx];
                    imag = context.variable_imag[idx];
                } else {
                    return fail(EvalError::UnknownIdentifier, token.pos);
                }
            }
            if (imag != real(0.0)) {
                used = false;
                return fail(EvalError::Domain, token.pos);
            }
            if (stack_count >= kMaxStack) {
                return fail(EvalError::StackOverflow, token.pos);
            }
            g_real_eval_stack[stack_count++] = value;
            continue;
        }
        if (token.kind == TokenKind::Operator) {
            if (token.op == '~') {
                if (stack_count < 1) {
                    return fail(EvalError::UnexpectedToken, token.pos);
                }
                g_real_eval_stack[stack_count - 1] = -g_real_eval_stack[stack_count - 1];
            } else {
                if (stack_count < 2) {
                    return fail(EvalError::UnexpectedToken, token.pos);
                }
                const CalcReal rhs = g_real_eval_stack[--stack_count];
                const CalcReal lhs = g_real_eval_stack[--stack_count];
                CalcReal value = real(0.0);
                if (is_test_operator(token.op)) {
                    if (!std::isfinite(lhs) || !std::isfinite(rhs)) return fail(EvalError::Domain, token.pos);
                    value = scalar_test(token.op, lhs, rhs) ? real(1.0) : real(0.0);
                } else switch (token.op) {
                    case '+': value = lhs + rhs; break;
                    case '-': value = lhs - rhs; break;
                    case '*': value = lhs * rhs; break;
                    case '/':
                        if (rhs == real(0.0)) {
                            return fail(EvalError::DivideByZero, token.pos);
                        }
                        value = lhs / rhs;
                        break;
                    case '^': {
                        if (lhs == real(0.0)) {
                            if (rhs == real(0.0)) return fail(EvalError::Domain, token.pos);
                            if (rhs < real(0.0)) return fail(EvalError::DivideByZero, token.pos);
                        }
                        int integer = 0;
                        if (lhs < real(0.0) && !is_integer_exponent(rhs, integer)) {
                            used = false;
                            return fail(EvalError::Domain, token.pos);
                        }
                        value = pow_fast(lhs, rhs);
                        break;
                    }
                    default: return fail(EvalError::InvalidToken, token.pos);
                }
                g_real_eval_stack[stack_count++] = value;
            }
            if (!std::isfinite(g_real_eval_stack[stack_count - 1])) {
                return fail(EvalError::Overflow, token.pos);
            }
            continue;
        }
        if (token.kind != TokenKind::Function || !valid_arity(token.function, token.arity) || stack_count < token.arity) {
            return fail(EvalError::UnexpectedToken, token.pos);
        }
        CalcReal* args = g_real_eval_stack + stack_count - token.arity;
        CalcReal value = real(0.0);
        if (is_hyperbolic(token.function)) {
            const EvalError error = hyperbolic_value(token.function, args[0], value);
            if (error != EvalError::None) return fail(error, token.pos);
        } else if (is_distribution(token.function)) {
            const EvalResult result = evaluate_distribution(distribution_function(token.function), args,
                                                             token.arity, consume_evaluation_work);
            if (!result.ok) {
                if (result.error == EvalError::NoConvergence) g_evaluation_limit_error = result.error;
                return fail(result.error, token.pos);
            }
            value = result.value;
        } else switch (token.function) {
            case Function::Not:
                if (!std::isfinite(args[0])) return fail(EvalError::Domain, token.pos);
                value = args[0] == real(0.0) ? real(1.0) : real(0.0);
                break;
            case Function::Sin: {
                const CalcReal arg = trig_radians(args[0], context.degree_mode);
                value = std::sin(arg);
                break;
            }
            case Function::Cos: {
                const CalcReal arg = trig_radians(args[0], context.degree_mode);
                value = std::cos(arg);
                break;
            }
            case Function::Tan: {
                if (tangent_pole(args[0], context.degree_mode)) return fail(EvalError::Domain, token.pos);
                const CalcReal arg = trig_radians(args[0], context.degree_mode);
                value = std::tan(arg);
                break;
            }
            case Function::ASin:
                if (args[0] < real(-1.0) || args[0] > real(1.0)) {
                    used = false;
                    return fail(EvalError::Domain, token.pos);
                }
                value = std::asin(args[0]);
                if (context.degree_mode) value *= real(180.0) / kPi;
                break;
            case Function::ACos:
                if (args[0] < real(-1.0) || args[0] > real(1.0)) {
                    used = false;
                    return fail(EvalError::Domain, token.pos);
                }
                value = std::acos(args[0]);
                if (context.degree_mode) value *= real(180.0) / kPi;
                break;
            case Function::ATan:
                value = std::atan(args[0]);
                if (context.degree_mode) value *= real(180.0) / kPi;
                break;
            case Function::Sqrt:
                if (args[0] < real(0.0)) {
                    used = false;
                    return fail(EvalError::Domain, token.pos);
                }
                value = std::sqrt(args[0]);
                break;
            case Function::Root: {
                const CalcReal index = args[0];
                const CalcReal radicand = args[1];
                if (index == real(0.0)) return fail(EvalError::Domain, token.pos);
                if (radicand == real(0.0) && index < real(0.0)) return fail(EvalError::DivideByZero, token.pos);
                if (radicand < real(0.0)) {
                    int integer = 0;
                    if (!is_near_integer(index, integer) || integer % 2 == 0) {
                        used = false;
                        return fail(EvalError::Domain, token.pos);
                    }
                    value = -pow_fast(-radicand, real(1.0) / index);
                } else {
                    value = pow_fast(radicand, real(1.0) / index);
                }
                break;
            }
            case Function::Log:
                if (args[0] <= real(0.0)) {
                    used = args[0] == real(0.0);
                    return fail(EvalError::Domain, token.pos);
                }
                value = std::log10(args[0]);
                break;
            case Function::Ln:
                if (args[0] <= real(0.0)) {
                    used = args[0] == real(0.0);
                    return fail(EvalError::Domain, token.pos);
                }
                value = std::log(args[0]);
                break;
            case Function::Abs: value = std::fabs(args[0]); break;
            case Function::Round: {
                int digits = 0;
                if (token.arity == 2 && !is_near_integer(args[1], digits)) {
                    return fail(EvalError::Domain, token.pos);
                }
                if (digits < -9 || digits > 9) return fail(EvalError::Domain, token.pos);
                const CalcReal scale = pow_integer(real(10.0), digits);
                value = round_decimal(args[0], scale);
                break;
            }
            case Function::IPart: value = args[0] >= real(0.0) ? std::floor(args[0]) : std::ceil(args[0]); break;
            case Function::FPart: {
                const CalcReal whole = args[0] >= real(0.0) ? std::floor(args[0]) : std::ceil(args[0]);
                value = args[0] - whole;
                break;
            }
            case Function::Int: value = std::floor(args[0]); break;
            case Function::Min:
            case Function::Max:
                value = args[0];
                for (int a = 1; a < token.arity; ++a) {
                    if ((token.function == Function::Min && args[a] < value) ||
                        (token.function == Function::Max && args[a] > value)) value = args[a];
                }
                break;
            case Function::LogBase:
                if (args[0] <= real(0.0) || args[1] <= real(0.0) || args[1] == real(1.0)) {
                    return fail(EvalError::Domain, token.pos);
                }
                value = std::log(args[0]) / std::log(args[1]);
                break;
            case Function::Conj:
            case Function::Real: value = args[0]; break;
            case Function::Imag: value = real(0.0); break;
            case Function::Angle:
                value = args[0] < real(0.0) ? kPi : real(0.0);
                if (context.degree_mode) value *= real(180.0) / kPi;
                break;
            default:
                used = false;
                return fail(EvalError::Domain, token.pos);
        }
        if (!std::isfinite(value)) {
            return fail(EvalError::Overflow, token.pos);
        }
        stack_count -= token.arity;
        if (stack_count >= kMaxStack) {
            return fail(EvalError::StackOverflow, token.pos);
        }
        g_real_eval_stack[stack_count++] = value;
    }
    if (stack_count != 1) {
        return fail(EvalError::UnexpectedToken, 0);
    }
    return ok(make_complex(g_real_eval_stack[0], real(0.0)));
}

const char* skip_spaces(const char* text) {
    while (*text != '\0' && std::isspace(static_cast<unsigned char>(*text))) {
        ++text;
    }
    return text;
}

int find_store_arrow(const char* expression) {
    int depth = 0;
    for (int i = 0; expression[i] != '\0'; ++i) {
        if (is_open_paren(expression[i])) {
            ++depth;
        } else if (is_close_paren(expression[i]) && depth > 0) {
            --depth;
        } else if (depth == 0 && expression[i] == '-' && expression[i + 1] == '>') {
            return i;
        }
    }
    return -1;
}

EvalResult evaluate_impl(const char* expression,
                         EvalContext& context,
                         char override_variable,
                         CalcReal override_value,
                         bool update_ans) {
    const EvaluationFrame frame(override_variable, override_value);
    if (!frame.active) {
        return fail(g_evaluation_limit_error, 0);
    }
    if (expression == nullptr) {
        return fail(EvalError::EmptyExpression, 0);
    }

    const char* start = skip_spaces(expression);
    const int store_pos = find_store_arrow(start);
    if (store_pos >= 0) {
        const char* rhs = skip_spaces(start + store_pos + 2);
        if (!std::isalpha(static_cast<unsigned char>(rhs[0])) || skip_spaces(rhs + 1)[0] != '\0') {
            return fail(EvalError::Assignment, static_cast<int>(rhs - expression));
        }
        const char variable = static_cast<char>(std::toupper(static_cast<unsigned char>(rhs[0])));
        if (variable < 'A' || variable > 'Z') {
            return fail(EvalError::Assignment, static_cast<int>(rhs - expression));
        }
        char lhs[kExpressionCapacity]{};
        if (store_pos <= 0 || store_pos >= kExpressionCapacity) {
            return fail(EvalError::Assignment, static_cast<int>(start - expression + store_pos));
        }
        for (int i = 0; i < store_pos; ++i) {
            lhs[i] = start[i];
        }
        lhs[store_pos] = '\0';
        EvalResult assigned = evaluate_impl(lhs, context, override_variable, override_value, update_ans);
        if (!assigned.ok) {
            return assigned;
        }
        const int idx = variable - 'A';
        context.variables[idx] = assigned.value;
        context.variable_imag[idx] = assigned.imag;
        context.variable_valid[idx] = true;
        if (update_ans) {
            context.ans = assigned.value;
            context.ans_imag = assigned.imag;
        }
        return assigned;
    }

    if (std::isalpha(static_cast<unsigned char>(start[0]))) {
        const char variable = static_cast<char>(std::toupper(static_cast<unsigned char>(start[0])));
        const char* after_var = skip_spaces(start + 1);
        if (*after_var == '=' && after_var[1] != '=') {
            if (variable < 'A' || variable > 'Z') {
                return fail(EvalError::Assignment, static_cast<int>(start - expression));
            }
            EvalResult assigned = evaluate_impl(after_var + 1, context, override_variable, override_value, update_ans);
            if (!assigned.ok) {
                return assigned;
            }
            const int idx = variable - 'A';
            context.variables[idx] = assigned.value;
            context.variable_imag[idx] = assigned.imag;
            context.variable_valid[idx] = true;
            if (update_ans) {
                context.ans = assigned.value;
                context.ans_imag = assigned.imag;
            }
            return assigned;
        }
    }

    const bool cacheable = !contains_special_function(start);
    if (cacheable && g_cached_parse_valid && std::strcmp(start, g_cached_source) == 0) {
        EvalResult result = evaluate_rpn(g_cached_parse, context, override_variable, override_value);
        if (result.ok && update_ans) {
            context.ans = result.value;
            context.ans_imag = result.imag;
        }
        return result;
    }

    char special_expanded[kExpressionCapacity]{};
    if (!expand_special_functions(start, context, override_variable, override_value, special_expanded, kExpressionCapacity)) {
        return fail(g_evaluation_limit_error != EvalError::None ? g_evaluation_limit_error : EvalError::Domain, 0);
    }
    char expanded[kExpressionCapacity]{};
    if (!expand_roots(special_expanded, expanded, kExpressionCapacity)) {
        return fail(EvalError::TooManyTokens, 0);
    }
    ParseState& state = g_cached_parse;
    state.output_count = 0;
    state.operator_count = 0;
    state.error = EvalError::None;
    state.error_pos = -1;
    if (!parse_to_rpn(expanded, state)) {
        g_cached_parse_valid = false;
        return fail(state.error, state.error_pos);
    }
    ++g_compile_generation;
    if (g_compile_generation == 0) {
        ++g_compile_generation;
    }
    if (cacheable) {
        std::snprintf(g_cached_source, sizeof(g_cached_source), "%s", start);
        g_cached_parse_valid = true;
    } else {
        g_cached_parse_valid = false;
    }

    EvalResult result = evaluate_rpn(state, context, override_variable, override_value);
    if (result.ok && update_ans) {
        context.ans = result.value;
        context.ans_imag = result.imag;
    }
    return result;
}

EvalResult evaluate_transaction(const char* expression, EvalContext& context, char variable, CalcReal value) {
    reset_evaluation_work();
    // A numerical body can assign variables or draw random values before a
    // later sample fails. Commit the complete calculation only on success.
    EvalContext pending = context;
    const EvalResult result = evaluate_impl(expression, pending, variable, value, true);
    if (result.ok) context = pending;
    return result;
}

}  // namespace

void eval_context_init(EvalContext& context) {
    for (int i = 0; i < 26; ++i) {
        context.variables[i] = 0.0;
        context.variable_imag[i] = 0.0;
        context.variable_valid[i] = false;
    }
    context.ans = 0.0;
    context.ans_imag = 0.0;
    context.degree_mode = false;
    context.rng_state = 0x1234abcdU;
    context.variables['X' - 'A'] = 0.0;
    context.variable_imag['X' - 'A'] = 0.0;
    context.variable_valid['X' - 'A'] = true;
}

EvalResult evaluate_expression(const char* expression, EvalContext& context) {
    return evaluate_transaction(expression, context, '\0', 0.0);
}

EvalResult evaluate_expression_with_x(const char* expression, EvalContext& context, CalcReal x_value) {
    return evaluate_transaction(expression, context, 'X', x_value);
}

EvalResult evaluate_expression_with_x_readonly(const char* expression, const EvalContext& context, CalcReal x_value) {
    reset_evaluation_work();
    EvalContext copy = context;
    return evaluate_impl(expression, copy, 'X', x_value, false);
}

bool compile_expression(const char* expression, CompiledExpression& compiled) {
    compiled = {};
    if (expression == nullptr) {
        return false;
    }
    const char* start = skip_spaces(expression);
    if (*start == '\0' || find_store_arrow(start) >= 0 || contains_special_function(start)) {
        return false;
    }
    const char* after_var = skip_spaces(start + 1);
    if (std::isalpha(static_cast<unsigned char>(start[0])) && *after_var == '=' && after_var[1] != '=') {
        return false;
    }
    if (!g_cached_parse_valid || std::strcmp(start, g_cached_source) != 0) {
        char expanded[kExpressionCapacity]{};
        if (!expand_roots(start, expanded, kExpressionCapacity)) {
            return false;
        }
        g_cached_parse.output_count = 0;
        g_cached_parse.operator_count = 0;
        g_cached_parse.error = EvalError::None;
        g_cached_parse.error_pos = -1;
        if (!parse_to_rpn(expanded, g_cached_parse)) {
            g_cached_parse_valid = false;
            return false;
        }
        std::snprintf(g_cached_source, sizeof(g_cached_source), "%s", start);
        g_cached_parse_valid = true;
        ++g_compile_generation;
        if (g_compile_generation == 0) {
            ++g_compile_generation;
        }
    }
    compiled.generation = g_compile_generation;
    compiled.valid = true;
    compiled.real_fast_path = supports_real_fast_path(g_cached_parse);
    return true;
}

EvalResult evaluate_compiled_with_x_readonly(const CompiledExpression& compiled,
                                             const EvalContext& context,
                                             CalcReal x_value) {
    reset_evaluation_work();
    if (!compiled.valid || !g_cached_parse_valid || compiled.generation != g_compile_generation) {
        return fail(EvalError::InvalidToken, 0);
    }
    EvalContext copy = context;
    if (compiled.real_fast_path) {
        bool used = false;
        EvalResult result = evaluate_rpn_real(g_cached_parse, copy, 'X', x_value, used);
        if (used) {
            return result;
        }
    }
    return evaluate_rpn(g_cached_parse, copy, 'X', x_value);
}

const char* eval_error_text(EvalError error) {
    switch (error) {
        case EvalError::None: return "OK";
        case EvalError::EmptyExpression: return "EMPTY";
        case EvalError::InvalidToken: return "BAD TOKEN";
        case EvalError::UnexpectedToken: return "SYNTAX";
        case EvalError::TooManyTokens: return "TOO LONG";
        case EvalError::StackOverflow: return "STACK";
        case EvalError::MismatchedParentheses: return "PARENS";
        case EvalError::UnknownIdentifier: return "UNKNOWN";
        case EvalError::DivideByZero: return "DIV ZERO";
        case EvalError::Domain: return "DOMAIN";
        case EvalError::Overflow: return "OVERFLOW";
        case EvalError::Assignment: return "ASSIGN";
        case EvalError::WorkLimit: return "WORK LIMIT";
        case EvalError::NoConvergence: return "NO CONVERGE";
        default: return "ERROR";
    }
}

}  // namespace calc
