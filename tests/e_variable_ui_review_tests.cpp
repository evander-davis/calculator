#include "calc/calculator.hpp"
#include "calc/number_format.hpp"
#include "calc/statistics.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <utility>

// Independent E-variable UI review. All input uses calculator key events;
// public storage callbacks observe drafts, variables and history.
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
std::uint32_t now = 0;

void check(bool condition, const char* message) {
    ++checks;
    if (!condition && ++failures <= 50) std::printf("FAIL [%s]: %s\n", section, message);
}
bool read_record(void*, const char* key, void* output, std::size_t size) {
    if (!record_present || std::strcmp(key, "session-v1") != 0 || size != sizeof(record)) return false;
    std::memcpy(output, record, size);
    return true;
}
bool write_record(void*, const char* key, const void* input, std::size_t size) {
    if (std::strcmp(key, "session-v1") != 0 || size != sizeof(record)) return false;
    std::memcpy(record, input, size);
    record_present = true;
    return true;
}
std::uint32_t clock_millis(void*) { return now; }
Platform platform{{display.pixels, kLcdWidth, kLcdHeight}, {nullptr, read_record, write_record},
                  {nullptr, clock_millis}, {}};
void press(Key key) { calc_key_down(key); calc_key_up(key); }
void repeat(Key key, int count) { for (int i = 0; i < count; ++i) press(key); }
void fresh() {
    record_present = false;
    now = 0;
    std::fill(std::begin(display.before), std::end(display.before), Color(0x5aa5));
    std::fill(std::begin(display.after), std::end(display.after), Color(0x5aa5));
    calc_init(platform);
}
void render() {
    calc_render();
    const auto intact = [](Color pixel) { return pixel == Color(0x5aa5); };
    check(std::all_of(std::begin(display.before), std::end(display.before), intact) &&
          std::all_of(std::begin(display.after), std::end(display.after), intact),
          "E-variable rendering preserves both framebuffer guards");
    check(!calc_needs_render(), "rendering consumes the dirty state");
}
void save() {
    const PersistenceStatus status = calc_save_state();
    check(status == PersistenceStatus::Saved || status == PersistenceStatus::Unchanged,
          "E-variable state remains serializable");
}
void restore() {
    calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::Restored, "the public session restores successfully");
}
void save_frame(const char* name) {
    if (!output_directory) return;
    char path[512]{};
    std::snprintf(path, sizeof(path), "%s/%s.ppm", output_directory, name);
    std::FILE* file = std::fopen(path, "wb");
    check(file != nullptr, "E-variable screenshot opens");
    if (!file) return;
    std::fprintf(file, "P6\n320 240\n255\n");
    for (Color pixel : display.pixels) {
        const unsigned char rgb[] = {static_cast<unsigned char>(((pixel >> 11) & 31) * 255 / 31),
                                    static_cast<unsigned char>(((pixel >> 5) & 63) * 255 / 63),
                                    static_cast<unsigned char>((pixel & 31) * 255 / 31)};
        std::fwrite(rgb, 1, sizeof(rgb), file);
    }
    check(std::fclose(file) == 0, "E-variable screenshot completes");
}

