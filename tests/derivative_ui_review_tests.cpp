#include "calc/calculator.hpp"
#include "calc/number_format.hpp"
#include "calc/statistics.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>

// Independent nDeriv UI review: all expressions are entered through actual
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
          "nDeriv rendering preserves framebuffer guards");
    check(!calc_needs_render(), "rendering consumes the dirty state");
}
void save() {
    const PersistenceStatus status = calc_save_state();
    check(status == PersistenceStatus::Saved || status == PersistenceStatus::Unchanged,
          "nDeriv editor state is serializable");
}
void restore() {
    calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::Restored, "nDeriv session restores successfully");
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
bool near(CalcReal actual, double expected) {
    const double tolerance = sizeof(CalcReal) == sizeof(float) ? 2e-5 : 2e-8;
    return std::isfinite(actual) && std::fabs(double(actual) - expected) <=
           tolerance * std::max(1.0, std::fabs(expected));
}
bool near_adaptive(CalcReal actual, double expected) {
    // The automatic mode has an explicit precision-dependent target. Keep
    // fixed-step checks separate so they still distinguish a requested secant.
    const double tau = sizeof(CalcReal) == sizeof(float) ? 1e-3 : 1e-8;
    const double target = tau * std::max(1.0, std::fabs(double(actual)));
    return std::isfinite(actual) && std::fabs(double(actual) - expected) <= 1.05 * target;
}

