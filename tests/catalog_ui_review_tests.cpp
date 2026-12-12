#include "calc/calculator.hpp"
#include "calc/number_format.hpp"
#include "calc/statistics.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>

// Independent Catalog UI review. All input uses calculator key events; the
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
          "Catalog rendering preserves both framebuffer guards");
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
    check(file != nullptr, "Catalog screenshot opens");
    if (!file) return;
    std::fprintf(file, "P6\n320 240\n255\n");
    for (Color pixel : display.pixels) {
        const unsigned char rgb[] = {static_cast<unsigned char>(((pixel >> 11) & 31) * 255 / 31),
                                    static_cast<unsigned char>(((pixel >> 5) & 63) * 255 / 63),
                                    static_cast<unsigned char>((pixel & 31) * 255 / 31)};
        std::fwrite(rgb, 1, sizeof(rgb), file);
    }
    check(std::fclose(file) == 0, "Catalog screenshot completes");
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

// Inventory from the approved Catalog contract, not read from calculator.cpp.
// Named commands precede the seven comparison/factorial descriptions.
struct Entry { const char* name; const char* inserted; };
const Entry entries[] = {
    {"abs", "abs()"}, {"acos", "acos()"}, {"acosh", "acosh()"}, {"and", " and "}, {"angle", "angle()"},
    {"Ans", "Ans"}, {"asin", "asin()"}, {"asinh", "asinh()"}, {"atan", "atan()"}, {"atanh", "atanh()"},
    {"binomcdf", "binomcdf(,,)"}, {"binompdf", "binompdf(,,)"},
    {"chi2cdf", "chi2cdf(,,)"}, {"chi2pdf", "chi2pdf(,)"}, {"conj", "conj()"},
    {"cos", "cos()"}, {"cosh", "cosh()"}, {"e", "e"}, {"Fcdf", "Fcdf(,,,)"},
    {"fMax", "fMax(,,,)"}, {"fMin", "fMin(,,,)"}, {"fnInt", "fnInt(,,,)"},
    {"fPart", "fPart()"}, {"Fpdf", "Fpdf(,,)"}, {"gcd", "gcd(,)"},
    {"geometcdf", "geometcdf(,)"}, {"geometpdf", "geometpdf(,)"},
    {"i", "i"}, {"imag", "imag()"}, {"int", "int()"},
    {"invBinom", "invBinom(,,)"}, {"invNorm", "invNorm(,0,1)"}, {"invT", "invT(,)"},
    {"iPart", "iPart()"}, {"lcm", "lcm(,)"}, {"ln", "ln()"}, {"log", "log()"},
    {"logBASE", "logBASE(,)"}, {"max", "max(,)"}, {"min", "min(,)"},
    {"nCr", "nCr(,)"}, {"nDeriv", "nDeriv(,,)"},
    {"normalcdf", "normalcdf(,,0,1)"}, {"normalpdf", "normalpdf(,0,1)"},
    {"not", "not()"}, {"nPr", "nPr(,)"}, {"or", " or "}, {"pi", "pi"},
    {"piecewise", "piecewise(,,,)"}, {"poissoncdf", "poissoncdf(,)"},
    {"poissonpdf", "poissonpdf(,)"}, {"rand", "rand"}, {"randBin", "randBin(,)"},
    {"randInt", "randInt(,)"}, {"randNorm", "randNorm(,)"}, {"real", "real()"},
    {"remainder", "remainder(,)"}, {"root", "root()()"}, {"round", "round(,)"},
    {"sin", "sin()"}, {"sinh", "sinh()"}, {"sqrt", "sqrt()"}, {"sum", "sum(,,,)"}, {"tan", "tan()"}, {"tanh", "tanh()"},
    {"tcdf", "tcdf(,,)"}, {"tpdf", "tpdf(,)"}, {"xor", " xor "},
    {"! factorial", "!"}, {"== equal", "=="}, {"!= not equal", "!="},
    {"> greater than", ">"}, {">= greater or equal", ">="},
    {"< less than", "<"}, {"<= less or equal", "<="},
};
constexpr int entry_count = int(sizeof(entries) / sizeof(entries[0]));
static_assert(entry_count == 75, "approved Catalog inventory count");
bool contains(const char* haystack, const char* needle) {
    for (const char* start = haystack; ; ++start) {
        const char* h = start;
        const char* n = needle;
        while (*h && *n && std::tolower(static_cast<unsigned char>(*h)) == std::tolower(static_cast<unsigned char>(*n))) { ++h; ++n; }
        if (!*n) return true;
        if (!*start) return false;
    }
}
const Entry& find_entry(const char* name) {
    for (const Entry& entry : entries) if (std::strcmp(entry.name, name) == 0) return entry;
    check(false, "fixture names an approved Catalog entry");
    return entries[0];
}
int inner_cursor(const Entry& entry) {
    const char* open = std::strchr(entry.inserted, '(');
    return open ? int(open - entry.inserted) + 1 : int(std::strlen(entry.inserted));
}
void choose(const char* filter, const char* name, bool physical = false, bool insert = true) {
    open_catalog(); query(filter, physical);
    bool found = false;
    for (const Entry& entry : entries) {
        if (!contains(entry.name, filter)) continue;
        if (std::strcmp(entry.name, name) == 0) { found = true; break; }
        press(Key::Down);
    }
    check(found, "named command is in the expected filtered inventory");
    if (insert) press(Key::Enter);
}