constexpr std::size_t kAnsOffset = 24 + 26 * (1 + 2 * sizeof(CalcReal));
constexpr std::size_t kHomeOffset = kAnsOffset + 2 * sizeof(CalcReal) + 4 + 3;
constexpr std::size_t kHistoryOffset = kHomeOffset + 97 + 1;
constexpr std::size_t kYOffset = kHistoryOffset + 8 * 161 + 2;
std::size_t payload_end() {
    std::uint32_t size = 0;
    for (int i = 0; i < 4; ++i) size |= std::uint32_t(record[16 + i]) << (8 * i);
    return 24 + size;
}
struct Draft { char text[kExpressionCapacity]; int cursor; };
Draft draft(Screen editor) {
    save();
    const std::size_t solver = payload_end() - (97 + 1 + 3 * (kNumberBufferCapacity + 1) + 1);
    const std::size_t offset = editor == Screen::Home ? kHomeOffset : editor == Screen::YEquals ? kYOffset :
                               editor == Screen::Solver ? solver : solver - 97;
    Draft result{};
    check(offset + kExpressionCapacity < sizeof(record), "serialized editor fits the public record");
    if (offset + kExpressionCapacity >= sizeof(record)) return result;
    const unsigned length = record[offset];
    check(length < kExpressionCapacity, "serialized draft length is bounded");
    for (unsigned i = 0; i < length && i < sizeof(result.text) - 1; ++i) {
        const char c = char(record[offset + 1 + i]);
        result.text[i] = c == '\x1c' ? '(' : c == '\x1d' ? ')' : c;
    }
    result.cursor = record[offset + kExpressionCapacity];
    return result;
}
bool same_draft(const Draft& a, const Draft& b) {
    return a.cursor == b.cursor && std::strcmp(a.text, b.text) == 0;
}
CalcReal answer() {
    save();
    std::uint64_t bits = 0;
    for (std::size_t i = 0; i < sizeof(CalcReal); ++i) bits |= std::uint64_t(record[kAnsOffset + i]) << (8 * i);
    CalcReal value{};
    if constexpr (sizeof(CalcReal) == sizeof(float)) {
        const std::uint32_t narrow = std::uint32_t(bits);
        std::memcpy(&value, &narrow, sizeof(value));
    } else std::memcpy(&value, &bits, sizeof(value));
    return value;
}
bool near(CalcReal actual, double expected) {
    const double tolerance = sizeof(CalcReal) == sizeof(float) ? 2e-5 : 2e-9;
    return std::isfinite(actual) && std::fabs(double(actual) - expected) <= tolerance;
}
void open_editor(Screen editor) {
    if (editor == Screen::YEquals) press(Key::YEquals);
    else if (editor == Screen::Statistics) press(Key::Stat);
    else if (editor == Screen::Solver) { press(Key::Math); press(Key::Alpha); press(Key::Program); }
    check(calc_screen() == editor, "physical keys reach the requested editor");
}
void open_catalog() {
    press(Key::Second); press(Key::Digit0);
    check(calc_screen() == Screen::MathMenu, "physical Second + 0 opens Catalog");
}
void type(const char* text) {
    for (const char* p = text; *p; ++p) {
        if (*p >= '0' && *p <= '9') press(static_cast<Key>(int(Key::Digit0) + *p - '0'));
        else if (*p >= 'A' && *p <= 'Z') press(static_cast<Key>(int(Key::LetterA) + *p - 'A'));
        else if (*p == 'e') press(Key::ConstE);
        else if (*p == 'i') press(Key::Imaginary);
        else if (*p == '^') press(Key::Power);
        else if (*p == '.') press(Key::Dot);
        else if (*p == '+') press(Key::Add);
        else if (*p == '-') press(Key::Subtract);
        else if (*p == '*') press(Key::Multiply);
        else if (*p == '/') press(Key::Divide);
        else if (*p == ',') press(Key::Comma);
        else if (*p == '(') press(Key::LParen);
        else if (*p == ')') press(Key::RParen);
        else if (*p == '=') press(Key::Equal);
        else check(false, "expression fixture uses supported calculator keys");
    }
}
const Key physical_letters[] = {
    Key::Math, Key::Apps, Key::Program, Key::Power, Key::Sin, Key::Cos, Key::Tan,
    Key::FracDecimal, Key::Square, Key::Comma, Key::LParen, Key::RParen, Key::Divide,
    Key::Log, Key::Digit7, Key::Digit8, Key::Digit9, Key::Multiply, Key::Ln,
    Key::Digit4, Key::Digit5, Key::Digit6, Key::Subtract, Key::Store, Key::Digit1, Key::Digit2,
};
void query(const char* text, bool physical = false) {
    for (const char* p = text; *p; ++p) {
        const char c = char(std::toupper(static_cast<unsigned char>(*p)));
        if (c >= 'A' && c <= 'Z')
            press(physical ? physical_letters[c - 'A'] : static_cast<Key>(int(Key::LetterA) + c - 'A'));
        else if (c >= '1' && c <= '9') { press(Key::Second); press(static_cast<Key>(int(Key::Digit0) + c - '0')); }
        else check(false, "query fixture uses supported search characters");
    }
}