void type(const char* text) {
    for (const char* p = text; *p != '\0'; ++p) {
        if (std::strncmp(p, "abs(", 4) == 0) {
            press(Key::Math); press(Key::Right); press(Key::Digit1); p += 3;
        } else if (std::strncmp(p, "rand", 4) == 0) {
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
void fill_derivative(const char* body, const char* variable, const char* point, const char* step = nullptr) {
    press(Key::Math); press(Key::Digit8);
    type(body); press(Key::Right); type(variable); press(Key::Right); type(point);
    if (step != nullptr) { press(Key::Comma); type(step); }
}

void menu_and_template() {
    section = "Math 8 help and template";
    fresh(); type("42"); press(Key::Left);
    const Draft before = draft(Screen::Home);
    press(Key::Math); render();
    std::memcpy(reference, display.pixels, sizeof(reference));
    repeat(Key::Down, 7); render(); save_frame("nderiv-menu-help");
    int changed = 0;
    for (int y = 202; y < 230; ++y) for (int x = 0; x < kLcdWidth; ++x)
        changed += display.pixels[y * kLcdWidth + x] != reference[y * kLcdWidth + x];
    check(changed > 40, "selecting nDeriv shows its signature and automatic/fixed-step help");
    press(Key::Clear);
    check(calc_screen() == Screen::Home && same_draft(before, draft(Screen::Home)),
          "canceling derivative help preserves the Home draft and cursor");
    fresh(); press(Key::Math); press(Key::Digit8);
    check(std::strcmp(calc_debug_home_expression(), "nDeriv(,,)") == 0 && calc_debug_home_cursor() == 7,
          "Math 8 retains its three-slot template and starts in the function body");
    press(Key::X); press(Key::Square); press(Key::Right); type("X"); press(Key::Right); type("3");
    check(std::strcmp(calc_debug_home_expression(), "nDeriv(X^(2),X,3)") == 0,
          "physical Square then Right leaves the completed power and crosses the first comma");
    press(Key::Comma); type(".01");
    check(std::strcmp(calc_debug_home_expression(), "nDeriv(X^(2),X,3,.01)") == 0,
          "a comma before the closing parenthesis adds the optional fixed step");
    render(); save_frame("nderiv-four-arguments");
    std::memcpy(reference, display.pixels, sizeof(reference));
    now += 500; calc_tick(); render();
    check(std::memcmp(reference, display.pixels, sizeof(reference)) != 0,
          "the completed fourth argument retains a visible blinking cursor");
}

void saved_incomplete_drafts(bool drafts_only) {
    section = "unfinished fourth argument and editor round trips";
    for (Screen editor : {Screen::Home, Screen::YEquals, Screen::Statistics, Screen::Solver}) {
        fresh(); type("17"); press(Key::Enter);
        if (editor != Screen::Home) type("42");
        open_editor(editor);
        const bool parameterized = editor == Screen::YEquals || editor == Screen::Solver;
        fill_derivative(parameterized ? "T*T" : "X*X", parameterized ? "T" : "X",
                        parameterized ? "X" : "3", "");
        const Draft before = draft(editor);
        const char* expected = parameterized ? "nDeriv(T*T,T,X,)" : "nDeriv(X*X,X,3,)";
        check(std::strcmp(before.text, expected) == 0 && before.cursor == int(std::strlen(expected)) - 1,
              "the fourth argument can remain empty at the correct insertion point");
        press(Key::Math); save(); restore();
        check(calc_screen() == editor && same_draft(before, draft(editor)) && saved_answer() == 17,
              "restart from Math preserves the editor, unfinished step, cursor and Ans");
        render();
        if (editor == Screen::YEquals) save_frame("nderiv-restored-y-draft");
        if (editor == Screen::Solver) save_frame("nderiv-restored-solver-draft");
        type(".01");
        const Draft complete = draft(editor);
        check(std::strstr(complete.text, ",.01)") != nullptr,
              "typing after restart resumes inside the fixed-step argument");
        if (drafts_only) continue;
        if (editor == Screen::Home) {
            press(Key::Enter);
            check(calc_debug_home_expression()[0] == '\0' && near(saved_answer(), 6),
                  "restored Home derivative evaluates with its explicit fixed step");
        } else if (editor == Screen::Statistics) {
            press(Key::Enter);
            const NumericList* list = calc_debug_list(0);
            check(list != nullptr && list->count == 1 && near(list->values[0], 6),
                  "restored Statistics derivative commits one finite real cell");
            check(saved_answer() == 17, "Statistics derivative evaluation preserves Home Ans");
        } else if (editor == Screen::Solver) {
            press(Key::Right); type("-6"); press(Key::Enter);
            check(near(saved_answer(), 3), "Solver evaluates the fixed-step derivative equation and publishes its root");
            render(); save_frame("nderiv-solver-result");
        } else {
            press(Key::Graph); render(); save_frame("nderiv-parameterized-graph");
            int left = 0, right = 0;
            for (int y = 20; y < kLcdHeight; ++y) for (int x = 0; x < kLcdWidth; ++x) {
                if (display.pixels[y * kLcdWidth + x] != Color(0xf800)) continue;
                if (x < 155) ++left;
                if (x > 164) ++right;
            }
            check(left > 40 && right > 40, "the parameterized fixed-step derivative draws the line 2*X on both sides");
            check(calc_debug_last_graph_evaluations() > 0, "the graph evaluates the derivative expression");
            render();
            check(calc_debug_last_graph_evaluations() == 0, "the unchanged derivative graph reuses cached samples");
            press(Key::YEquals);
            check(same_draft(complete, draft(editor)), "graph/editor round trip preserves derivative text and cursor");
            check(saved_answer() == 17, "readonly derivative graph samples preserve Home Ans");
        }
        if (editor != Screen::Home)
            check(std::strcmp(calc_debug_home_expression(), "42") == 0,
                  "non-Home derivative workflows preserve the separate Home draft");
    }
}

void automatic_and_fixed_step() {
    section = "automatic and requested fixed-step modes";
    struct Fixture { const char* step; double expected; };
    // The .1 case makes the requested secant observably distinct from an
    // adaptive derivative even with float sample/formatting precision.
    for (const Fixture& fixture : {Fixture{nullptr, 75}, Fixture{".01", 75.0001}, Fixture{".1", 75.01}}) {
        fresh(); fill_derivative("X*X*X", "X", "5", fixture.step);
        press(Key::Enter); render();
        const CalcReal answer = saved_answer();
        check(calc_debug_home_expression()[0] == '\0' &&
              (fixture.step == nullptr ? near_adaptive(answer, fixture.expected) : near(answer, fixture.expected)),
              "automatic mode returns the derivative while four arguments retain the requested secant");
        if (fixture.step == nullptr) save_frame("nderiv-automatic-result");
        else if (std::strcmp(fixture.step, ".1") == 0) save_frame("nderiv-fixed-step-result");
    }
}

void error_recovery() {
    section = "fixed-step validation and editable errors";
    for (const char* step : {"0", "-.01", "i"}) {
        fresh(); type("7"); press(Key::Enter);
        fill_derivative("X*X", "X", "3", step);
        const Draft before = draft(Screen::Home);
        press(Key::Enter); render();
        check(same_draft(before, draft(Screen::Home)) && saved_answer() == 7 && latest_error_is("DOMAIN"),
              "invalid fixed step reports DOMAIN while retaining the exact draft, cursor and previous Ans");
        if (std::strcmp(step, "0") == 0) save_frame("nderiv-invalid-step");
        repeat(Key::Delete, int(std::strlen(step))); type(".01"); press(Key::Enter);
        check(calc_debug_home_expression()[0] == '\0' && near(saved_answer(), 6),
              "repairing the rejected step in place allows immediate reevaluation");
    }
    fresh(); type("7"); press(Key::Enter); fill_derivative("1/X", "X", "0");
    const Draft undefined = draft(Screen::Home);
    press(Key::Enter); render(); save_frame("nderiv-undefined-center");
    check(same_draft(undefined, draft(Screen::Home)) && saved_answer() == 7 && latest_error_is("DIV ZERO"),
          "an undefined center reports DIV ZERO without publishing the old false finite slope");
    press(Key::Delete); type("1"); press(Key::Enter);
    check(calc_debug_home_expression()[0] == '\0' && near_adaptive(saved_answer(), -1),
          "repairing the center in place recovers from the derivative domain error");

    fresh(); type("7"); press(Key::Enter); fill_derivative("abs(X)", "X", "0");
    const Draft cusp = draft(Screen::Home);
    check(std::strcmp(cusp.text, "nDeriv(abs(X),X,0)") == 0,
          "the nested abs menu entry leaves the derivative's variable and point fields intact");
    press(Key::Enter); render(); save_frame("nderiv-cusp-error");
    check(same_draft(cusp, draft(Screen::Home)) && saved_answer() == 7 && latest_error_is("NO CONVERGE"),
          "a finite cusp reports NO CONVERGE while preserving the derivative draft and Ans");
    press(Key::Clear); type("2+3"); press(Key::Enter);
    check(calc_debug_home_expression()[0] == '\0' && saved_answer() == 5,
          "ordinary arithmetic recovers after a derivative convergence error");

    for (const char* body : {"A=X", "rand"}) {
        fresh(); type("7"); press(Key::Enter); fill_derivative(body, "X", "3");
        const Draft before = draft(Screen::Home);
        press(Key::Enter); render();
        check(same_draft(before, draft(Screen::Home)) && saved_answer() == 7 &&
              latest_error_is(std::strcmp(body, "rand") == 0 ? "DOMAIN" : "ASSIGN"),
              "an impure derivative body reports its policy error and preserves the draft and Ans");
        press(Key::Clear); type("2+3"); press(Key::Enter);
        check(calc_debug_home_expression()[0] == '\0' && saved_answer() == 5,
              "ordinary arithmetic remains available after derivative policy errors");
    }
    fresh(); type("17"); press(Key::Enter); press(Key::Stat);
    fill_derivative("X*X", "X", "3", "0");
    const Draft before = draft(Screen::Statistics);
    press(Key::Enter); render(); save_frame("nderiv-statistics-domain-error");
    check(same_draft(before, draft(Screen::Statistics)) && calc_debug_list(0)->count == 0 && saved_answer() == 17,
          "a rejected Statistics derivative preserves its list, cell draft and Home Ans");
    press(Key::Delete); type(".01"); press(Key::Enter);
    check(calc_debug_list(0)->count == 1 && near(calc_debug_list(0)->values[0], 6),
          "repairing the Statistics step commits exactly one cell");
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
    if (!drafts_only) { automatic_and_fixed_step(); error_recovery(); }
    std::printf("Independent nDeriv UI review: %d checks, %d failures (%s)\n", checks, failures,
                sizeof(CalcReal) == sizeof(float) ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
