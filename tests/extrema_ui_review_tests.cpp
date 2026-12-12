#include "calc/calculator.hpp"
#include "calc/number_format.hpp"
#include "calc/statistics.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>

// Independent fMin/fMax UI review: all expressions are entered through actual
// calculator keys. Session-v1 is observed through the public storage callback;
// no calculator implementation state or editor setter is used.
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
    if (!condition && ++failures <= 40) std::printf("FAIL [%s]: %s\n", section, message);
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
    std::fill(std::begin(display.before), std::end(display.before), Color(0x5aa5));
    std::fill(std::begin(display.after), std::end(display.after), Color(0x5aa5));
    calc_init(platform);
}
void render() {
    calc_render();
    const auto intact = [](Color value) { return value == Color(0x5aa5); };
    check(std::all_of(std::begin(display.before), std::end(display.before), intact) &&
          std::all_of(std::begin(display.after), std::end(display.after), intact),
          "extremum rendering preserves framebuffer guards");
    check(!calc_needs_render(), "rendering consumes the dirty state");
}
void save() {
    const PersistenceStatus status = calc_save_state();
    check(status == PersistenceStatus::Saved || status == PersistenceStatus::Unchanged,
          "extremum editor state is serializable");
}
void restore() {
    calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::Restored, "extremum session restores successfully");
}
void save_frame(const char* name) {
    if (output_directory == nullptr) return;
    char path[512]{};
    std::snprintf(path, sizeof(path), "%s/%s.ppm", output_directory, name);
    std::FILE* file = std::fopen(path, "wb");
    check(file != nullptr, "review screenshot opens");
    if (!file) return;
    std::fprintf(file, "P6\n320 240\n255\n");
    for (Color pixel : display.pixels) {
        const unsigned char rgb[] = {static_cast<unsigned char>(((pixel >> 11) & 31) * 255 / 31),
                                    static_cast<unsigned char>(((pixel >> 5) & 63) * 255 / 63),
                                    static_cast<unsigned char>((pixel & 31) * 255 / 31)};
        std::fwrite(rgb, 1, sizeof(rgb), file);
    }
    check(std::fclose(file) == 0, "review screenshot completes");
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
std::size_t editor_offset(Screen editor) {
    if (editor == Screen::Home) return kHomeOffset;
    if (editor == Screen::YEquals) return kYOffset;
    const std::size_t solver = payload_end() - (97 + 1 + 3 * (kNumberBufferCapacity + 1) + 1);
    return editor == Screen::Solver ? solver : solver - 97;
}
struct Draft { char text[kExpressionCapacity]; int cursor; };
Draft draft(Screen editor) {
    save();
    Draft result{};
    const std::size_t offset = editor_offset(editor);
    check(offset + kExpressionCapacity < sizeof(record), "serialized editor stays inside session record");
    if (offset + kExpressionCapacity >= sizeof(record)) return result;
    const unsigned length = record[offset];
    check(length < kExpressionCapacity, "serialized editor length is bounded");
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
CalcReal saved_answer() {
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
bool latest_error_is(const char* text) {
    save();
    const std::size_t length = std::strlen(text);
    return record[kHistoryOffset + 160] == 1 && record[kHistoryOffset + 96] == length &&
           std::memcmp(record + kHistoryOffset + 97, text, length) == 0;
}

bool near(CalcReal actual, double expected, double tolerance = 1e-5) {
    // Keep the ordinary default checks at the approved absolute x target.
    // The small slack only covers fixture/result rounding at the boundary.
    return std::isfinite(actual) && std::fabs(double(actual) - expected) <= 1.1 * tolerance;
}

void type(const char* text) {
    for (const char* p = text; *p != '\0'; ++p) {
        if (std::strncmp(p, "rand", 4) == 0) {
            press(Key::Math); repeat(Key::Right, 3); press(Key::Digit1); p += 3;
        } else if (*p >= '0' && *p <= '9') press(static_cast<Key>(static_cast<int>(Key::Digit0) + *p - '0'));
        else if (*p == 'X') press(Key::X);
        else if (*p == 'T') { press(Key::Alpha); press(Key::Digit4); }
        else if (*p == 'A') { press(Key::Alpha); press(Key::Math); }
        else if (*p == 'i') { press(Key::Alpha); press(Key::Dot); }
        else if (*p == '.') press(Key::Dot);
        else if (*p == '+') press(Key::Add);
        else if (*p == '-') press(Key::Subtract);
        else if (*p == '*') press(Key::Multiply);
        else if (*p == '/') press(Key::Divide);
        else if (*p == ',') press(Key::Comma);
        else if (*p == '=') press(Key::Equal);
        else if (*p == '(') press(Key::LParen);
        else if (*p == ')') press(Key::RParen);
        else check(false, "fixture uses only supported physical keys");
    }
}
void open_editor(Screen editor) {
    if (editor == Screen::YEquals) press(Key::YEquals);
    else if (editor == Screen::Statistics) press(Key::Stat);
    else if (editor == Screen::Solver) { press(Key::Math); press(Key::Alpha); press(Key::Program); }
    check(calc_screen() == editor, "existing physical keys reach the requested editor");
}
void insert_extremum(bool maximum) {
    press(Key::Math); press(maximum ? Key::Digit7 : Key::Digit6);
}
void fill_extremum(bool maximum, const char* body, const char* variable, const char* lower,
                   const char* upper, const char* tolerance = nullptr) {
    insert_extremum(maximum);
    type(body); press(Key::Right); type(variable); press(Key::Right);
    type(lower); press(Key::Right); type(upper);
    if (tolerance != nullptr) { press(Key::Comma); type(tolerance); }
}
const char* ordinary_body(bool maximum) {
    return maximum ? "0-(X-1)*(X-1)" : "(X-2)*(X-2)";
}
const char* parameter_body(bool maximum) {
    return maximum ? "0-(T-X)*(T-X)" : "(T-X)*(T-X)";
}

void menu_and_template() {
    section = "MATH 6/7 help, four-field templates and optional tolerance";
    for (bool maximum : {false, true}) {
        fresh(); type("42"); press(Key::Left);
        const Draft before = draft(Screen::Home);
        press(Key::Math); render();
        std::memcpy(reference, display.pixels, sizeof(reference));
        repeat(Key::Down, maximum ? 6 : 5); render();
        save_frame(maximum ? "fmax-menu-help" : "fmin-menu-help");
        int changed = 0;
        for (int y = 202; y < 230; ++y) for (int x = 0; x < kLcdWidth; ++x)
            changed += display.pixels[y * kLcdWidth + x] != reference[y * kLcdWidth + x];
        check(changed > 40, "selecting the extremum command displays signature and location/tolerance help");
        press(Key::Clear);
        check(calc_screen() == Screen::Home && same_draft(before, draft(Screen::Home)),
              "canceling extremum help preserves the draft and middle insertion point");

        fresh(); insert_extremum(maximum);
        check(std::strcmp(calc_debug_home_expression(), maximum ? "fMax(,,,)" : "fMin(,,,)") == 0 &&
              calc_debug_home_cursor() == 5,
              "MATH 6/7 retain four fields and start in the objective body");
        press(Key::X); press(Key::Square); press(Key::Right); type("X");
        press(Key::Right); type("-5"); press(Key::Right); type("5");
        check(std::strcmp(calc_debug_home_expression(), maximum ? "fMax(X^(2),X,-5,5)" : "fMin(X^(2),X,-5,5)") == 0,
              "Square followed by Right leaves the power and crosses the first field separator");
        press(Key::Comma); type(".0001");
        check(std::strcmp(calc_debug_home_expression(), maximum ? "fMax(X^(2),X,-5,5,.0001)" : "fMin(X^(2),X,-5,5,.0001)") == 0,
              "a comma inside the closing parenthesis appends the optional fifth argument");
        const Draft complete = draft(Screen::Home);
        press(Key::Left); press(Key::Right);
        check(same_draft(complete, draft(Screen::Home)), "navigation within the tolerance round-trips the source cursor");
        render();
        if (!maximum) save_frame("fmin-five-arguments");
        std::memcpy(reference, display.pixels, sizeof(reference));
        now += 500; calc_tick(); render();
        check(std::memcmp(reference, display.pixels, sizeof(reference)) != 0,
              "the fifth argument has a visible blinking insertion cursor");
    }
}

void saved_incomplete_drafts(bool drafts_only) {
    section = "unfinished tolerance, four editors, parameterized graph and Solver";
    for (bool maximum : {false, true}) {
        for (Screen editor : {Screen::Home, Screen::YEquals, Screen::Statistics, Screen::Solver}) {
            fresh(); type("17"); press(Key::Enter);
            if (editor != Screen::Home) type("42");
            open_editor(editor);
            const bool parameterized = editor == Screen::YEquals || editor == Screen::Solver;
            fill_extremum(maximum, parameterized ? parameter_body(maximum) : ordinary_body(maximum),
                          parameterized ? "T" : "X", parameterized ? "X-1" : "-5", parameterized ? "X+1" : "5", "");
            const Draft before = draft(editor);
            char expected[kExpressionCapacity]{};
            std::snprintf(expected, sizeof(expected), "%s(%s,%s,%s,%s,)", maximum ? "fMax" : "fMin",
                          parameterized ? parameter_body(maximum) : ordinary_body(maximum),
                          parameterized ? "T" : "X", parameterized ? "X-1" : "-5", parameterized ? "X+1" : "5");
            check(std::strcmp(before.text, expected) == 0 && before.cursor == int(std::strlen(expected)) - 1,
                  "an unfinished fifth argument retains the complete objective, bounds and insertion position");
            press(Key::Math); save(); restore();
            check(calc_screen() == editor && same_draft(before, draft(editor)) && saved_answer() == 17,
                  "restart from Math restores the editor, unfinished tolerance, exact cursor and Ans");
            render();
            if (!maximum && editor == Screen::Solver) save_frame("fmin-restored-solver-draft");
            type(".0001");
            const Draft complete = draft(editor);
            check(std::strstr(complete.text, ",.0001)") != nullptr,
                  "typing after restart resumes inside the optional tolerance");
            if (editor != Screen::Home)
                check(std::strcmp(calc_debug_home_expression(), "42") == 0,
                      "the independent Home draft survives non-Home extremum editing");
            if (drafts_only) continue;

            if (editor == Screen::Home) {
                press(Key::Enter);
                check(calc_debug_home_expression()[0] == '\0' && near(saved_answer(), maximum ? 1 : 2, .0001),
                      "the restored Home command publishes the extremum location, not the objective value");
            } else if (editor == Screen::Statistics) {
                press(Key::Enter);
                const NumericList* list = calc_debug_list(0);
                check(list != nullptr && list->count == 1 && near(list->values[0], maximum ? 1 : 2, .0001),
                      "the restored Statistics command commits one finite extremum location");
                check(saved_answer() == 17, "Statistics extremum evaluation preserves Home Ans");
            } else if (editor == Screen::Solver) {
                press(Key::Right); type("-3"); press(Key::Enter);
                check(near(saved_answer(), 3, .0001), "Solver searches the outer X while the extremum command scopes its T variable");
                render();
                if (!maximum) save_frame("fmin-solver-result");
            } else {
                press(Key::Graph); render();
                if (!maximum) save_frame("fmin-parameterized-graph");
                int left = 0, right = 0;
                for (int y = 20; y < kLcdHeight; ++y) for (int x = 0; x < kLcdWidth; ++x) {
                    if (display.pixels[y * kLcdWidth + x] != Color(0xf800)) continue;
                    if (x < 155) ++left;
                    if (x > 164) ++right;
                }
                check(left > 40 && right > 40 && calc_debug_last_graph_evaluations() > 0,
                      "the parameterized extremum command draws Y=X through the generic graph route");
                for (int px : {80, 160, 240}) {
                    // The fresh [-10,10] window maps Y=X to this diagonal.
                    // A constant result from losing the outer X scope must
                    // not pass merely because it draws across both sides.
                    const int py = int(std::lround(239.0 - 221.0 * px / 319.0));
                    int near_line = 0;
                    for (int y = py - 3; y <= py + 3; ++y)
                        for (int x = px - 2; x <= px + 2; ++x)
                            near_line += display.pixels[y * kLcdWidth + x] == Color(0xf800);
                    check(near_line != 0, "the parameterized graph passes through the expected Y=X positions");
                }
                render();
                check(calc_debug_last_graph_evaluations() == 0, "the unchanged extremum graph reuses cached samples");
                press(Key::Second); press(Key::Graph); render();
                check(calc_screen() == Screen::Table, "the physical 2ND GRAPH shortcut reaches the parameterized table");
                if (!maximum) save_frame("fmin-parameterized-table");
                press(Key::YEquals);
                check(same_draft(complete, draft(editor)), "graph/table/editor round trips preserve extremum text and cursor");
                check(saved_answer() == 17, "readonly graph and table extremum evaluations preserve Home Ans");
            }
        }
    }
}

void ordinary_results() {
    section = "default-tolerance minimum and maximum locations";
    for (bool maximum : {false, true}) {
        fresh(); fill_extremum(maximum, ordinary_body(maximum), "X", "-5", "5");
        press(Key::Enter); render();
        check(calc_debug_home_expression()[0] == '\0' && near(saved_answer(), maximum ? 1 : 2),
              "the four-argument default returns x=2 or x=1 rather than the zero objective value");
        save_frame(maximum ? "fmax-default-result" : "fmin-default-result");
    }
}

void once_only_bounds_and_rollback() {
    section = "once-only bounds and failed transaction rollback";
    fresh(); type("A=0"); press(Key::Enter); type("7"); press(Key::Enter);
    fill_extremum(false, ordinary_body(false), "X", "A=A+1", "5");
    press(Key::Enter);
    check(calc_debug_home_expression()[0] == '\0' && near(saved_answer(), 2),
          "a stored lower-bound expression evaluates once before searching a pure objective");
    type("A"); press(Key::Enter);
    check(saved_answer() == 1, "the successful search commits exactly one lower-bound assignment");

    fresh(); type("A=0"); press(Key::Enter); type("7"); press(Key::Enter);
    fill_extremum(false, ordinary_body(false), "X", "A=A+1", "5", "0");
    const Draft before = draft(Screen::Home);
    press(Key::Enter);
    check(same_draft(before, draft(Screen::Home)) && saved_answer() == 7 && latest_error_is("DOMAIN"),
          "a tolerance failure preserves the editor and previous Ans after evaluating its lower bound");
    press(Key::Clear); type("A"); press(Key::Enter);
    check(saved_answer() == 0, "a failed search rolls back its one-time bound assignment");
}

void error_recovery() {
    section = "invalid tolerance, strict real values, purity and editable errors";
    for (bool maximum : {false, true}) {
        for (const char* tolerance : {"0", "-.01", "i"}) {
            fresh(); type("7"); press(Key::Enter);
            fill_extremum(maximum, ordinary_body(maximum), "X", "-5", "5", tolerance);
            const Draft before = draft(Screen::Home);
            press(Key::Enter); render();
            check(same_draft(before, draft(Screen::Home)) && saved_answer() == 7 && latest_error_is("DOMAIN"),
                  "invalid tolerance reports DOMAIN and preserves the full draft, cursor and previous Ans");
            if (!maximum && std::strcmp(tolerance, "0") == 0) save_frame("fmin-invalid-tolerance");
            repeat(Key::Delete, int(std::strlen(tolerance))); type(".0001"); press(Key::Enter);
            check(calc_debug_home_expression()[0] == '\0' && near(saved_answer(), maximum ? 1 : 2, .0001),
                  "repairing tolerance in place immediately permits reevaluation");
        }
    }
    struct ErrorCase { const char* body; const char* lower; const char* upper; const char* error; };
    const ErrorCase errors[] = {
        {"X*X+i", "-5", "5", "DOMAIN"}, {"X*X", "-5", "i", "DOMAIN"},
        {"X*X", "5", "-5", "DOMAIN"}, {"X*X", "5", "5", "DOMAIN"},
        {"1/0", "-5", "5", "DIV ZERO"}, {"A=X", "-5", "5", "ASSIGN"},
        {"rand", "-5", "5", "DOMAIN"},
    };
    for (const ErrorCase& fixture : errors) {
        fresh(); type("A=3"); press(Key::Enter); type("7"); press(Key::Enter);
        fill_extremum(false, fixture.body, "X", fixture.lower, fixture.upper);
        const Draft before = draft(Screen::Home);
        press(Key::Enter); render();
        check(same_draft(before, draft(Screen::Home)) && saved_answer() == 7 && latest_error_is(fixture.error),
              "invalid bounds, objective or purity retain their policy error and exact editable state");
        press(Key::Clear); type("A"); press(Key::Enter);
        check(calc_debug_home_expression()[0] == '\0' && saved_answer() == 3,
              "a rejected search leaves stored variables unchanged and ordinary evaluation usable");
    }
    fresh(); type("7"); press(Key::Enter);
    const char* too_tight = ".00000000000000000001";
    fill_extremum(false, ordinary_body(false), "X", "-5", "5", too_tight);
    const Draft tight = draft(Screen::Home);
    press(Key::Enter); render(); save_frame("fmin-unresolved-tolerance");
    check(same_draft(tight, draft(Screen::Home)) && saved_answer() == 7 && latest_error_is("NO CONVERGE"),
          "an unrepresentable interior uncertainty reports NO CONVERGE without silently widening tolerance");
    repeat(Key::Delete, int(std::strlen(too_tight))); type(".0001"); press(Key::Enter);
    check(calc_debug_home_expression()[0] == '\0' && near(saved_answer(), 2, .0001),
          "relaxing the unresolved tolerance in place allows the search to recover");

    fresh(); type("17"); press(Key::Enter); press(Key::Stat);
    fill_extremum(true, ordinary_body(true), "X", "-5", "5", "0");
    const Draft before = draft(Screen::Statistics);
    press(Key::Enter); render(); save_frame("fmax-statistics-domain-error");
    check(same_draft(before, draft(Screen::Statistics)) && calc_debug_list(0)->count == 0 && saved_answer() == 17,
          "a rejected Statistics search preserves the list, draft and Home Ans");
    press(Key::Delete); type(".0001"); press(Key::Enter);
    check(calc_debug_list(0)->count == 1 && near(calc_debug_list(0)->values[0], 1, .0001),
          "repairing the Statistics tolerance commits exactly one extremum location");
}
}  // namespace

int main(int argc, char** argv) {
    bool drafts_only = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--drafts-only") == 0) drafts_only = true;
        else output_directory = argv[i];
    }
    menu_and_template();
    saved_incomplete_drafts(drafts_only);
    if (!drafts_only) { ordinary_results(); once_only_bounds_and_rollback(); error_recovery(); }
    std::printf("Independent extrema UI review: %d checks, %d failures (%s)\n", checks, failures,
                sizeof(CalcReal) == sizeof(float) ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