CalcReal saved_number(std::size_t offset) {
    std::uint64_t bits = 0;
    for (std::size_t i = 0; i < sizeof(CalcReal); ++i) bits |= std::uint64_t(record[offset + i]) << (8 * i);
    CalcReal value{};
    if constexpr (sizeof(CalcReal) == sizeof(float)) {
        const std::uint32_t narrow = std::uint32_t(bits);
        std::memcpy(&value, &narrow, sizeof(value));
    } else std::memcpy(&value, &bits, sizeof(value));
    return value;
}
bool complex_answer(double real, double imag) {
    save();
    return near(saved_number(kAnsOffset), real) && near(saved_number(kAnsOffset + sizeof(CalcReal)), imag);
}
bool stored_variable(char name, double real, double imag) {
    save();
    const std::size_t offset = 24 + std::size_t(name - 'A') * (1 + 2 * sizeof(CalcReal));
    return record[offset] == 1 && near(saved_number(offset + 1), real) &&
           near(saved_number(offset + 1 + sizeof(CalcReal)), imag);
}
void store_value(const char* text, char name, bool physical = false) {
    type(text); press(Key::Store);
    if (physical) { press(Key::Alpha); press(physical_letters[name - 'A']); }
    else press(static_cast<Key>(int(Key::LetterA) + name - 'A'));
    press(Key::Enter);
}
bool history_source(int index, const char* expected) {
    save();
    const std::size_t offset = kHistoryOffset + std::size_t(index) * 161;
    const std::size_t length = std::strlen(expected);
    return record[offset] == length && std::memcmp(record + offset + 1, expected, length) == 0;
}
bool history_error(const char* expected) {
    save();
    const std::size_t length = std::strlen(expected);
    return record[kHistoryOffset + 160] == 1 && record[kHistoryOffset + 96] == length &&
           std::memcmp(record + kHistoryOffset + 97, expected, length) == 0;
}
void type_number(const char* text) {
    for (const char* p = text; *p; ++p) {
        if (*p >= '0' && *p <= '9') press(static_cast<Key>(int(Key::Digit0) + *p - '0'));
        else if (*p == 'E') press(Key::ConstE);
        else if (*p == '-') press(Key::Subtract);
        else if (*p == '+') press(Key::Add);
        else if (*p == '.') press(Key::Dot);
        else check(false, "numeric-field fixture uses physical numeric keys");
    }
}

void all_variable_roundtrips() {
    section = "all 26 real and complex variables";
    for (bool complex : {false, true}) {
        fresh();
        for (int index = 0; index < 26; ++index) {
            char value[16]{};
            std::snprintf(value, sizeof(value), complex ? "%d+2i" : "%d", index + 1);
            store_value(value, char('A' + index), complex);
            check(calc_debug_home_expression()[0] == '\0' && stored_variable(char('A' + index), index + 1, complex ? 2 : 0),
                  "each semantic or physical-alpha store updates its own variable slot");
        }
        for (int index = 0; index < 26; ++index) {
            press(static_cast<Key>(int(Key::LetterA) + index)); press(Key::Enter);
            check(calc_debug_home_expression()[0] == '\0' && complex_answer(index + 1, complex ? 2 : 0),
                  "every semantic letter recalls its stored real/complex value");
            press(Key::Alpha); press(physical_letters[index]); press(Key::Enter);
            check(calc_debug_home_expression()[0] == '\0' && complex_answer(index + 1, complex ? 2 : 0),
                  "every physical alpha letter recalls the same value");
        }
        save(); restore(); press(Key::LetterE); press(Key::Enter);
        check(complex_answer(5, complex ? 2 : 0) && stored_variable('E', 5, complex ? 2 : 0),
              "E survives restart as an ordinary stored variable");
        press(Key::ConstE); press(Key::Enter);
        check(complex_answer(std::exp(1.0), 0) && stored_variable('E', 5, complex ? 2 : 0),
              "ConstE remains a real constant and leaves stored E unchanged");
        press(Key::Imaginary); press(Key::Enter);
        check(complex_answer(0, 1), "the existing i/I distinction remains intact");
    }
}

