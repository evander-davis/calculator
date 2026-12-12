#include "calc/calculator.hpp"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// Independent public-renderer and editor checks. The reference raster below is
// composed from individual glyph calls, so it does not duplicate bitmap data or
// UTF-8 decoder logic. Expression fixtures independently state semantic labels.
namespace {
using namespace calc;
int checks = 0, failures = 0;
std::string current = "setup";
constexpr Color kInk = 0x152a, kPaper = 0xecf9, kUntouched = 0x639c, kGuard = 0xa55a;
constexpr char32_t kSymbols[] = {U'\u03c0', U'\U0001d456', U'\U0001d452', U'\u00b7', U'\u00d7', U'\u00f7', U'\u00b0', U'\u2264',
    U'\u2265', U'\u2260', U'\u00b1', U'\u221a', U'\u2190', U'\u2192', U'\u2191', U'\u2193'};
void check(bool ok, const char* message) {
    ++checks;
    if (!ok && ++failures <= 80) std::printf("FAIL [%s]: %s\n", current.c_str(), message);
}
struct Surface {
    int width, height;
    std::vector<Color> storage;
    Display display;
    Surface(int w, int h) : width(w), height(h), storage(std::size_t(w) * h + 32, kGuard),
        display{storage.data() + 16, w, h} { reset(); }
    void reset(Color color = kUntouched) {
        std::fill(storage.begin(), storage.end(), kGuard);
        std::fill(storage.begin() + 16, storage.end() - 16, color);
    }
    bool guards() const {
        return std::all_of(storage.begin(), storage.begin() + 16, [](Color c) { return c == kGuard; }) &&
               std::all_of(storage.end() - 16, storage.end(), [](Color c) { return c == kGuard; });
    }
    Color pixel(int x, int y) const { return storage[16 + std::size_t(y) * width + x]; }
    bool equals(const Surface& other) const {
        return width == other.width && height == other.height && storage == other.storage;
    }
};
std::string utf8(char32_t c) {
    std::string s;
    if (c < 0x80) s += char(c);
    else if (c < 0x800) { s += char(0xc0 | (c >> 6)); s += char(0x80 | (c & 63)); }
    else if (c < 0x10000) {
        s += char(0xe0 | (c >> 12)); s += char(0x80 | ((c >> 6) & 63)); s += char(0x80 | (c & 63));
    } else {
        s += char(0xf0 | (c >> 18)); s += char(0x80 | ((c >> 12) & 63));
        s += char(0x80 | ((c >> 6) & 63)); s += char(0x80 | (c & 63));
    }
    return s;
}
std::u32string repertoire() {
    std::u32string result;
    for (char32_t ch = 32; ch <= 126; ++ch) result += ch;
    for (char32_t ch : kSymbols) result += ch;
    return result;
}
void label(char32_t ch, int scale) {
    char text[64]; std::snprintf(text, sizeof(text), "U+%04X size %d", unsigned(ch), scale);
    current = text;
}
void glyph_inventory() {
    for (int scale : {1, 2}) {
        const int w = scale == 1 ? 8 : 12, h = scale == 1 ? 10 : 14;
        Surface unknown(w, h), actual(w, h), encoded(w, h);
        draw_glyph(unknown.display, 0, 0, U'?', scale, kInk, kPaper);
        for (char32_t ch : repertoire()) {
            label(ch, scale);
            actual.reset(); encoded.reset();
            draw_glyph(actual.display, 0, 0, ch, scale, kInk, kPaper);
            const std::string text = utf8(ch);
            draw_text_scaled(encoded.display, 0, 0, text.c_str(), scale, kInk, kPaper);
            check(actual.equals(encoded), "UTF-8 draws exactly one matching Unicode glyph");
            check(measure_text_width(text.c_str(), scale) == w, "all glyphs occupy one fixed cell");
            check(actual.guards() && encoded.guards(), "one-glyph raster preserves allocation guards");
            int ink = 0;
            bool padding_clear = true;
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
                ink += actual.pixel(x, y) == kInk;
                if ((x == 0 || x == w - 1) && actual.pixel(x, y) != kPaper) padding_clear = false;
            }
            check((ch == U' ') == (ink == 0), "only the ordinary space glyph is blank");
            check(padding_clear, "glyph respects the one-pixel horizontal cell padding");
            if (ch != U'?') check(!actual.equals(unknown), "supported character is not a question-mark fallback");
        }
        for (char32_t ch = U'A'; ch <= U'Z'; ++ch) {
            label(ch, scale); actual.reset(); encoded.reset();
            draw_glyph(actual.display, 0, 0, ch, scale, kInk, kPaper);
            draw_glyph(encoded.display, 0, 0, ch + 32, scale, kInk, kPaper);
            check(!actual.equals(encoded), "uppercase and lowercase letter shapes are distinct");
        }
        const std::pair<char32_t, char32_t> distinctions[] = {
            {U'i', U'\U0001d456'}, {U'e', U'\U0001d452'}, {U'I', U'\U0001d456'}, {U'E', U'\U0001d452'}, {U'p', U'\u03c0'},
            {U'P', U'\u03c0'}, {U'0', U'O'}, {U'1', U'l'}, {U'1', U'I'}, {U'~', U'\u03c0'}
        };
        for (auto pair : distinctions) {
            label(pair.first, scale); actual.reset(); encoded.reset();
            draw_glyph(actual.display, 0, 0, pair.first, scale, kInk, kPaper);
            draw_glyph(encoded.display, 0, 0, pair.second, scale, kInk, kPaper);
            check(!actual.equals(encoded), "letters, numbers, punctuation and math symbols stay distinct");
        }
        for (char32_t ch : {char32_t(0), char32_t(9), char32_t(0x7f), char32_t(0x80),
                           char32_t(0x2603), char32_t(0xd800), char32_t(0x10ffff), char32_t(0x110000)}) {
            label(ch, scale); actual.reset();
            draw_glyph(actual.display, 0, 0, ch, scale, kInk, kPaper);
            check(actual.equals(unknown), "unsupported scalar uses a visible question-mark fallback");
        }
    }
}
void compare_text(const char* bytes, const std::u32string& expected, int scale) {
    Surface actual(320, 70), reference(320, 70);
    draw_text_scaled(actual.display, 3, 2, bytes, scale, kInk, kPaper);
    const int step = scale >= 2 ? 12 : 8, height = scale >= 2 ? 14 : 10;
    int x = 3, y = 2, width = 0, maximum = 0;
    for (char32_t ch : expected) {
        if (ch == U'\n') { x = 3; y += height; width = 0; }
        else { draw_glyph(reference.display, x, y, ch, scale, kInk, kPaper); x += step; width += step; }
        maximum = std::max(maximum, width);
    }
    check(actual.equals(reference), "text preserves code point identity, case, advance and line placement");
    check(measure_text_width(bytes, scale) == maximum, "measurement matches rendered code point cells");
    check(actual.guards() && reference.guards(), "text keeps canaries intact");
}
void text_decoding() {
    const std::u32string samples[] = {U"scientific pi e i", U"Enter an expression", U"piecewise imag min",
        U"AaZz iI eE 0123", U"\u03c0 \U0001d456 \U0001d452 \u00d7 \u00f7 \u2264 \u2265 \u2260", U"[{}] \\ ' \" ~ @ # $ % & | _ `",
        U"ab\n\u03c0\U0001d456\U0001d452\nZ", U"\n", U"", U"abc\n"};
    for (int scale : {0, 1, 2, 3}) {
        for (const auto& s : samples) {
            std::string text; for (char32_t ch : s) text += utf8(ch);
            current = text; compare_text(text.c_str(), s, scale);
        }
        current = "null strings";
        Surface actual(32, 20), reference(32, 20);
        draw_text_scaled(actual.display, 0, 0, nullptr, scale, kInk, kPaper);
        check(actual.equals(reference) && measure_text_width(nullptr, scale) == 0, "null text is an empty bounded no-op");
    }
    struct Bad { std::string bytes; std::u32string decoded; };
    const Bad bad[] = {
        {std::string("\x80"), U"?"}, {std::string("\xc0\xaf"), U"??"},
        {std::string("\xc1\xbf"), U"??"}, {std::string("\xc2"), U"?"},
        {std::string("\xe2"), U"?"}, {std::string("\xe2\x82"), U"??"},
        {std::string("\xf0\x9d\x91"), U"???"}, {std::string("\xe2") + "A", U"?A"},
        {std::string("\xe2\x82") + "B", U"??B"}, {std::string("\xe0\x80\xaf"), U"???"},
        {std::string("\xed\xa0\x80"), U"???"}, {std::string("\xf0\x80\x80\xaf"), U"????"},
        {std::string("\xf4\x90\x80\x80"), U"????"}, {std::string("\xf5\x80\x80\x80"), U"????"},
        {std::string("\xff\xfe"), U"??"}, {std::string("\xc2\xa0"), U"\u00a0"},
        {std::string("\xef\xbf\xbf"), U"\uffff"}, {std::string("\xf4\x8f\xbf\xbf"), U"\U0010ffff"}
    };
    for (int scale : {1, 2}) for (const Bad& entry : bad) {
        current = "invalid/truncated UTF-8 at exact allocation boundary";
        // The terminator is the last allocated byte: ASan catches decoder lookahead.
        std::vector<char> buffer(entry.bytes.size() + 1);
        std::memcpy(buffer.data(), entry.bytes.data(), entry.bytes.size());
        buffer.back() = '\0'; compare_text(buffer.data(), entry.decoded, scale);
    }
    for (int byte = 0x80; byte <= 0xff; ++byte) for (int scale : {1, 2}) {
        current = "isolated high byte and recovery to ordinary text";
        std::vector<char> tail{char(byte), '\0'}; compare_text(tail.data(), U"?", scale);
        std::vector<char> followed{char(byte), 'i', '\0'}; compare_text(followed.data(), U"?i", scale);
    }
}
void clipping() {
    constexpr int width = 17, height = 19;
    for (int scale : {1, 2}) {
        const int gw = scale == 1 ? 8 : 12, gh = scale == 1 ? 10 : 14;
        const int xs[] = {INT_MIN, -gw, -gw + 1, -1, 0, 7, width - 1, width, INT_MAX};
        const int ys[] = {INT_MIN, -gh, -gh + 1, -1, 0, 11, height - 1, height, INT_MAX};
        for (char32_t ch : repertoire()) {
            Surface cell(gw, gh); draw_glyph(cell.display, 0, 0, ch, scale, kInk, kPaper);
            for (int x : xs) for (int y : ys) {
                label(ch, scale); Surface actual(width, height);
                draw_glyph(actual.display, x, y, ch, scale, kInk, kPaper);
                bool correct = true;
                for (int sy = 0; sy < height; ++sy) for (int sx = 0; sx < width; ++sx) {
                    const long long lx = static_cast<long long>(sx) - x;
                    const long long ly = static_cast<long long>(sy) - y;
                    const Color expected = lx >= 0 && lx < gw && ly >= 0 && ly < gh ?
                        cell.pixel(int(lx), int(ly)) : kUntouched;
                    if (actual.pixel(sx, sy) != expected) correct = false;
                }
                check(correct && actual.guards(), "clipped glyph equals the visible cell intersection only");
            }
        }
        current = "extreme text origin";
        Surface surface(width, height);
        for (int x : {INT_MIN, INT_MAX}) for (int y : {INT_MIN, INT_MAX})
            draw_text_scaled(surface.display, x, y, u8"i\u03c0\ne\U0001d456\U0001d452", scale, kInk, kPaper);
        check(surface.guards(), "extreme text origins remain bounded without coordinate overflow");
        Display missing{nullptr, width, height};
        draw_text_scaled(missing, -1, -1, u8"\u03c0\U0001d456\U0001d452", scale, kInk, kPaper);
        draw_glyph(missing, 0, 0, U'A', scale, kInk, kPaper);
    }
}