void inventory_and_navigation() {
    section = "inventory, ordering and bounded navigation";
    for (int i = 0; i < entry_count; ++i) {
        fresh(); type("42"); press(Key::Left); open_catalog(); repeat(Key::Down, i);
        render();
        if (i == 0) save_frame("catalog-first-page");
        if (i == entry_count - 1) save_frame("catalog-last-page-comparisons");
        press(Key::Enter);
        char expected[kExpressionCapacity]{};
        std::snprintf(expected, sizeof(expected), "4%s2", entries[i].inserted);
        const Draft after = draft(Screen::Home);
        check(calc_screen() == Screen::Home && std::strcmp(after.text, expected) == 0,
              "every approved ordered entry inserts its existing template into the middle draft");
        check(after.cursor == 1 + inner_cursor(entries[i]), "the selected template uses its original argument cursor");
    }
    fresh(); open_catalog(); render(); std::memcpy(reference, display.pixels, sizeof(reference));
    press(Key::Up); press(Key::Down); render();
    check(std::memcmp(reference, display.pixels, sizeof(reference)) == 0, "Up wraps to the final item and Down wraps to the first");
    repeat(Key::Down, entry_count); render();
    check(std::memcmp(reference, display.pixels, sizeof(reference)) == 0, "one full inventory of Down presses cycles to the start");
    press(Key::Left); press(Key::Enter);
    check(std::strcmp(calc_debug_home_expression(), "abs()") == 0, "Left at the first item clamps instead of wrapping");

    fresh(); open_catalog(); press(Key::Right); press(Key::Enter); const Draft page = draft(Screen::Home);
    fresh(); open_catalog(); repeat(Key::Down, 9); press(Key::Enter);
    check(same_draft(page, draft(Screen::Home)) && std::strcmp(page.text, "atanh()") == 0,
          "Right advances exactly nine rows");
    fresh(); open_catalog(); repeat(Key::Right, 20); render(); press(Key::Enter);
    check(std::strcmp(calc_debug_home_expression(), "<=") == 0, "Right clamps at the final partial page");
    fresh(); open_catalog(); repeat(Key::Down, 15); press(Key::Left); press(Key::Enter);
    check(std::strcmp(calc_debug_home_expression(), "asin()") == 0, "Left subtracts exactly nine filtered rows");

    fresh(); open_catalog(); query("cdf"); render(); save_frame("catalog-cdf-substring");
    std::memcpy(reference, display.pixels, sizeof(reference));
    press(Key::Up); press(Key::Down); render();
    check(std::memcmp(reference, display.pixels, sizeof(reference)) == 0, "filtered results wrap independently of the full inventory");
    press(Key::Right); press(Key::Enter);
    check(std::strcmp(calc_debug_home_expression(), "tcdf(,,)") == 0, "a short filtered page clamps at its last match");
    for (const char* name : {"e", "int", "sqrt"}) {
        fresh(); choose(name, name, false, false); render();
        char screenshot[64]{};
        std::snprintf(screenshot, sizeof(screenshot), "catalog-help-%s", name);
        save_frame(screenshot);
        press(Key::Clear);
    }
}

