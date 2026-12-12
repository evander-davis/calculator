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

// Independent font UI review. All input uses calculator key events; the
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
          "Font rendering preserves both framebuffer guards");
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
    check(file != nullptr, "Font screenshot opens");
    if (!file) return;
    std::fprintf(file, "P6\n320 240\n255\n");
    for (Color pixel : display.pixels) {
        const unsigned char rgb[] = {static_cast<unsigned char>(((pixel >> 11) & 31) * 255 / 31),
                                    static_cast<unsigned char>(((pixel >> 5) & 63) * 255 / 63),
                                    static_cast<unsigned char>((pixel & 31) * 255 / 31)};
        std::fwrite(rgb, 1, sizeof(rgb), file);
    }
    check(std::fclose(file) == 0, "Font screenshot completes");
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
        else if (*p == 'e') press(Key::ConstE);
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

constexpr Color white = 0xffff;
constexpr Color black = 0x0000;
constexpr Color blue = 0x001f;
constexpr char32_t math_i = U'\U0001d456';
constexpr char32_t math_e = U'\U0001d452';
constexpr char32_t math_pi = U'\u03c0';
constexpr char32_t symbols[] = {math_pi, math_i, math_e, U'\u00b7', U'\u00d7', U'\u00f7', U'\u00b0', U'\u2264',
    U'\u2265', U'\u2260', U'\u00b1', U'\u221a', U'\u2190', U'\u2192', U'\u2191', U'\u2193'};

std::uint64_t glyph_hash(char32_t ch, int scale) {
    Color pixels[12 * 14]{};
    Display cell{pixels, 12, 14};
    clear(cell, white); draw_glyph(cell, 0, 0, ch, scale, black, white);
    std::uint64_t hash = 14695981039346656037ull;
    for (Color pixel : pixels) { hash ^= pixel; hash *= 1099511628211ull; }
    return hash;
}
int lowest_ink(char32_t ch, int scale) {
    Color pixels[12 * 14]{};
    Display cell{pixels, 12, 14};
    clear(cell, white); draw_glyph(cell, 0, 0, ch, scale, black, white);
    for (int row = 13; row >= 0; --row)
        for (int col = 0; col < 12; ++col) if (pixels[row * 12 + col] == black) return row;
    return -1;
}
bool cell_is(int x, int y, char32_t ch, int scale, Color fg, Color bg) {
    Color pixels[12 * 14]{};
    Display cell{pixels, 12, 14};
    clear(cell, bg); draw_glyph(cell, 0, 0, ch, scale, fg, bg);
    const int width = scale >= 2 ? 12 : 8;
    const int height = scale >= 2 ? 14 : 10;
    for (int row = 0; row < height; ++row)
        if (std::memcmp(pixels + row * 12, display.pixels + (y + row) * kLcdWidth + x,
                        std::size_t(width) * sizeof(Color)) != 0) return false;
    return true;
}
bool visible_text(int y, const char* text, int scale, Color fg, Color bg) {
    std::fill(std::begin(reference), std::end(reference), bg);
    Display expected{reference, kLcdWidth, kLcdHeight};
    draw_text_scaled(expected, 0, 0, text, scale, fg, bg);
    const int width = measure_text_width(text, scale);
    const int height = scale >= 2 ? 14 : 10;
    for (int x = 0; x + width <= kLcdWidth; ++x) {
        bool same = true;
        for (int row = 0; row < height && same; ++row)
            same = std::memcmp(display.pixels + (y + row) * kLcdWidth + x,
                               reference + row * kLcdWidth, std::size_t(width) * sizeof(Color)) == 0;
        if (same) return true;
    }
    return false;
}
void blinking_cursor() {
    render(); std::memcpy(reference, display.pixels, sizeof(reference));
    now += 500; calc_tick(); render();
    check(std::memcmp(reference, display.pixels, sizeof(reference)) != 0,
          "font changes leave the current mathematical insertion point visible");
}
void select(const char* name, int down = 0, bool insert = true) {
    open_catalog(); query(name, true); repeat(Key::Down, down);
    if (insert) press(Key::Enter);
}
bool history_source(const char* source) {
    save();
    const std::size_t length = std::strlen(source);
    return record[kHistoryOffset] == length &&
           std::memcmp(record + kHistoryOffset + 1, source, length) == 0;
}