Surface lcd(kLcdWidth, kLcdHeight);
std::uint32_t now = 0;
std::array<unsigned char, kSessionSnapshotSize> record{};
bool has_record = false;
std::uint32_t clock_millis(void*) { return now; }
bool read_record(void*, const char* key, void* out, std::size_t size) {
    if (!has_record || std::strcmp(key, "session-v1") || size != record.size()) return false;
    std::memcpy(out, record.data(), size); return true;
}
bool write_record(void*, const char* key, const void* data, std::size_t size) {
    if (std::strcmp(key, "session-v1") || size != record.size()) return false;
    std::memcpy(record.data(), data, size); has_record = true; return true;
}
Platform platform{lcd.display, {nullptr, read_record, write_record}, {nullptr, clock_millis}, {}};
void press(Key key) { calc_key_down(key); calc_key_up(key); }
void fresh() { has_record = false; now = 0; lcd.reset(); calc_init(platform); }
void hide_cursor() { now += 500; calc_tick(); }
void check_visible_cursor() {
    calc_render();
    const auto visible = lcd.storage;
    hide_cursor(); calc_render();
    int column = -1, changed = 0;
    bool single_column = true;
    for (int y = 0; y < kLcdHeight; ++y) for (int x = 0; x < kLcdWidth; ++x) {
        if (visible[16 + y * kLcdWidth + x] != lcd.pixel(x, y)) {
            if (column >= 0 && x != column) single_column = false;
            column = x; ++changed;
        }
    }
    check(changed > 0 && changed <= 14 && single_column && column >= 3 && column < kLcdWidth,
          "the blinking insertion caret occupies one visible framebuffer column");
}
void flat_expression(const char* source, const char* display_text) {
    current = source; fresh(); calc_debug_set_home_expression(source, int(std::strlen(source)));
    hide_cursor(); calc_render();
    Surface expected(kLcdWidth, kLcdHeight); expected.reset(0xffff);
    draw_text_scaled(expected.display, 8, 207, display_text, 2, 0, 0xffff);
    check(lcd.equals(expected), "mathematical symbols replace only complete constant tokens");
    check(std::strcmp(calc_debug_home_expression(), source) == 0, "rendering preserves ASCII expression source");
    LayoutDebugInfo layout{};
    check(calc_debug_layout_expression(source, layout) && layout.width == measure_text_width(display_text, 2),
          "expression measurement and displayed symbol width agree");
    check(lcd.guards(), "expression rendering preserves framebuffer canaries");
}
void expression_semantics() {
    struct Pair { const char* source; const char* label; };
    const Pair cases[] = {
        {"pi", u8"\u03c0"}, {"PI", u8"\u03c0"}, {"Pi", u8"\u03c0"}, {"pI", u8"\u03c0"},
        {"i", u8"\U0001d456"}, {"e", u8"\U0001d452"}, {"I", "I"}, {"E", "E"},
        {"1e2", "1e2"}, {"1E2", "1E2"}, {"1e-2", "1e-2"}, {".2e+3", ".2e+3"},
        {"2e", u8"2\U0001d452"}, {"2e+X", u8"2\U0001d452+X"}, {"2*e+3i", u8"2\u00b7\U0001d452+3\U0001d456"},
        {"2pi+e+i", u8"2\u03c0+\U0001d452+\U0001d456"}, {"3pi2", u8"3\u03c02"}, {"2e3e", u8"2e3\U0001d452"},
        {"1e2e3", u8"1e2\U0001d4523"}, {"1e2e+3", u8"1e2\U0001d452+3"},
        {"piecewise", "piecewise"}, {"scientific", "scientific"}, {"imag", "imag"},
        {"piName", "piName"}, {"pie", "pie"}, {"Imagine", "Imagine"},
        {"min(pi,e)", u8"MIN(\u03c0,\U0001d452)"}, {"sin(pi)+imag(i)", u8"SIN(\u03c0)+IMAG(\U0001d456)"},
        {"Ans+pi", u8"Ans+\u03c0"}
    };
    for (const Pair& entry : cases) flat_expression(entry.source, entry.label);
    current = "constant glyphs do not change evaluator meaning";
    EvalContext context{}; eval_context_init(context);
    context.variables['E' - 'A'] = 7; context.variable_valid['E' - 'A'] = true;
    context.variables['I' - 'A'] = 9; context.variable_valid['I' - 'A'] = true;
    const auto result = evaluate_expression("1e2e3+E+I+i", context);
    check(result.ok && result.imag == 1 && std::fabs(double(result.value) - (300 * std::exp(1.0) + 16)) <
          (sizeof(CalcReal) == sizeof(float) ? 1e-3 : 1e-10), "scientific markers, variables and constants retain evaluator semantics");
}
void cursor_and_storage() {
    for (const char* pi : {"pi", "PI", "Pi", "pI"}) {
        current = pi; fresh(); calc_debug_set_home_expression(pi, 2);
        LayoutDebugInfo info{}; calc_debug_layout_expression(pi, info);
        check(info.width == 12 && info.anchor_count == 2, "two source bytes form one displayed pi and two edge anchors");
        press(Key::Left); check(calc_debug_home_cursor() == 0, "left skips the whole pi token");
        press(Key::Left); check(calc_debug_home_cursor() == 0, "left stops at the true expression edge");
        press(Key::Right); check(calc_debug_home_cursor() == 2, "right skips the whole pi token");
        press(Key::Delete); check(std::strcmp(calc_debug_home_expression(), "") == 0 && calc_debug_home_cursor() == 0,
                                 "delete removes both pi source bytes atomically");
        calc_debug_set_home_expression(pi, 1);
        check(calc_debug_home_cursor() != 1, "restored interior pi cursor normalizes to a visible edge");
    }
    current = "small fraction pi remains atomic"; fresh();
    calc_debug_set_home_expression("(pi)/(pi)", 3);
    LayoutDebugInfo fraction{}; calc_debug_layout_expression("(pi)/(pi)", fraction);
    check(fraction.width == 20 && fraction.fraction_count == 1,
          "fraction numerator and denominator each measure pi as one small cell");
    press(Key::Left); check(calc_debug_home_cursor() == 1, "left skips small numerator pi");
    press(Key::Right); check(calc_debug_home_cursor() == 3, "right skips small numerator pi");
    press(Key::Delete);
    check(std::strcmp(calc_debug_home_expression(), "()/(pi)") == 0 && calc_debug_home_cursor() == 1,
          "small numerator deletion preserves the surrounding fraction structure");
    current = "physical pi, imaginary and Euler key sequence"; fresh();
    press(Key::Second); press(Key::FracDecimal); press(Key::Add); press(Key::Imaginary);
    press(Key::Add); press(Key::Second); press(Key::Divide);
    check(std::strcmp(calc_debug_home_expression(), "pi+i+e") == 0, "physical semantic keys retain ASCII source spellings");
    press(Key::Left); press(Key::Left); press(Key::Left); press(Key::Left);
    check(calc_debug_home_cursor() == 2, "mixed constants have consistent one-cell navigation");
    press(Key::Back);
    check(std::strcmp(calc_debug_home_expression(), "+i+e") == 0 && calc_debug_home_cursor() == 0,
          "backspace removes pi without deleting following constants");

    const char* sources[] = {"pi+i+e+I+E+1e-3", "(pi)/(e)", "sqrt(pi)+i^(2)",
                             "pi+pi+pi+pi+pi+pi+pi+pi+pi+pi+pi+pi+pi+pi+pi+pi+pi+pi+pi+pi"};
    for (const char* source : sources) {
        current = source; fresh(); const int length = int(std::strlen(source));
        calc_debug_set_home_expression(source, length); calc_render();
        const int initial_cursor = calc_debug_home_cursor();
        check(calc_save_state() == PersistenceStatus::Saved, "ASCII symbol draft saves in unchanged snapshot schema");
        const auto before = record; calc_init(platform); calc_render();
        check(calc_persistence_status() == PersistenceStatus::Restored, "symbol draft restores");
        check(std::strcmp(calc_debug_home_expression(), source) == 0 && calc_debug_home_cursor() == initial_cursor,
              "draft, cursor and original spelling survive persistence");
        check(calc_save_state() == PersistenceStatus::Unchanged && record == before, "render-only Unicode symbols never enter saved expression bytes");
        int previous = calc_debug_home_cursor();
        for (int step = 0; step < length + 2 && previous > 0; ++step) {
            press(Key::Left); calc_render(); const int cursor = calc_debug_home_cursor();
            check(cursor < previous && cursor >= 0, "left advances to a prior visible source anchor");
            check(lcd.guards(), "scrolling/nested math rendering preserves framebuffer guards");
            check_visible_cursor();
            previous = cursor;
        }
        check(calc_debug_home_cursor() == 0 && calc_debug_home_scroll_x() == 0, "left reaches the start and scrolls it into view");
        for (int step = 0; step < length + 2 && previous < length; ++step) {
            press(Key::Right); calc_render(); const int cursor = calc_debug_home_cursor();
            check(cursor > previous && cursor <= length, "right advances to a later visible source anchor");
            check_visible_cursor();
            previous = cursor;
        }
        check(calc_debug_home_cursor() == length, "right reaches the actual ASCII source end");
        check(std::strcmp(calc_debug_home_expression(), source) == 0, "cursor-only movement preserves the draft");
    }
    current = "atomic pi insertion at expression capacity"; fresh();
    std::string full(94, '1'); calc_debug_set_home_expression(full.c_str(), 94); press(Key::Pi);
    check(full == calc_debug_home_expression() && calc_debug_home_cursor() == 94, "two-byte pi insertion fails transactionally at capacity");
    full.resize(93); calc_debug_set_home_expression(full.c_str(), 93); press(Key::Pi);
    check(full + "pi" == calc_debug_home_expression() && calc_debug_home_cursor() == 95, "pi uses exactly two ASCII bytes at final capacity");
    press(Key::Delete); check(full == calc_debug_home_expression(), "capacity-edge pi deletion removes the full token");
}
void write_ppm(const char* path, const Display& display) {
    std::FILE* file = std::fopen(path, "wb");
    check(file != nullptr, "visual artifact opens"); if (!file) return;
    std::fprintf(file, "P6\n%d %d\n255\n", display.width, display.height);
    for (int i = 0; i < display.width * display.height; ++i) {
        const Color c = display.pixels[i];
        const unsigned char rgb[] = {static_cast<unsigned char>(((c >> 11) & 31) * 255 / 31),
            static_cast<unsigned char>(((c >> 5) & 63) * 255 / 63), static_cast<unsigned char>((c & 31) * 255 / 31)};
        std::fwrite(rgb, 1, 3, file);
    }
    check(std::fclose(file) == 0, "visual artifact closes");
}
void artifacts(const char* directory) {
    current = "visual artifact"; Surface atlas(320, 240); atlas.reset(0xffff);
    int i = 0; for (char32_t ch : repertoire()) {
        draw_glyph(atlas.display, 3 + (i % 12) * 26, 4 + (i / 12) * 23, ch, 2, 0, 0xffff); ++i;
    }
    char path[1024]; std::snprintf(path, sizeof(path), "%s/glyph-atlas.ppm", directory); write_ppm(path, atlas.display);
    Surface words(320, 240); words.reset(0xffff);
    const char* rows[] = {"ABCDEFGHIJKLMNOPQRSTUVWXYZ", "abcdefghijklmnopqrstuvwxyz", "0123456789 .,:;!? +-*/=",
        "scientific min imaginary", u8"ordinary i e   math \U0001d456 \U0001d452 \u03c0", "Aa Bb Ee Ii Jj Mm Ww Xx", u8"\u2264 \u2265 \u2260 \u00d7 \u00f7 \u00b1 \u221a \u2190 \u2192 \u2191 \u2193"};
    for (int row = 0; row < 7; ++row) draw_text_scaled(words.display, 3, 4 + row * 24, rows[row], 2, 0, 0xffff);
    draw_text(words.display, 3, 184, "Enter an expression: pi is a word here", 0, 0xffff);
    draw_text(words.display, 3, 202, u8"Math symbols: \u03c0 \U0001d456 \U0001d452    i/e stay ordinary", 0, 0xffff);
    std::snprintf(path, sizeof(path), "%s/word-symbols.ppm", directory); write_ppm(path, words.display);
    fresh(); calc_debug_set_home_expression("(pi+i)/(e)+1e2e3", 0); hide_cursor(); calc_render();
    std::snprintf(path, sizeof(path), "%s/expression-symbols.ppm", directory); write_ppm(path, lcd.display);
}
}  // namespace
int main(int argc, char** argv) {
    glyph_inventory(); text_decoding(); clipping(); expression_semantics(); cursor_and_storage();
    if (argc > 1) artifacts(argv[1]);
    std::printf("Font review: %d checks, %d failures (%s)\n", checks, failures,
                sizeof(CalcReal) == sizeof(float) ? "float" : "double");
    return failures ? 1 : 0;
}