void glyphs_history_and_unset_recovery() {
    section = "visible E/e, history and unset-variable recovery";
    fresh(); press(Key::LetterE); render();
    std::memcpy(reference, display.pixels, sizeof(reference));
    fresh(); press(Key::ConstE); render(); save_frame("e-constant-large");
    int changed = 0;
    for (int i = 0; i < kLcdWidth * kLcdHeight; ++i) changed += reference[i] != display.pixels[i];
    check(changed >= 4 && std::strcmp(calc_debug_home_expression(), "e") == 0,
          "Euler's large expression glyph is visibly distinct from the uppercase variable");
    fresh(); press(Key::X); press(Key::Power); press(Key::LetterE); render();
    std::memcpy(reference, display.pixels, sizeof(reference));
    fresh(); press(Key::X); press(Key::Power); press(Key::ConstE); render(); save_frame("e-constant-small-exponent");
    changed = 0;
    for (int i = 0; i < kLcdWidth * kLcdHeight; ++i) changed += reference[i] != display.pixels[i];
    check(changed >= 4, "Euler's small exponent glyph is visibly distinct from uppercase E");

    fresh(); type("7"); press(Key::Enter); press(Key::LetterE);
    const Draft missing = draft(Screen::Home);
    press(Key::Enter); render(); save_frame("e-unset-recoverable-error");
    check(same_draft(missing, draft(Screen::Home)) && history_error("UNKNOWN") && answer() == 7,
          "an unset E reports UNKNOWN and preserves the draft and previous Ans");
    press(Key::Delete); press(Key::ConstE); press(Key::Enter);
    check(complex_answer(std::exp(1.0), 0), "replacing unset E with ConstE repairs the expression in place");

    fresh(); store_value("5", 'E');
    press(Key::LetterE); press(Key::Enter); press(Key::ConstE); press(Key::Enter);
    check(history_source(0, "e") && history_source(1, "E"), "history preserves uppercase-variable and lowercase-constant source spelling");
    type("E+e"); press(Key::Left);
    const Draft pending = draft(Screen::Home);
    render(); save_frame("e-variable-constant-history"); save(); restore();
    check(same_draft(pending, draft(Screen::Home)) && history_source(0, "e") && history_source(1, "E") &&
          stored_variable('E', 5, 0), "restart preserves both case-sensitive history and the middle draft cursor");
    press(Key::Enter);
    check(complex_answer(5 + std::exp(1.0), 0), "the restored mixed E/e draft retains both meanings");
    open_catalog(); query("e"); press(Key::Down); render(); save_frame("e-catalog-constant-and-labels");
    press(Key::Enter);
    check(std::strcmp(calc_debug_home_expression(), "e") == 0, "Catalog e inserts the lowercase constant");
    press(Key::Enter); check(complex_answer(std::exp(1.0), 0), "Catalog Euler entry does not read stored E");
}

