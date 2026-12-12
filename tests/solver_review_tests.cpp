#include "calc/calculator.hpp"
#include "calc/number_format.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <limits>

// Independent public-key Solver review. State is observed through the portable
// persistence callback rather than implementation-only calculator internals.
namespace {
using namespace calc;
int checks = 0;
int failures = 0;
const char* section = "setup";
const char* output_directory = nullptr;
struct GuardedDisplay {
    Color before[16];
    Color pixels[kLcdWidth * kLcdHeight];
    Color after[16];
} display;
Color reference[kLcdWidth * kLcdHeight];
unsigned char record[kSessionSnapshotSize];
bool record_present = false;

void check(bool condition, const char* message) {
    ++checks;
    if (!condition) { ++failures;std::printf("FAIL [%s]: %s\n", section, message); }
}
bool read_record(void*, const char* key, void* output, std::size_t size) {
    if (!record_present || std::strcmp(key, "session-v1") != 0 || size != sizeof(record)) return false;
    std::memcpy(output, record, size);return true;
}
bool write_record(void*, const char* key, const void* input, std::size_t size) {
    if (std::strcmp(key, "session-v1") != 0 || size != sizeof(record)) return false;
    std::memcpy(record, input, size);record_present = true;return true;
}
std::uint32_t clock_millis(void*) { return 0; }
Platform platform{{display.pixels, kLcdWidth, kLcdHeight}, {nullptr, read_record, write_record},
                  {nullptr, clock_millis}, {}};
void press(Key key) { calc_key_down(key);calc_key_up(key); }
void repeat(Key key, int count) { for (int i = 0; i < count; ++i) press(key); }
void type_expression(const char* text) {
    for (const char* p = text; *p; ++p) {
        if (*p >= '0' && *p <= '9') press(static_cast<Key>(static_cast<int>(Key::Digit0) + *p - '0'));
        else if (*p == 'X') press(Key::X);
        else if (*p == 'e' || *p == 'E') { press(Key::Second);press(Key::Divide); }
        else if (*p == 'i') { press(Key::Alpha);press(Key::Dot); }
        else if (*p >= 'A' && *p <= 'Z') press(static_cast<Key>(static_cast<int>(Key::LetterA) + *p - 'A'));
        else if (*p == '.') press(Key::Dot);
        else if (*p == '-') press(Key::Negate);
        else if (*p == '+') press(Key::Add);
        else if (*p == '*') press(Key::Multiply);
        else if (*p == '/') press(Key::Divide);
        else if (*p == '(') press(Key::LParen);
        else if (*p == ')') press(Key::RParen);
        else if (*p == '=') press(Key::Equal);
        else if (*p == '^' && p[1] == '2') { press(Key::Square);++p; }
        else check(false, "review fixture uses a supported semantic key");
    }
}
void number_text(CalcReal value, char* output, std::size_t capacity) {
    check(format_number(value, output, capacity), "numeric test bound has a reusable full-precision representation");
}
void set_value(const char* text) {
    repeat(Key::Right, kNumberBufferCapacity);repeat(Key::Delete, kNumberBufferCapacity);
    type_expression(text);
}
void begin(const char* expression, const char* lower = "-10", const char* upper = "10", const char* guess = "0") {
    record_present = false;
    std::fill(std::begin(display.before), std::end(display.before), Color(0x5aa5));
    std::fill(std::begin(display.after), std::end(display.after), Color(0x5aa5));
    calc_init(platform);
    press(Key::Digit7);press(Key::Store);press(Key::X);press(Key::Enter);
    press(Key::Digit1);press(Key::Digit3);press(Key::Enter);
    press(Key::Math);press(Key::Alpha);press(Key::Program);
    check(calc_screen() == Screen::Solver, "physical Math / Alpha PRGM route opens Solver");
    type_expression(expression);
    press(Key::Down);press(Key::Down);set_value(lower);
    press(Key::Down);set_value(upper);
    press(Key::Down);set_value(guess);
}
void render() {
    calc_render();
    const auto intact = [](Color value) { return value == Color(0x5aa5); };
    check(std::all_of(std::begin(display.before), std::end(display.before), intact) &&
          std::all_of(std::begin(display.after), std::end(display.after), intact),
          "Solver render preserves framebuffer guards");
}
void save_frame(const char* name) {
    if (output_directory == nullptr) return;
    char path[512]{};std::snprintf(path, sizeof(path), "%s/%s.ppm", output_directory, name);
    std::FILE* file = std::fopen(path, "wb");
    check(file != nullptr, "Solver review screenshot opens");
    if (!file) return;
    std::fprintf(file, "P6\n320 240\n255\n");
    for (Color pixel : display.pixels) {
        const unsigned char rgb[] = {static_cast<unsigned char>(((pixel >> 11) & 31) * 255 / 31),
                                    static_cast<unsigned char>(((pixel >> 5) & 63) * 255 / 63),
                                    static_cast<unsigned char>((pixel & 31) * 255 / 31)};
        std::fwrite(rgb, 1, sizeof(rgb), file);
    }
    check(std::fclose(file) == 0, "Solver review screenshot completes");
}
CalcReal saved_number(std::size_t offset) {
    std::uint64_t bits = 0;
    for (std::size_t i = 0; i < sizeof(CalcReal); ++i) bits |= std::uint64_t(record[offset + i]) << (8 * i);
    CalcReal value = 0;
    if (sizeof(CalcReal) == 4) { const auto narrow = static_cast<std::uint32_t>(bits);std::memcpy(&value, &narrow, 4); }
    else std::memcpy(&value, &bits, 8);
    return value;
}
void install_complex_bound(int field) {
    // Physical numeric fields intentionally accept a smaller alphabet. A
    // persisted editor may contain any validated expression text, so exercise
    // this parser boundary through the public storage hook with a valid CRC.
    check(calc_save_state() == PersistenceStatus::Saved, "prepare a valid session for the numeric-field parser boundary");
    std::uint32_t payload = 0;
    for (int i = 0; i < 4; ++i) payload |= std::uint32_t(record[16 + i]) << (8 * i);
    const std::size_t offset = 24 + payload - 1 - 3 * (kNumberBufferCapacity + 1) +
                               field * (kNumberBufferCapacity + 1);
    const char* text = field == 0 ? "-10+1e-12*i" : field == 1 ? "10+1e-12*i" : "1e-12*i";
    const std::size_t length = std::strlen(text);
    std::memset(record + offset, 0, kNumberBufferCapacity + 1);
    record[offset] = static_cast<unsigned char>(length);
    std::memcpy(record + offset + 1, text, length);
    record[offset + kNumberBufferCapacity] = static_cast<unsigned char>(length);
    std::uint32_t crc = 0xffffffffu;
    for (std::size_t i = 0; i < sizeof(record); ++i) {
        if (i >= 20 && i < 24) continue;
        crc ^= record[i];
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    crc = ~crc;
    for (int i = 0; i < 4; ++i) record[20 + i] = static_cast<unsigned char>(crc >> (8 * i));
    calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::Restored && calc_screen() == Screen::Solver,
          "a valid saved complex numeric draft restores before evaluation");
    check(calc_save_state() == PersistenceStatus::Unchanged &&
          std::memcmp(record + offset + 1, text, length) == 0,
          "the intended nonreal bound or guess is present unchanged in its restored editor");
}
struct Outcome { bool valid; bool changed; CalcReal answer; CalcReal variable; };
Outcome solve(const char* screenshot = nullptr) {
    press(Key::Enter);render();
    if (screenshot != nullptr) save_frame(screenshot);
    const PersistenceStatus status = calc_save_state();
    const bool valid = status == PersistenceStatus::Saved || status == PersistenceStatus::Unchanged;
    check(valid, "Solver leaves finite, valid, persistable user state");
    if (!valid) return {false, true, 0, 0};
    constexpr std::size_t ans_offset = 24 + 26 * (1 + 2 * sizeof(CalcReal));
    constexpr std::size_t x_offset = 24 + ('X' - 'A') * (1 + 2 * sizeof(CalcReal)) + 1;
    const CalcReal answer = saved_number(ans_offset);
    const CalcReal variable = saved_number(x_offset);
    return {true, answer != CalcReal(13) || variable != CalcReal(7), answer, variable};
}
void expect_no_root(const char* name, const char* expression, const char* screenshot = nullptr) {
    section = name;begin(expression);
    const Outcome result = solve(screenshot);
    if (result.changed) std::printf("OBS [%s]: Ans=%.17g X=%.17g\n", section, double(result.answer), double(result.variable));
    check(result.valid && !result.changed, "an equation without a real root must not publish one or overwrite Ans/X");
}
void expect_root(const char* name, const char* expression, const char* lo, const char* hi,
                 const char* guess, CalcReal expected) {
    section = name;begin(expression, lo, hi, guess);
    const Outcome result = solve();
    const CalcReal relative = sizeof(CalcReal) == 4 ? CalcReal(2e-5) : CalcReal(2e-11);
    const CalcReal tolerance = std::max(std::numeric_limits<CalcReal>::denorm_min(), std::fabs(expected) * relative);
    const bool correct = result.valid && result.changed && result.answer == result.variable &&
                         std::fabs(result.answer - expected) <= tolerance;
    if (!correct) std::printf("OBS [%s]: Ans=%.17g X=%.17g expected=%.17g\n", section,
                              double(result.answer), double(result.variable), double(expected));
    check(correct,
          "a well-resolved root is recovered independently of equation/bound scale");
}

void ordinary_and_scaled_roots() {
    const CalcReal sqrt_two = std::sqrt(CalcReal(2));
    expect_root("quadratic irrational root", "X^2-2", "0", "2", "1", sqrt_two);
    expect_root("quadratic equality", "X^2=2", "0", "2", "1", sqrt_two);
    expect_root("reversed finite bounds", "X^2-2", "2", "0", "1", sqrt_two);
    expect_root("small-scaled nonlinear", "1e-20*(X^2-2)", "0", "2", "1", sqrt_two);
    expect_root("large-scaled nonlinear", "1e20*(X^2-2)", "0", "2", "1", sqrt_two);
    expect_root("large-scaled linear", "1e20*(X-2)", "-10", "10", "0", 2);
    expect_root("small root in broad bounds", "X-1e-30", "-10", "10", "0", CalcReal(1e-30));
    char wide_low[kNumberBufferCapacity]{};
    char wide_high[kNumberBufferCapacity]{};
    number_text(-std::numeric_limits<CalcReal>::max(), wide_low, sizeof(wide_low));
    number_text(std::numeric_limits<CalcReal>::max(), wide_high, sizeof(wide_high));
    expect_root("linear root across full finite range", "X-1", wide_low, wide_high, "0", 1);
    for (CalcReal expected : {std::numeric_limits<CalcReal>::denorm_min(),
                              -std::numeric_limits<CalcReal>::denorm_min(),
                              std::numeric_limits<CalcReal>::min(), -std::numeric_limits<CalcReal>::min()}) {
        char literal[kNumberBufferCapacity]{};
        char expression[kExpressionCapacity]{};
        number_text(expected, literal, sizeof(literal));
        std::snprintf(expression, sizeof(expression), "X-(%s)", literal);
        expect_root("tiny secant correction in full range", expression, wide_low, wide_high, "0", expected);
        check(saved_number(24 + 26 * (1 + 2 * sizeof(CalcReal))) == expected,
              "the smallest representable linear root is preserved exactly rather than flushed to zero");
    }
    expect_root("cosine fixed point", "COS(X)-X", "0", "1", ".5", CalcReal(.73908513321516064166));
    expect_root("domain-limited square root", "SQRT(X)-2", "-10", "10", "0", 4);
    expect_root("domain-limited logarithm", "LN(X)", "-10", "10", "2", 1);
    expect_root("root beyond a pole", "(X-2)/(X-.01)", "-10", "10", "0", 2);
    expect_no_root("finite sign discontinuity", "(X-.01)/ABS(X-.01)");
    expect_no_root("scaled sign discontinuity", "1e-20*(X-.01)/ABS(X-.01)");
    // Keep the nonzero floor visible near adjacent X values in each precision.
    // A floor hidden beneath evaluation roundoff cannot be certified by a
    // sampling solver; that is a separate conditioning/continuity limitation.
    expect_no_root("steep nonzero sign jump", sizeof(CalcReal) == 4
        ? "(X^2-2)/ABS(X^2-2)*(1+1e8*(X^2-2)^2)"
        : "(X^2-2)/ABS(X^2-2)*(1+1e20*(X^2-2)^2)");
    expect_no_root("scaled positive function", "1e-20*(X^2+1)");

    // These repeated roots are exactly available to the evaluator. A repeated
    // root requiring an unrepresentable zero may conservatively fail instead;
    // this suite does not impose a general repeated-root convergence promise.
    expect_root("exact repeated root", "X^2", "-10", "10", "0", 0);
    expect_root("exact shifted repeated root", "(X-3)^2", "0", "10", "3", 3);
    expect_root("exact decimal repeated root", "(X-.1)^2", "0", "1", ".1", CalcReal(.1));
    expect_root("exact guessed branch", "(X-1)*(X-3)", "0", "4", "3", 3);
    expect_root("exact lower endpoint", "X^2-4", "2", "10", "0", 2);
    expect_root("exact upper endpoint", "X^2-4", "-10", "-2", "0", -2);
    expect_root("identity equation", "X=X", "-10", "10", "3", 3);

    section = "stored parameter";begin("A*X-6");
    press(Key::Home);press(Key::Digit3);press(Key::Store);press(Key::LetterA);press(Key::Enter);
    press(Key::Math);press(Key::Alpha);press(Key::Program);
    const Outcome parameter = solve();
    check(parameter.valid && std::fabs(double(parameter.answer) - 2) <= 1e-6 && saved_number(25) == 3,
          "solving with a stored parameter preserves it and publishes the selected variable");

    // Moving the root relative to scan and floating-point grids catches
    // convergence tests that happen to accept a few convenient brackets.
    for (int value = 2; value <= 80; ++value) {
        char expression[32]{};
        std::snprintf(expression, sizeof(expression), "X^2-%d", value);
        expect_root("quadratic grid sweep", expression, "0", "10", "1", std::sqrt(CalcReal(value)));
    }
}

void correctness() {
    expect_no_root("nonzero tiny constant", "0.0000001", "solver-false-constant");
    expect_no_root("positive quadratic", "X^2+0.00000001");
    expect_no_root("pole at .01", "1/(X-.01)", "solver-false-pole");
    expect_no_root("small nonreal residual", "X+1e-12*i", "solver-false-complex");
    expect_root("ordinary linear", "X-2", "-10", "10", "0", 2);
    expect_root("scaled linear", "1e-20*(X-2)", "-10", "10", "0", 2);
    expect_root("tiny root", "X-1.5e-30", "1e-30", "2e-30", "1.5e-30", CalcReal(1.5e-30));
    expect_root("endpoint root", "X-1e-30", "1e-30", "2e-30", "1.5e-30", CalcReal(1e-30));
    const CalcReal maximum = std::numeric_limits<CalcReal>::max();
    for (const CalcReal direction : {CalcReal(1), CalcReal(-1)}) {
        char lower[kNumberBufferCapacity]{};
        char upper[kNumberBufferCapacity]{};
        char root[kNumberBufferCapacity]{};
        char expression[kExpressionCapacity]{};
        const CalcReal expected = maximum * CalcReal(.7) * direction;
        number_text(maximum * (direction > 0 ? CalcReal(.6) : CalcReal(-.8)), lower, sizeof(lower));
        number_text(maximum * (direction > 0 ? CalcReal(.8) : CalcReal(-.6)), upper, sizeof(upper));
        number_text(expected, root, sizeof(root));
        std::snprintf(expression, sizeof(expression), "X-(%s)", root);
        expect_root(direction > 0 ? "huge positive linear" : "huge negative linear", expression, lower, upper, "0", expected);
    }
}

void failure_and_recovery() {
    expect_no_root("malformed equation", "X+");
    expect_no_root("ordinary no root", "X^2+1");
    section = "bad bounds";begin("X-2", "1/0", "10");
    const Outcome invalid_bound = solve();
    check(invalid_bound.valid && !invalid_bound.changed, "invalid bound preserves Ans and the selected variable");
    press(Key::Up);press(Key::Up);set_value("-10");
    const Outcome recovered = solve();
    check(recovered.valid && std::fabs(double(recovered.answer) - 2) <= 1e-6,
          "correcting the bound recovers without discarding the equation");
    calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::Restored && calc_screen() == Screen::Solver,
          "Solver inputs persist after solving and error recovery");
    const Outcome restarted = solve();
    check(restarted.valid && std::fabs(double(restarted.answer) - 2) <= 1e-6,
          "restarted Solver can solve the same retained equation");
    for (int field = 0; field < 3; ++field) {
        section = "nonreal bounds/guess";
        begin("X-2");install_complex_bound(field);
        const Outcome nonreal = solve();
        check(nonreal.valid && !nonreal.changed, "any nonzero imaginary bound or guess is rejected without changing values");
    }
}