void glyph_coverage_and_case() {
    section = "complete case-preserving font and separate mathematical symbols";
    fresh();
    for (int scale : {1, 2}) {
        const int advance = scale == 1 ? 8 : 12;
        const int height = scale == 1 ? 10 : 14;
        for (char32_t ch = U' '; ch <= U'~'; ++ch) {
            const auto shape = glyph_hash(ch, scale);
            check(ch == U' ' || shape != glyph_hash(U' ', scale), "every printable non-space ASCII character has visible ink");
            check(ch == U'?' || shape != glyph_hash(U'?', scale), "every printable ASCII character has its own non-fallback glyph");
            clear(platform.display, white);
            const char text[] = {char(ch), '\0'};
            draw_text_scaled(platform.display, 10, 10, text, scale, black, white);
            check(cell_is(10, 10, ch, scale, black, white), "ordinary text preserves each ASCII letter, case and punctuation exactly");
            check(measure_text_width(text, scale) == advance, "ASCII width respects the fixed font cell");
        }
        for (char32_t ch = U'a'; ch <= U'z'; ++ch)
            check(glyph_hash(ch, scale) != glyph_hash(ch - U'a' + U'A', scale),
                  "each of the 26 lowercase letters is visibly distinct from its uppercase counterpart");
        for (char32_t ch : symbols)
            check(glyph_hash(ch, scale) != glyph_hash(U' ', scale) && glyph_hash(ch, scale) != glyph_hash(U'?', scale),
                  "all dedicated mathematical symbols are present at both font sizes");
        check(glyph_hash(U'i', scale) != glyph_hash(math_i, scale) &&
              glyph_hash(U'e', scale) != glyph_hash(math_e, scale),
              "upright word letters i/e differ from the mathematical imaginary/Euler symbols");
        for (char32_t ch : {U'g', U'j', U'p', U'q', U'y'})
            check(lowest_ink(ch, scale) > lowest_ink(U'x', scale) && lowest_ink(ch, scale) < height,
                  "lowercase descenders extend below the x-height baseline inside the fixed cell");

        clear(platform.display, white);
        draw_text_scaled(platform.display, 4, 30, "sinh piecewise filter", scale, black, white);
        check(cell_is(4 + advance, 30, U'i', scale, black, white) &&
              cell_is(4 + 6 * advance, 30, U'i', scale, black, white) &&
              cell_is(4 + 16 * advance, 30, U'i', scale, black, white),
              "sinh, piecewise and filter render their ordinary i as an upright letter");
        clear(platform.display, white);
        draw_text_scaled(platform.display, 4, 30, u8"i\U0001d456e\U0001d452\u03c0\u00d7\u00f7", scale, black, white);
        const char32_t sequence[] = {U'i', math_i, U'e', math_e, math_pi, U'\u00d7', U'\u00f7'};
        for (int index = 0; index < 7; ++index)
            check(cell_is(4 + index * advance, 30, sequence[index], scale, black, white),
                  "UTF-8 math and ordinary text use one cell per code point rather than per byte");
        check(measure_text_width(u8"i\U0001d456e\U0001d452\u03c0\u00d7\u00f7", scale) == 7 * advance &&
              measure_text_width(u8"\u03c0\n\U0001d456\U0001d452", scale) == 2 * advance,
              "mixed-width UTF-8 and multiline text report their actual monospaced width");
        check(glyph_hash(U'\U0001f642', scale) == glyph_hash(U'?', scale), "unknown Unicode uses a visible question-mark fallback");
    }

    clear(platform.display, white);
    draw_text(platform.display, 4, 2, "Large and small: complete letter case", blue, white);
    draw_text_scaled(platform.display, 4, 18, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", 2, black, white);
    draw_text_scaled(platform.display, 4, 38, "abcdefghijklmnopqrstuvwxyz", 2, black, white);
    draw_text_scaled(platform.display, 4, 58, "0123456789 +-=<>!?", 2, black, white);
    draw_text_scaled(platform.display, 4, 78, u8"\u03c0 \U0001d456 \U0001d452 \u00d7 \u00f7 \u2264 \u2265 \u2260 \u00b1 \u221a", 2, black, white);
    draw_text(platform.display, 4, 103, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", black, white);
    draw_text(platform.display, 4, 119, "abcdefghijklmnopqrstuvwxyz", black, white);
    draw_text(platform.display, 4, 135, u8"!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~", black, white);
    draw_text_scaled(platform.display, 4, 157, "sinh piecewise filter", 2, black, white);
    draw_text_scaled(platform.display, 4, 181, u8"i I \U0001d456   e E \U0001d452   pi \u03c0", 2, black, white);
    draw_text(platform.display, 4, 205, "Upright: g j p q y; mathematical: ", blue, white);
    draw_text(platform.display, 260, 205, u8"\U0001d456 \U0001d452 \u03c0", blue, white);
    draw_text(platform.display, 4, 226, u8"Arrows: \u2190 \u2192 \u2191 \u2193  degree: \u00b0 dot: \u00b7", black, white);
    save_frame("font-alphabet-and-symbols");
    const auto intact = [](Color pixel) { return pixel == Color(0x5aa5); };
    check(std::all_of(std::begin(display.before), std::end(display.before), intact) &&
          std::all_of(std::begin(display.after), std::end(display.after), intact),
          "the complete font specimen stays within its framebuffer guards");
}

void catalog_words_and_help() {
    section = "upright Catalog words, case-preserved help and symbol rows";
    fresh(); select("sinh", 1, false); render();
    check(visible_text(59, "sinh(", 2, white, blue), "Catalog preserves the canonical lowercase hyperbolic spelling");
    check(cell_is(36, 59, U'i', 2, white, blue), "the i inside selected sinh is the upright ordinary letter");
    check(visible_text(194, "sinh(value)", 1, blue, white), "the signature displays lower-case parameter text without symbol substitutions");
    check(visible_text(218, "Letters filter", 1, blue, white), "Catalog footer preserves mixed case and upright filter text");
    save_frame("font-catalog-sinh-help");

    fresh(); select("piecewise", 0, false); render();
    check(visible_text(43, "piecewise(", 2, white, blue) &&
          cell_is(36, 43, U'i', 2, white, blue) && cell_is(48, 43, U'e', 2, white, blue),
          "piecewise remains an ordinary word instead of acquiring pi, imaginary-i or Euler glyphs");
    check(visible_text(194, "piecewise(value,test,...,default)", 1, blue, white),
          "the long piecewise signature preserves lower-case words through the last argument");
    save_frame("font-catalog-piecewise-help");

    for (const auto& item : {std::pair<const char*, char32_t>{"pi", math_pi}, {"i", math_i}, {"e", math_e}}) {
        fresh();
        const int down = item.second == math_pi ? 0 : item.second == math_i ? 13 : 1;
        // pi and e use their exact filtered order. The broad i query is narrowed
        // with Catalog's global sorted row below so no unrelated list is copied.
        if (item.second == math_i) { open_catalog(); repeat(Key::Down, 27); }
        else select(item.first, down, false);
        render();
        check(visible_text(194, item.second == math_pi ? u8"\u03c0" : item.second == math_i ? u8"\U0001d456" : u8"\U0001d452", 1, blue, white),
              "Catalog's mathematical constant signature uses its dedicated symbol");
        press(Key::Enter);
        check(std::strcmp(calc_debug_home_expression(), item.first) == 0,
              "selecting a symbolic constant still inserts only its original ASCII source");
    }
}

void pi_atomic_navigation_and_layout() {
    section = "one-cell pi with two-byte source, navigation and nested editors";
    LayoutDebugInfo pi{}, imaginary{};
    check(calc_debug_layout_expression("pi", pi) && calc_debug_layout_expression("i", imaginary) &&
          pi.width == 12 && pi.width == imaginary.width && pi.anchor_count == imaginary.anchor_count,
          "pi occupies exactly one large glyph and the same two visible edges as imaginary i");
    for (int context = 0; context < 5; ++context) {
        fresh();
        if (context == 1) press(Key::Sin);
        if (context == 2) press(Key::Fraction);
        if (context == 3) { press(Key::Digit2); press(Key::Power); }
        if (context == 4) press(Key::Sqrt);
        const Draft outer = draft(Screen::Home);
        press(Key::Second); press(Key::FracDecimal);
        const Draft added = draft(Screen::Home);
        check(added.cursor == outer.cursor + 2 && std::strncmp(added.text + outer.cursor, "pi", 2) == 0,
              "the physical pi key retains its ASCII spelling and two-source-byte cursor advance");
        press(Key::Left);
        check(calc_debug_home_cursor() == outer.cursor, "Left crosses the complete pi glyph without an interior p/i stop");
        press(Key::Right);
        check(same_draft(added, draft(Screen::Home)), "Right restores the position after the whole pi source token");
        blinking_cursor();
        press(Key::Delete);
        check(same_draft(outer, draft(Screen::Home)), "one Delete removes the whole pi token while preserving its enclosing structure");
        press(Key::Pi); render();
        const char* frames[] = {"font-pi-main", "font-pi-function", "font-pi-fraction", "font-pi-exponent", "font-pi-radical"};
        save_frame(frames[context]);
    }
    fresh(); type("1+"); press(Key::Pi); type("+2"); press(Key::Left); press(Key::Left);
    const Draft at_pi = draft(Screen::Home);
    check(std::strcmp(at_pi.text, "1+pi+2") == 0 && at_pi.cursor == 4, "editing in the middle still addresses the two-byte pi token");
    press(Key::Delete);
    check(std::strcmp(calc_debug_home_expression(), "1++2") == 0 && calc_debug_home_cursor() == 2,
          "middle pi deletion preserves both surrounding expression terms");
    press(Key::Pi); press(Key::Enter);
    check(near(answer(), 3 + std::acos(-1.0)) && history_source("1+pi+2"),
          "reinserting pi evaluates normally and history preserves the unchanged ASCII expression");
    render(); save_frame("font-pi-history"); save(); restore();
    check(history_source("1+pi+2"), "history keeps ASCII pi across restart without storing UTF-8 display bytes");

    fresh(); press(Key::Pi); press(Key::Add); press(Key::Enter);
    const Draft failed = draft(Screen::Home);
    check(std::strcmp(failed.text, "pi+") == 0 && failed.cursor == 3, "a failed pi expression remains editable at its original source cursor");
    press(Key::Digit1); press(Key::Enter);
    check(near(answer(), std::acos(-1.0) + 1), "ordinary error repair still works with atomic pi rendering");
}

void all_editors_restart_and_source_capacity() {
    section = "four-editor symbol drafts, restart and source capacity";
    for (Screen editor : {Screen::Home, Screen::YEquals, Screen::Statistics, Screen::Solver}) {
        fresh(); type("17"); press(Key::Enter);
        if (editor != Screen::Home) type("98");
        open_editor(editor); press(Key::Pi); type("+i*0+e+");
        const Draft pending = draft(editor);
        check(std::strcmp(pending.text, "pi+i*0+e+") == 0,
              "every editor stores mathematical constants using the existing ASCII grammar");
        select("piecewise", 0, false); save(); restore();
        check(calc_screen() == editor && same_draft(pending, draft(editor)) && answer() == 17,
              "restart from Catalog retains the original incomplete symbol draft, cursor and Ans");
        type("0"); render(); blinking_cursor();
        const char* frame = editor == Screen::Home ? "font-restored-home" : editor == Screen::YEquals ? "font-restored-y" :
                            editor == Screen::Statistics ? "font-restored-statistics" : "font-restored-solver";
        save_frame(frame);
        if (editor == Screen::Home) {
            press(Key::Enter);
            check(near(answer(), std::acos(-1.0) + std::exp(1.0)) && history_source("pi+i*0+e+0"),
                  "the restored Home draft evaluates and preserves ASCII i/e/pi in history");
        } else if (editor == Screen::Statistics) {
            press(Key::Enter);
            check(calc_debug_list(0)->count == 1 && near(calc_debug_list(0)->values[0], std::acos(-1.0) + std::exp(1.0)) && answer() == 17,
                  "a restored Statistics symbol draft commits its real value without changing Home Ans");
        }
        if (editor != Screen::Home)
            check(std::strcmp(calc_debug_home_expression(), "98") == 0, "font/editor round trips preserve the independent Home draft");

        for (int free_bytes : {1, 2}) {
            fresh(); open_editor(editor); repeat(Key::Digit1, kExpressionCapacity - 1 - free_bytes);
            const Draft before = draft(editor); press(Key::Pi);
            const Draft after = draft(editor);
            if (free_bytes == 1) check(same_draft(before, after), "a one-cell pi still needs two free source bytes and cannot partially insert");
            else {
                check(std::strlen(after.text) == kExpressionCapacity - 1 && after.cursor == kExpressionCapacity - 1 &&
                      std::strcmp(after.text + after.cursor - 2, "pi") == 0,
                      "exactly two free source bytes allow a complete pi token at full capacity");
                blinking_cursor(); save(); restore();
                check(same_draft(after, draft(editor)), "the full-capacity pi draft and scrollable insertion point survive restart");
                press(Key::Delete);
                check(same_draft(before, draft(editor)), "one Delete restores the pre-insertion full-capacity draft");
            }
            render();
        }
    }
}
}  // namespace

int main(int argc, char** argv) {
    if (argc > 1) output_directory = argv[1];
    glyph_coverage_and_case();
    catalog_words_and_help();
    pi_atomic_navigation_and_layout();
    all_editors_restart_and_source_capacity();
    std::printf("Independent font UI review: %d checks, %d failures (%s)\n", checks, failures,
                sizeof(CalcReal) == sizeof(float) ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