void raw_grammar_and_editor_persistence() {
    section = "unchanged raw numeric grammar and four-editor drafts";
    fresh(); store_value("5", 'E');
    for (const auto& item : {std::pair<const char*, double>{"2E+1", 20}, {"2e3", 2000},
                            {"2*E+1", 11}, {"2*e*3", 6 * std::exp(1.0)},
                            {"1E-2", .01}, {"1e-2", .01}}) {
        type(item.first);
        check(std::strcmp(calc_debug_home_expression(), item.first) == 0,
              "letter/constant keys preserve the raw expression grammar without inserting multiplication");
        press(Key::Enter);
        check(calc_debug_home_expression()[0] == '\0' && near(answer(), item.second),
              "scientific literals and explicitly multiplied E/e expressions retain their intended values");
    }
    for (Screen editor : {Screen::Home, Screen::YEquals, Screen::Statistics, Screen::Solver}) {
        fresh(); store_value("5", 'E');
        if (editor != Screen::Home) type("98");
        open_editor(editor); type("E+e+");
        const Draft unfinished = draft(editor);
        open_catalog(); query("sqrt"); save(); restore();
        check(calc_screen() == editor && same_draft(unfinished, draft(editor)) && stored_variable('E', 5, 0),
              "an incomplete mixed-case expression restores unchanged to each editor");
        press(Key::Digit1); render();
        if (editor == Screen::Home) save_frame("e-restored-pending-expression");
        if (editor == Screen::Home) {
            press(Key::Enter); check(near(answer(), 6 + std::exp(1.0)), "restored Home E/e expression evaluates");
        } else if (editor == Screen::Statistics) {
            press(Key::Enter);
            check(calc_debug_list(0)->count == 1 && near(calc_debug_list(0)->values[0], 6 + std::exp(1.0)),
                  "restored Statistics E/e expression commits one correct value");
        }
        if (editor != Screen::Home) check(std::strcmp(calc_debug_home_expression(), "98") == 0,
                                        "non-Home E edits preserve the independent Home draft");

        fresh(); open_editor(editor); repeat(Key::Digit1, kExpressionCapacity - 2); press(Key::LetterE);
        const Draft full = draft(editor);
        check(std::strlen(full.text) == kExpressionCapacity - 1 && full.text[kExpressionCapacity - 2] == 'E',
              "E still occupies exactly one source character at the capacity boundary");
        press(Key::ConstE); press(Key::LetterE);
        check(same_draft(full, draft(editor)), "a full draft rejects further E/e keys without partial insertion");
        save(); restore();
        check(calc_screen() == editor && same_draft(full, draft(editor)), "a full raw E draft survives restart exactly");
    }
}

void fill_calculus(Key choice, const char* body, const char* variable,
                   const char* first, const char* second = nullptr) {
    press(Key::Math); press(choice);
    type(body); press(Key::Right); type(variable); press(Key::Right); type(first);
    if (second) { press(Key::Right); type(second); }
}
void scoped_calculus_and_graph() {
    section = "scoped numerical E and compiled graph parameters";
    fresh(); store_value("5", 'E');
    fill_calculus(Key::Digit8, "E*E", "E", "2"); press(Key::Comma); type(".01"); press(Key::Enter);
    check(std::fabs(double(answer()) - 4) < (sizeof(CalcReal) == sizeof(float) ? 1e-3 : 1e-8) && stored_variable('E', 5, 0),
          "nDeriv scopes E at its sampling point and preserves the stored variable");
    fill_calculus(Key::Digit9, "E", "E", "0", "1"); press(Key::Enter);
    check(near(answer(), .5) && stored_variable('E', 5, 0), "fnInt samples uppercase E instead of Euler and restores its scope");
    fill_calculus(Key::Digit0, "E", "E", "1", "3"); press(Key::Enter);
    check(answer() == 6 && stored_variable('E', 5, 0), "sum binds its uppercase E variable");
    fill_calculus(Key::Digit6, "(E-2)*(E-2)", "E", "-5", "5"); press(Key::Enter);
    check(std::fabs(double(answer()) - 2) <= 1.1e-5 && stored_variable('E', 5, 0),
          "fMin samples the intended E parabola and leaves the stored parameter unchanged");
    fill_calculus(Key::Digit9, "e", "E", "0", "1"); press(Key::Enter);
    check(near(answer(), std::exp(1.0)), "a lowercase e body remains constant under an uppercase E sampling scope");

    fresh(); store_value("5", 'E'); press(Key::YEquals); press(Key::LetterE); press(Key::Down); press(Key::ConstE);
    press(Key::Graph); render(); save_frame("e-variable-versus-euler-graph");
    int red = 0, blue = 0;
    for (int y = 72; y <= 74; ++y) for (int x = 0; x < kLcdWidth; ++x) red += display.pixels[y * kLcdWidth + x] == Color(0xf800);
    for (int y = 97; y <= 99; ++y) for (int x = 0; x < kLcdWidth; ++x) blue += display.pixels[y * kLcdWidth + x] == Color(0x001f);
    check(red > 250 && blue > 250, "Y1=E and Y2=e render distinct variable and Euler heights through the compiled graph path");
    press(Key::Home); store_value("7", 'E'); press(Key::Graph); render();
    red = 0;
    for (int y = 50; y <= 52; ++y) for (int x = 0; x < kLcdWidth; ++x) red += display.pixels[y * kLcdWidth + x] == Color(0xf800);
    check(red > 250 && calc_debug_last_graph_evaluations() > 0, "a stored E change invalidates the graph parameter cache and updates its height");
    render(); check(calc_debug_last_graph_evaluations() == 0, "an unchanged E graph still reuses cached samples");
}