void query_input_and_limits() {
    section = "physical alpha search, substring matching and query bounds";
    for (int letter = 0; letter < 26; ++letter) {
        fresh(); open_catalog(); press(physical_letters[letter]); render();
        std::memcpy(reference, display.pixels, sizeof(reference));
        fresh(); open_catalog(); press(static_cast<Key>(int(Key::LetterA) + letter)); render();
        check(std::memcmp(reference, display.pixels, sizeof(reference)) == 0,
              "automatic physical alpha and semantic A-Z produce identical queries/results");
    }
    fresh(); open_catalog(); press(Key::X); render();
    std::memcpy(reference, display.pixels, sizeof(reference));
    fresh(); open_catalog(); press(Key::LetterX); render();
    check(std::memcmp(reference, display.pixels, sizeof(reference)) == 0,
          "the physical X variable key filters exactly like semantic LetterX");
    fresh(); choose("oMcDf", "binomcdf", true);
    check(std::strcmp(calc_debug_home_expression(), "binomcdf(,,)") == 0,
          "an interior substring finds the mixed-case command using automatic physical letters");
    fresh(); choose("cHi2pDf", "chi2pdf", true);
    check(std::strcmp(calc_debug_home_expression(), "chi2pdf(,)") == 0,
          "Second + 2 enters a digit while ordinary alpha digit keys still type letters");
    fresh(); choose("LoGbAsE", "logBASE");
    check(std::strcmp(calc_debug_home_expression(), "logBASE(,)") == 0,
          "searching ignores the displayed command's letter case");

    fresh(); type("42"); press(Key::Left); const Draft before = draft(Screen::Home);
    open_catalog(); query("zzzzzzzzzzzzzzzz"); render(); save_frame("catalog-full-query-no-matches");
    std::memcpy(reference, display.pixels, sizeof(reference));
    query("a"); render();
    check(std::memcmp(reference, display.pixels, sizeof(reference)) == 0, "the seventeenth query character is dropped without altering the display");
    press(Key::Enter); press(Key::Up); press(Key::Down); press(Key::Left); press(Key::Right); render();
    check(calc_screen() == Screen::MathMenu && same_draft(before, draft(Screen::Home)) &&
          std::memcmp(reference, display.pixels, sizeof(reference)) == 0,
          "no-match Enter and list navigation preserve the query and underlying draft");
    repeat(Key::Delete, 8); repeat(Key::Back, 8); render();
    std::memcpy(reference, display.pixels, sizeof(reference));
    press(Key::Back); press(Key::Delete); render();
    check(calc_screen() == Screen::MathMenu && std::memcmp(reference, display.pixels, sizeof(reference)) == 0,
          "Back/Delete remove one query character and remain in Catalog when empty");
    query("normal"); press(Key::Second); press(Key::Digit0); render();
    check(std::memcmp(reference, display.pixels, sizeof(reference)) == 0, "Second + 0 clears the query and resets selection");
    query("cdf"); repeat(Key::Down, 4); query("x"); press(Key::Back); press(Key::Enter);
    check(std::strcmp(calc_debug_home_expression(), "4binomcdf(,,)2") == 0,
          "query edits reset the selected row to the first restored match");

    for (const char* absent : {"randIntNoRep", "Rect", "Polar", "Solver", "DEC", "MODE"}) {
        fresh(); type("42"); const Draft unchanged = draft(Screen::Home);
        open_catalog(); query(absent); press(Key::Enter);
        check(calc_screen() == Screen::MathMenu && same_draft(unchanged, draft(Screen::Home)),
              "unimplemented conversions, generators and navigation actions are absent from Catalog");
        press(Key::Clear);
    }
}

