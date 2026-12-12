#include "calc/calculator.hpp"
#include "calc/number_format.hpp"
#include "calc/statistics.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>

// Independent hyperbolic UI review. All input uses calculator key events; the
// public storage callback observes drafts without private menu state/setters.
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
          "Hyperbolic rendering preserves both framebuffer guards");
    check(!calc_needs_render(), "rendering consumes the dirty state");
}
void save() {
    const PersistenceStatus status = calc_save_state();
    check(status == PersistenceStatus::Saved || status == PersistenceStatus::Unchanged,
          "Catalog and its underlying draft remain serializable");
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
    check(file != nullptr, "Hyperbolic screenshot opens");
    if (!file) return;
    std::fprintf(file, "P6\n320 240\n255\n");
    for (Color pixel : display.pixels) {
        const unsigned char rgb[] = {static_cast<unsigned char>(((pixel >> 11) & 31) * 255 / 31),
                                    static_cast<unsigned char>(((pixel >> 5) & 63) * 255 / 63),
                                    static_cast<unsigned char>((pixel & 31) * 255 / 31)};
        std::fwrite(rgb, 1, sizeof(rgb), file);
    }
    check(std::fclose(file) == 0, "Hyperbolic screenshot completes");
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

// Independent approved spelling/order and ordinary-value fixtures. The
// numerical review covers the broader oracle and difficult endpoint corpus.
struct Entry {
    const char* name;
    const char* argument;
    double expected;
    int catalog_row;
};
constexpr Entry entries[] = {
    {"acosh", "2", 1.3169578969248167, 2},
    {"asinh", "1", .8813735870195430, 7},
    {"atanh", ".5", .5493061443340548, 9},
    {"cosh", "1", 1.5430806348152438, 16},
    {"sinh", "1", 1.1752011936438014, 60},
    {"tanh", "1", .7615941559557649, 64},
};
const Entry& named(const char* name) {
    for (const Entry& entry : entries) if (std::strcmp(entry.name, name) == 0) return entry;
    check(false, "fixture names one of the six approved hyperbolic functions");
    return entries[0];
}
void select(const Entry& entry, bool physical = false, bool insert = true) {
    open_catalog(); query(entry.name, physical);
    // Each forward name is also a substring of its inverse, which sorts first.
    if (entry.name[0] != 'a') press(Key::Down);
    if (insert) press(Key::Enter);
}
void empty_template(const Entry& entry, char* output, std::size_t size) {
    std::snprintf(output, size, "%s()", entry.name);
}
bool latest_error(const char* text) {
    save();
    const std::size_t length = std::strlen(text);
    return record[kHistoryOffset + 160] == 1 && record[kHistoryOffset + 96] == length &&
           std::memcmp(record + kHistoryOffset + 97, text, length) == 0;
}
bool history_source(const char* source) {
    save();
    const std::size_t length = std::strlen(source);
    return record[kHistoryOffset] == length &&
           std::memcmp(record + kHistoryOffset + 1, source, length) == 0;
}
bool line_contains(int y, const char* text, Color color) {
    // Compare the actual rendered help with public glyph rendering. This checks
    // the visible text and clipping, without reaching into private menu state.
    std::fill(std::begin(reference), std::end(reference), Color(0xffff));
    Display expected{reference, kLcdWidth, kLcdHeight};
    draw_text(expected, 0, 0, text, color, Color(0xffff));
    const int width = int(std::strlen(text)) * 8;
    for (int x = 0; x + width <= kLcdWidth; ++x) {
        bool same = true;
        for (int row = 0; row < 10 && same; ++row)
            same = std::memcmp(display.pixels + (y + row) * kLcdWidth + x,
                               reference + row * kLcdWidth, std::size_t(width) * sizeof(Color)) == 0;
        if (same) return true;
    }
    return false;
}
void blinking_cursor() {
    render();
    std::memcpy(reference, display.pixels, sizeof(reference));
    now += 500; calc_tick(); render();
    check(std::memcmp(reference, display.pixels, sizeof(reference)) != 0,
          "the current hyperbolic argument has a visible blinking insertion point");
}
void set_degrees(bool degrees) {
    press(Key::Mode); press(Key::Up); press(degrees ? Key::Right : Key::Left); press(Key::Home);
    check(calc_debug_angle_degrees() == degrees, "physical MODE controls select the intended angle mode");
}

void catalog_and_atomic_editing() {
    section = "six Catalog entries, visible help and atomic editing";
    for (const Entry& entry : entries) {
        char expected[32]{};
        empty_template(entry, expected, sizeof(expected));
        fresh(); open_catalog(); repeat(Key::Down, entry.catalog_row); press(Key::Enter);
        check(std::strcmp(calc_debug_home_expression(), expected) == 0 &&
              calc_debug_home_cursor() == int(std::strlen(entry.name)) + 1,
              "each new entry occupies its approved alphabetic Catalog position and opens one argument");

        fresh(); type("42"); press(Key::Left);
        const Draft original = draft(Screen::Home);
        select(entry, true, false); render();
        char signature[40]{};
        std::snprintf(signature, sizeof(signature), "%s(value)", entry.name);
        check(line_contains(194, signature, Color(0x001f)), "Catalog visibly renders the complete unary signature");
        check(line_contains(206, std::strcmp(entry.name, "asinh") == 0 ? "real" : "Real", Color(0x0000)) &&
              line_contains(206, "RAD", Color(0x0000)) && line_contains(206, "DEG", Color(0x0000)),
              "all six help lines identify real arguments and angle-mode invariance without clipping");
        if (std::strcmp(entry.name, "acosh") == 0)
            check(line_contains(206, ">= 1", Color(0x0000)), "inverse cosine help displays its inclusive lower domain boundary");
        if (std::strcmp(entry.name, "atanh") == 0)
            check(line_contains(206, "-1 < value < 1", Color(0x0000)), "inverse tangent help displays both strict domain boundaries");
        char frame[64]{};
        std::snprintf(frame, sizeof(frame), "catalog-%s-help", entry.name); save_frame(frame);
        press(Key::Clear);
        check(same_draft(original, draft(Screen::Home)), "canceling hyperbolic help preserves the source and middle cursor");
        select(entry, true);
        char inserted[40]{};
        std::snprintf(inserted, sizeof(inserted), "4%s()2", entry.name);
        const Draft empty = draft(Screen::Home);
        check(std::strcmp(empty.text, inserted) == 0 && empty.cursor == int(std::strlen(entry.name)) + 2,
              "physical automatic-letter search inserts the selected forward or inverse template at the original cursor");
        press(Key::Left);
        check(calc_debug_home_cursor() == 1, "Left crosses the entire hyperbolic prefix in one step");
        press(Key::Right);
        check(same_draft(empty, draft(Screen::Home)), "Right returns from the prefix edge to its empty argument");
        press(Key::Delete);
        check(same_draft(original, draft(Screen::Home)), "Delete removes the entire empty function and its automatic close, including inverse a");
    }

    for (const char* filter : {"SIN", "COS", "TAN"}) {
        const char* names[4] = {nullptr, nullptr, nullptr, nullptr};
        if (*filter == 'S') { names[0] = "asin()"; names[1] = "asinh()"; names[2] = "sin()"; names[3] = "sinh()"; }
        if (*filter == 'C') { names[0] = "acos()"; names[1] = "acosh()"; names[2] = "cos()"; names[3] = "cosh()"; }
        if (*filter == 'T') { names[0] = "atan()"; names[1] = "atanh()"; names[2] = "tan()"; names[3] = "tanh()"; }
        for (int index = 0; index < 4; ++index) {
            fresh(); open_catalog(); query(filter, true); repeat(Key::Down, index); press(Key::Enter);
            check(std::strcmp(calc_debug_home_expression(), names[index]) == 0,
                  "the shared trig substring preserves alphabetic circular/inverse/hyperbolic ordering");
        }
        fresh(); open_catalog(); query(filter); press(Key::Up); press(Key::Enter);
        check(std::strcmp(calc_debug_home_expression(), names[3]) == 0, "filtered Up wraps to the forward hyperbolic entry");
    }

    const Key trig[] = {Key::Sin, Key::Cos, Key::Tan};
    const char* forward[] = {"sin()", "cos()", "tan()"};
    const char* inverse[] = {"asin()", "acos()", "atan()"};
    for (int i = 0; i < 3; ++i) {
        fresh(); press(trig[i]);
        check(std::strcmp(calc_debug_home_expression(), forward[i]) == 0,
              "the unchanged physical trig key still inserts its circular function");
        fresh(); press(Key::Second); press(trig[i]);
        check(std::strcmp(calc_debug_home_expression(), inverse[i]) == 0,
              "Second plus the unchanged trig key still inserts its circular inverse");
        press(Key::Delete);
        check(calc_debug_home_expression()[0] == '\0' && calc_debug_home_cursor() == 0,
              "Delete removes the whole empty physical inverse-trig template without leaving an a");
    }
}

void nested_cursor_contexts() {
    section = "nested, fraction and exponent prefix navigation";
    for (int context = 0; context < 3; ++context) {
        for (const Entry& entry : entries) {
            fresh();
            if (context == 0) press(Key::Sin);
            if (context == 1) press(Key::Fraction);
            if (context == 2) { press(Key::Digit2); press(Key::Power); }
            const Draft outer = draft(Screen::Home);
            select(entry);
            const Draft empty = draft(Screen::Home);
            press(Key::Left);
            check(calc_debug_home_cursor() == outer.cursor, "Left crosses a nested hyperbolic prefix at either glyph size");
            press(Key::Right);
            check(same_draft(empty, draft(Screen::Home)), "nested Right returns to the empty hyperbolic argument");
            blinking_cursor();
            press(Key::Delete);
            check(same_draft(outer, draft(Screen::Home)), "nested atomic Delete restores its enclosing function, fraction or exponent");
            select(entry); type(entry.argument);
            const Draft filled = draft(Screen::Home);
            press(Key::Left); press(Key::Right);
            check(same_draft(filled, draft(Screen::Home)), "navigation within a filled nested argument round-trips exactly");
            render();
            if (std::strcmp(entry.name, "asinh") == 0) {
                const char* frames[] = {"asinh-nested-cursor", "asinh-fraction-cursor", "asinh-exponent-cursor"};
                save_frame(frames[context]);
            }
        }
    }
}

void four_editor_restart_and_capacity() {
    section = "four editors, incomplete drafts and transactional capacity";
    for (Screen editor : {Screen::Home, Screen::YEquals, Screen::Statistics, Screen::Solver}) {
        for (const Entry& entry : entries) {
            fresh(); type("17"); press(Key::Enter);
            if (editor != Screen::Home) type("98");
            open_editor(editor); select(entry); type(entry.argument); press(Key::Add);
            const Draft incomplete = draft(editor);
            char expected[48]{};
            std::snprintf(expected, sizeof(expected), "%s(%s+)", entry.name, entry.argument);
            check(std::strcmp(incomplete.text, expected) == 0,
                  "each editor retains an unfinished one-argument hyperbolic expression");
            open_catalog(); query("TANH"); save(); restore();
            check(calc_screen() == editor && same_draft(incomplete, draft(editor)) && answer() == 17,
                  "restart from transient Catalog restores the incomplete editor, insertion point and Ans");
            type("0");
            const Draft complete = draft(editor);
            render();
            if (editor == Screen::Statistics && std::strcmp(entry.name, "acosh") == 0) save_frame("acosh-statistics-restored-draft");
            if (editor == Screen::Home) {
                press(Key::Enter);
                check(calc_debug_home_expression()[0] == '\0' && near(answer(), entry.expected),
                      "each restored Home template evaluates its nonzero ordinary fixture");
            } else if (editor == Screen::Statistics) {
                press(Key::Enter);
                check(calc_debug_list(0)->count == 1 && near(calc_debug_list(0)->values[0], entry.expected) && answer() == 17,
                      "each restored Statistics template commits one value without changing Home Ans");
            } else {
                press(Key::Home); open_editor(editor);
                check(same_draft(complete, draft(editor)) && answer() == 17,
                      "Y= and Solver retain the completed hyperbolic draft through screen round trips");
            }
            if (editor != Screen::Home)
                check(std::strcmp(calc_debug_home_expression(), "98") == 0, "hyperbolic edits preserve the independent Home draft");

            for (int over : {0, 1}) {
                fresh(); open_editor(editor);
                const int template_size = int(std::strlen(entry.name)) + 2;
                const int length = kExpressionCapacity - 1 - template_size + over;
                repeat(Key::Digit1, length); repeat(Key::Left, length - length / 2);
                const Draft original = draft(editor);
                select(entry);
                if (over) {
                    check(calc_screen() == Screen::MathMenu && same_draft(original, draft(editor)),
                          "one byte short rejects the entire hyperbolic template and leaves its editor/cursor intact");
                    render();
                    check(line_contains(206, "Expression full; CLEAR to edit", Color(0xf800)),
                          "capacity failure is visibly explained in Catalog");
                    if (editor == Screen::Home && std::strcmp(entry.name, "asinh") == 0) save_frame("asinh-full-expression-rejection");
                    press(Key::Enter); press(Key::Clear);
                    check(calc_screen() == editor && same_draft(original, draft(editor)),
                          "retry then Clear safely cancels capacity failure without changing the draft");
                } else {
                    char inserted[kExpressionCapacity]{};
                    std::memcpy(inserted, original.text, std::size_t(original.cursor));
                    std::strcat(inserted, entry.name); std::strcat(inserted, "()");
                    std::strcat(inserted, original.text + original.cursor);
                    const Draft full = draft(editor);
                    check(calc_screen() == editor && std::strcmp(full.text, inserted) == 0 &&
                          full.cursor == original.cursor + template_size - 1,
                          "an exactly fitting six/seven-byte template inserts atomically at a middle cursor");
                    save(); restore();
                    check(calc_screen() == editor && same_draft(full, draft(editor)),
                          "the full-capacity source and empty hyperbolic argument survive restart");
                    press(Key::Delete);
                    check(same_draft(original, draft(editor)), "deleting a full-capacity empty template restores its exact source and cursor");
                }
                render();
            }
        }
    }
}

void values_modes_and_recovery() {
    section = "ordinary values, angle invariance, domain and complex recovery";
    for (const Entry& entry : entries) {
        CalcReal radians{};
        for (bool degrees : {false, true}) {
            fresh(); set_degrees(degrees); select(entry, true); type(entry.argument); press(Key::Enter);
            check(calc_debug_home_expression()[0] == '\0' && near(answer(), entry.expected),
                  "the nonzero hyperbolic value is correct in either angle mode");
            if (!degrees) radians = answer();
            else check(answer() == radians, "RAD/DEG does not change any hyperbolic result bits");
            char source[48]{};
            std::snprintf(source, sizeof(source), "%s(%s)", entry.name, entry.argument);
            check(history_source(source), "history retains the selected canonical hyperbolic spelling");
        }
        fresh(); type("17"); press(Key::Enter); select(entry); type(entry.argument); type("+.0000000000001i");
        const Draft complex = draft(Screen::Home);
        press(Key::Enter);
        check(same_draft(complex, draft(Screen::Home)) && answer() == 17 && latest_error("DOMAIN"),
              "every hyperbolic function rejects even a tiny nonzero imaginary part without losing the draft or Ans");
        press(Key::Delete); type("*0"); press(Key::Enter);
        check(calc_debug_home_expression()[0] == '\0' && near(answer(), entry.expected),
              "replacing imaginary i with multiplication by zero repairs the existing argument in place");
    }

    struct Invalid { const char* name; const char* input; const char* repair; double expected; };
    for (const Invalid item : {Invalid{"acosh", "0", "2", 1.3169578969248167},
                               {"atanh", "1", ".5", .5493061443340548},
                               {"atanh", "-1", "-.5", -.5493061443340548}}) {
        fresh(); type("17"); press(Key::Enter); select(named(item.name)); type(item.input);
        const Draft before = draft(Screen::Home);
        press(Key::Enter); render();
        check(same_draft(before, draft(Screen::Home)) && answer() == 17 && latest_error("DOMAIN"),
              "inverse domain errors preserve source, argument cursor and previous Ans");
        if (std::strcmp(item.input, "1") == 0) save_frame("atanh-domain-recoverable-draft");
        repeat(Key::Delete, int(std::strlen(item.input))); type(item.repair); press(Key::Enter);
        check(calc_debug_home_expression()[0] == '\0' && near(answer(), item.expected),
              "editing only the invalid argument recovers without reopening Catalog");
    }

    fresh(); type("17"); press(Key::Enter); select(named("sinh")); type("10000");
    const Draft huge = draft(Screen::Home);
    press(Key::Enter);
    check(same_draft(huge, draft(Screen::Home)) && answer() == 17 && latest_error("OVERFLOW"),
          "visible hyperbolic overflow preserves the draft and previous successful answer");
    repeat(Key::Delete, 4); press(Key::Enter);
    check(calc_debug_home_expression()[0] == '\0' && near(answer(), named("sinh").expected),
          "removing four trailing zeros repairs an overflowing hyperbolic argument");

    fresh(); type("17"); press(Key::Enter); press(Key::Stat); select(named("acosh")); type("0");
    const Draft bad_stat = draft(Screen::Statistics); press(Key::Enter);
    check(same_draft(bad_stat, draft(Screen::Statistics)) && calc_debug_list(0)->count == 0 && answer() == 17,
          "Statistics domain rejection leaves its active cell draft and list unchanged");
    press(Key::Delete); type("2"); press(Key::Enter);
    check(calc_debug_list(0)->count == 1 && near(calc_debug_list(0)->values[0], named("acosh").expected) && answer() == 17,
          "the repaired Statistics argument commits exactly one value");
}

void graph_table_and_solver() {
    section = "parameterized graph/table/editor round trips and Solver";
    fresh(); type("17"); press(Key::Enter); type("98"); press(Key::YEquals);
    select(named("sinh")); type("X"); press(Key::Right); press(Key::Down);
    select(named("atanh")); type("X"); press(Key::Right); press(Key::Up);
    const Draft y1 = draft(Screen::YEquals);
    press(Key::Graph); render(); save_frame("hyperbolic-graph-domain-gaps");
    check(calc_debug_last_graph_evaluations() > 0, "the hyperbolic graph samples its selected equations");
    for (int px : {144, 176}) {
        const double x = -10.0 + 20.0 * px / 319.0;
        const int py = int(std::lround(239.0 - 221.0 * (std::sinh(x) + 10.0) / 20.0));
        int red = 0;
        for (int y = py - 3; y <= py + 3; ++y) for (int column = px - 2; column <= px + 2; ++column)
            red += display.pixels[y * kLcdWidth + column] == Color(0xf800);
        check(red != 0, "Y1=sinh(X) passes through its independent expected graph coordinates");
    }
    int blue_inside = 0, blue_outside = 0;
    for (int y = 18; y < kLcdHeight; ++y) for (int x = 0; x < kLcdWidth; ++x) {
        if (display.pixels[y * kLcdWidth + x] != Color(0x001f)) continue;
        if (x >= 142 && x <= 177) ++blue_inside;
        else ++blue_outside;
    }
    check(blue_inside > 10 && blue_outside == 0,
          "Y2=atanh(X) draws only inside its real-domain strip without bridging invalid samples");
    render(); check(calc_debug_last_graph_evaluations() == 0, "an unchanged hyperbolic graph reuses cached samples");
    press(Key::Second); press(Key::Graph); render(); save_frame("hyperbolic-table-real-domain");
    check(calc_screen() == Screen::Table, "the physical table route works for new hyperbolic equations");
    press(Key::YEquals);
    check(same_draft(y1, draft(Screen::YEquals)) && answer() == 17 && std::strcmp(calc_debug_home_expression(), "98") == 0,
          "graph and table preserve the selected Y= cursor, independent Home draft and Ans");

    fresh(); type("17"); press(Key::Enter); type("98"); open_editor(Screen::Solver);
    select(named("tanh"), true); type("X"); press(Key::Right); type("=.5");
    const Draft equation = draft(Screen::Solver); save(); restore();
    check(same_draft(equation, draft(Screen::Solver)), "Solver restores a searchable hyperbolic equation and its cursor");
    press(Key::Enter); render(); save_frame("tanh-solver-result");
    check(std::fabs(double(answer()) - .5493061443340548) < 1e-4,
          "Solver tanh(X)=.5 publishes the inverse hyperbolic root as Ans");
    press(Key::Home);
    check(std::strcmp(calc_debug_home_expression(), "98") == 0, "solving leaves the prior Home draft intact");
    press(Key::Clear); press(Key::X); press(Key::Enter);
    check(std::fabs(double(answer()) - .5493061443340548) < 1e-4,
          "the solved X remains available through its physical variable key");
}
}  // namespace

int main(int argc, char** argv) {
    if (argc > 1) output_directory = argv[1];
    catalog_and_atomic_editing();
    nested_cursor_contexts();
    four_editor_restart_and_capacity();
    values_modes_and_recovery();
    graph_table_and_solver();
    std::printf("Independent hyperbolic UI review: %d checks, %d failures (%s)\n", checks, failures,
                sizeof(CalcReal) == sizeof(float) ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