void numeric_fields_and_solver() {
    section = "numeric exponent fields and Solver E";
    fresh(); press(Key::Window); repeat(Key::Up, 7);
    const char* bounds[] = {"-1E1", "1E1", "-2E0", "2E0"};
    for (int row = 0; row < 4; ++row) {
        press(Key::Clear); type_number(bounds[row]); press(Key::Enter);
        if (row != 3) press(Key::Down);
    }
    save();
    constexpr std::size_t window = kYOffset + 10 * 97 + 1;
    check(saved_number(window) == -10 && saved_number(window + sizeof(CalcReal)) == 10 &&
          saved_number(window + 2 * sizeof(CalcReal)) == -2 && saved_number(window + 3 * sizeof(CalcReal)) == 2,
          "numeric-field ConstE still enters a scientific exponent in all Window bounds");
    render(); save_frame("e-window-scientific-fields"); save(); restore();
    check(calc_screen() == Screen::Window, "the scientific Window draft restores normally");

    fresh(); open_editor(Screen::Solver); type("E-5"); press(Key::Down); press(Key::LetterE); press(Key::Down);
    const char* values[] = {"-1E1", "1E1", "1E0"};
    for (int row = 0; row < 3; ++row) {
        repeat(Key::Delete, kNumberBufferCapacity); type_number(values[row]);
        if (row != 2) press(Key::Down);
    }
    save();
    const std::size_t solver = payload_end() - (97 + 1 + 3 * (kNumberBufferCapacity + 1) + 1);
    for (int row = 0; row < 3; ++row) {
        const std::size_t field = solver + 98 + std::size_t(row) * (kNumberBufferCapacity + 1);
        check(record[field] == std::strlen(values[row]) && std::memcmp(record + field + 1, values[row], std::strlen(values[row])) == 0,
              "Solver numeric-field ConstE preserves the uppercase exponent spelling");
    }
    render(); save_frame("e-solver-scientific-pending"); save(); restore(); press(Key::Enter);
    check(near(answer(), 5) && stored_variable('E', 5, 0), "restored Solver E-5 with scientific bounds solves and stores E=5");
    render(); save_frame("e-solver-result");
    press(Key::Home); press(Key::LetterE); press(Key::Enter);
    check(answer() == 5, "the solved E is readable through its ordinary variable key");
}
}  // namespace

int main(int argc, char** argv) {
    if (argc > 1) output_directory = argv[1];
    all_variable_roundtrips();
    glyphs_history_and_unset_recovery();
    raw_grammar_and_editor_persistence();
    scoped_calculus_and_graph();
    numeric_fields_and_solver();
    std::printf("Independent E-variable UI review: %d checks, %d failures (%s)\n", checks, failures,
                sizeof(CalcReal) == sizeof(float) ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