void cancellation_routing_and_capacity() {
    section = "four editor destinations, cancellation and atomic capacity";
    for (Screen editor : {Screen::Home, Screen::YEquals, Screen::Statistics, Screen::Solver}) {
        fresh(); type("17"); press(Key::Enter);
        if (editor != Screen::Home) type("98");
        open_editor(editor); type("42"); press(Key::Left);
        const Draft before = draft(editor);
        for (const char* filter : {"", "cdf", "zzzz"}) {
            open_catalog(); query(filter); press(Key::Clear);
            check(calc_screen() == editor && same_draft(before, draft(editor)) && answer() == 17,
                  "Clear always cancels Catalog without editing bytes/cursor or Ans");
        }
        open_catalog(); query("normal"); press(Key::Second); press(Key::Math); press(Key::Digit1);
        const Draft test = draft(editor);
        check(calc_screen() == editor && std::strcmp(test.text, "4==2") == 0,
              "Second + Math switches to TEST and retains the Catalog insertion destination");
        open_catalog(); press(Key::Second); press(Key::Vars); press(Key::Digit1);
        check(calc_screen() == editor && std::strcmp(draft(editor).text, "4==normalpdf(,0,1)2") == 0,
              "Second + Vars switches to DISTR and retains the original insertion destination");

        for (const char* name : {"abs", "normalcdf", "piecewise", "and"}) {
            const Entry& entry = find_entry(name);
            for (int over : {0, 1}) {
                fresh(); open_editor(editor);
                const int length = kExpressionCapacity - 1 - int(std::strlen(entry.inserted)) + over;
                repeat(Key::Digit1, length); repeat(Key::Left, length - length / 2);
                const Draft original = draft(editor);
                choose(name, name);
                if (over != 0) {
                    check(calc_screen() == Screen::MathMenu && same_draft(original, draft(editor)),
                          "insufficient capacity keeps Catalog open and preserves the exact original draft/cursor");
                    render();
                    if (editor == Screen::Home && std::strcmp(name, "normalcdf") == 0) save_frame("catalog-capacity-status");
                    press(Key::Enter); press(Key::Clear);
                    check(calc_screen() == editor && same_draft(original, draft(editor)),
                          "retry and Clear recover safely from a rejected whole template");
                } else {
                    char expected[kExpressionCapacity]{};
                    std::memcpy(expected, original.text, std::size_t(original.cursor));
                    std::strcat(expected, entry.inserted); std::strcat(expected, original.text + original.cursor);
                    const Draft complete = draft(editor);
                    check(calc_screen() == editor && std::strcmp(complete.text, expected) == 0 &&
                          complete.cursor == original.cursor + inner_cursor(entry),
                          "an exactly fitting template inserts atomically into its original editor");
                    open_catalog(); query("rand"); save(); restore();
                    check(calc_screen() == editor && same_draft(complete, draft(editor)),
                          "a full-capacity draft survives restart while the transient Catalog is open");
                }
                render();
            }
        }
    }
    struct Route { Key key; Screen screen; };
    for (const Route route : {Route{Key::Home, Screen::Home}, {Key::YEquals, Screen::YEquals},
                             {Key::Window, Screen::Window}, {Key::Graph, Screen::Graph},
                             {Key::Table, Screen::Table}, {Key::Mode, Screen::Settings},
                             {Key::Stat, Screen::Statistics}, {Key::About, Screen::About}}) {
        fresh(); type("42"); open_catalog(); query("cdf"); press(route.key);
        check(calc_screen() == route.screen && std::strcmp(calc_debug_home_expression(), "42") == 0,
              "global screen shortcuts still navigate while preserving the Home draft");
        render();
    }
    fresh(); press(Key::Stat);
    for (int row = 0; row < kListCapacity; ++row) { press(Key::Digit1); press(Key::Enter); }
    press(Key::Second); press(Key::Digit0); render(); save();
    check(calc_screen() == Screen::Statistics && calc_debug_list(0)->count == kListCapacity,
          "Catalog rejects a full-list append row without creating an invalid Statistics editor");
    press(Key::Up); choose("abs", "abs"); press(Key::Clear); press(Key::Home);
    check(calc_screen() == Screen::Home, "a full-list rejection remains recoverable through an existing row");
}