bool same_status() {
    for (int y = 164; y < 184; ++y) for (int x = 0; x < kLcdWidth; ++x)
        if (display.pixels[y * kLcdWidth + x] != reference[y * kLcdWidth + x]) return false;
    return true;
}
void remember_status() { std::memcpy(reference, display.pixels, sizeof(reference)); }
void check_blank_status() {
    bool blank = true;
    for (int y = 164; y < 184; ++y) for (int x = 0; x < kLcdWidth; ++x)
        blank = blank && display.pixels[y * kLcdWidth + x] == Color(0xffff);
    check(blank, "an actual input change clears the earlier success message");
}

void stale_status() {
    section = "stale result status";begin("X-2");solve();
    remember_status();
    press(Key::Left);press(Key::Delete);render();
    check(same_status(), "cursor movement and deletion at the real left edge retain the valid success message");
    repeat(Key::Up, 4);repeat(Key::Right, kExpressionCapacity);press(Key::Delete);press(Key::Digit3);render();
    save_frame("solver-stale-result");
    check_blank_status();

    for (int mutation = 0; mutation < 4; ++mutation) {
        begin("X-2");solve();remember_status();
        if (mutation == 0) press(Key::Digit1);  // Guess field.
        else if (mutation == 1) { repeat(Key::Up, 3);press(Key::LetterA); }
        else {
            repeat(Key::Up, 4);repeat(Key::Right, kExpressionCapacity);
            if (mutation == 2) { press(Key::Math);press(Key::Digit3); }
            else { press(Key::Second);press(Key::Vars);press(Key::Digit1); }
        }
        render();check_blank_status();
    }

    begin("X-2");solve();remember_status();
    repeat(Key::Up, 3);press(Key::X);render();
    check(same_status(), "reselecting the existing variable does not invalidate its result");
    press(Key::Up);press(Key::Second);press(Key::Vars);press(Key::Clear);render();
    check(same_status(), "opening and canceling DISTR preserves a still-valid result");
    char full[kExpressionCapacity]{};std::memset(full, '0', sizeof(full) - 1);
    begin(full);solve();remember_status();
    repeat(Key::Up, 4);press(Key::Second);press(Key::Vars);press(Key::Digit1);render();
    check(same_status(), "rejected full-capacity template insertion does not invalidate an unchanged equation");
}
}  // namespace

int main(int argc, char** argv) {
    if (argc > 1) output_directory = argv[1];
    correctness();ordinary_and_scaled_roots();failure_and_recovery();stale_status();
    std::printf("Independent Solver review: %d checks, %d failures (%s)\n", checks, failures,
                sizeof(CalcReal) == sizeof(float) ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