void unfinished_drafts_and_evaluation() {
    section = "unfinished templates, restart, evaluation and editor round trips";
    for (Screen editor : {Screen::Home, Screen::YEquals, Screen::Statistics, Screen::Solver}) {
        fresh(); type("17"); press(Key::Enter);
        if (editor != Screen::Home) type("98");
        open_editor(editor); choose("deriv", "nDeriv", true);
        type("T*T"); press(Key::Right); type("T"); press(Key::Right);
        const Draft incomplete = draft(editor);
        check(std::strcmp(incomplete.text, "nDeriv(T*T,T,)") == 0,
              "a Catalog numerical template keeps its standard field navigation");
        open_catalog(); query("poisson"); press(Key::Down); save(); restore();
        check(calc_screen() == editor && same_draft(incomplete, draft(editor)),
              "restart discards the transient query and restores the incomplete editor and insertion point");
        type(editor == Screen::YEquals || editor == Screen::Solver ? "X" : "2");
        press(Key::Comma); type(".01"); press(Key::Right);
        if (editor == Screen::Solver) type("-4");
        const Draft complete = draft(editor);
        render();
        if (editor == Screen::Home) save_frame("catalog-restored-derivative");
        if (editor == Screen::Home) {
            press(Key::Enter);
            check(calc_debug_home_expression()[0] == '\0' && near(answer(), 4),
                  "a completed Catalog template evaluates and publishes the expected Home answer");
        } else if (editor == Screen::Statistics) {
            press(Key::Enter);
            check(calc_debug_list(0)->count == 1 && near(calc_debug_list(0)->values[0], 4) && answer() == 17,
                  "the restored Statistics template commits one value without changing Home Ans");
        } else if (editor == Screen::Solver) {
            press(Key::Enter); render(); save_frame("catalog-solver-result");
            check(near(answer(), 2), "Solver uses the restored Catalog command and retains outer-variable scope");
        } else {
            press(Key::Graph); render(); save_frame("catalog-parameterized-graph");
            for (int px : {112, 160, 208}) {
                const int py = int(std::lround(239.0 - 221.0 * (2.0 * px / 319.0 - .5)));
                int curve = 0;
                for (int y = py - 3; y <= py + 3; ++y) for (int x = px - 2; x <= px + 2; ++x)
                    curve += display.pixels[y * kLcdWidth + x] == Color(0xf800);
                check(curve != 0, "a Catalog-derived parameterized graph passes through the expected Y=2X positions");
            }
            press(Key::Second); press(Key::Graph); render(); save_frame("catalog-parameterized-table");
            press(Key::YEquals);
            check(same_draft(complete, draft(editor)) && answer() == 17,
                  "graph/table/editor round trips preserve the Catalog expression, cursor and Ans");
        }
        if (editor != Screen::Home) check(std::strcmp(calc_debug_home_expression(), "98") == 0,
                                        "Catalog editing leaves the independent Home draft intact");
    }

    fresh(); choose("normalcdf", "normalcdf"); type("-1"); press(Key::Right); type("1"); press(Key::Enter);
    check(calc_debug_home_expression()[0] == '\0' && near(answer(), .6826894921370859),
          "a distribution selected by search retains default mean/sigma and evaluates normally");
    fresh(); choose("piecewise", "piecewise"); type("1/0"); press(Key::Right); type("0");
    press(Key::Right); type("2"); press(Key::Right); type("1"); press(Key::Enter);
    check(calc_debug_home_expression()[0] == '\0' && answer() == 2,
          "the Catalog piecewise template retains value/test order and lazy branch evaluation");
    fresh(); type("1"); choose("and", "and"); type("0"); press(Key::Enter);
    check(calc_debug_home_expression()[0] == '\0' && answer() == 0,
          "a searched Boolean operator includes the spaces required for ordinary parsing");
    fresh(); type("7"); press(Key::Enter); choose("abs", "abs"); type("1/0");
    const Draft invalid = draft(Screen::Home);
    press(Key::Enter); render(); save_frame("catalog-domain-recovery-draft");
    check(same_draft(invalid, draft(Screen::Home)) && answer() == 7,
          "evaluation failure leaves the selected template fully editable and preserves previous Ans");
    press(Key::Delete); type("2"); press(Key::Enter);
    check(calc_debug_home_expression()[0] == '\0' && near(answer(), .5), "repairing the argument in place evaluates without reopening Catalog");
}
}  // namespace

int main(int argc, char** argv) {
    if (argc > 1) output_directory = argv[1];
    inventory_and_navigation();
    query_input_and_limits();
    cancellation_routing_and_capacity();
    unfinished_drafts_and_evaluation();
    std::printf("Independent Catalog UI review: %d checks, %d failures (%s)\n", checks, failures,
                sizeof(CalcReal) == sizeof(float) ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
