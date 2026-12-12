#include "calc/calculator.hpp"
#include "calc/number_format.hpp"
#include "calc/statistics.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>

namespace {
using namespace calc;
int checks = 0;
int failures = 0;
const char* section = "menu";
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
    std::memcpy(output, record, size);return true;
}
bool write_record(void*, const char* key, const void* input, std::size_t size) {
    if (std::strcmp(key, "session-v1") != 0 || size != sizeof(record)) return false;
    std::memcpy(record, input, size);record_present = true;return true;
}
std::uint32_t clock_millis(void*) { return now; }
Platform platform{{display.pixels, kLcdWidth, kLcdHeight}, {nullptr, read_record, write_record},
                  {nullptr, clock_millis}, {}};
void press(Key key) { calc_key_down(key);calc_key_up(key); }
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
          "DISTR rendering preserves framebuffer guards");
    check(!calc_needs_render(), "DISTR rendering consumes dirty state");
}
void save() {
    const PersistenceStatus status = calc_save_state();
    check(status == PersistenceStatus::Saved || status == PersistenceStatus::Unchanged,
          "distribution draft is valid session state");
}
void restore() {
    calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::Restored, "distribution session restarts successfully");
}
void open_distribution(int tab = 0) {
    press(Key::Second);press(Key::Vars);
    check(calc_screen() == Screen::MathMenu, "existing physical Second + Vars opens the distribution menu");
    if (tab != 0) press(Key::Right);
}
void choose(int tab, int row) {
    open_distribution(tab);
    press(row == 9 ? Key::Digit0 : static_cast<Key>(static_cast<int>(Key::Digit1) + row));
}
void type_number(const char* text) {
    for (const char* p = text; *p; ++p) {
        if (*p >= '0' && *p <= '9') press(static_cast<Key>(static_cast<int>(Key::Digit0) + *p - '0'));
        else if (*p == '.') press(Key::Dot);
        else if (*p == '-') press(Key::Negate);
        else check(false, "test number uses physical numeric keys only");
    }
}
void save_frame(const char* name) {
    if (output_directory == nullptr) return;
    char path[512]{};std::snprintf(path, sizeof(path), "%s/%s.ppm", output_directory, name);
    std::FILE* file = std::fopen(path, "wb");
    check(file != nullptr, "DISTR screenshot opens");
    if (!file) return;
    std::fprintf(file, "P6\n320 240\n255\n");
    for (Color pixel : display.pixels) {
        const unsigned char rgb[] = {static_cast<unsigned char>(((pixel >> 11) & 31) * 255 / 31),
                                    static_cast<unsigned char>(((pixel >> 5) & 63) * 255 / 63),
                                    static_cast<unsigned char>((pixel & 31) * 255 / 31)};
        std::fwrite(rgb, 1, sizeof(rgb), file);
    }
    check(std::fclose(file) == 0, "DISTR screenshot completes");
}

struct Fixture {
    int tab;
    int row;
    const char* text;
    const char* arguments[4];
    double expected;
};
const Fixture fixtures[] = {
    {0, 0, "normalpdf(,0,1)", {"0"}, 0.39894228040143267794},
    {0, 1, "normalcdf(,,0,1)", {"-1", "1"}, 0.68268949213708589717},
    {0, 2, "invNorm(,0,1)", {".5"}, 0},
    {0, 3, "tpdf(,)", {"0", "1"}, 0.31830988618379067154},
    {0, 4, "tcdf(,,)", {"-1", "1", "1"}, .5},
    {0, 5, "invT(,)", {".75", "1"}, 1},
    {0, 6, "chi2pdf(,)", {"2", "2"}, 0.18393972058572116080},
    {0, 7, "chi2cdf(,,)", {"0", "2", "2"}, 0.63212055882855767840},
    {0, 8, "Fpdf(,,)", {"1", "2", "2"}, .25},
    {0, 9, "Fcdf(,,,)", {"0", "1", "2", "2"}, .5},
    {1, 0, "binompdf(,,)", {"4", ".5", "2"}, .375},
    {1, 1, "binomcdf(,,)", {"4", ".5", "2"}, .6875},
    {1, 2, "invBinom(,,)", {".95", "10", ".5"}, 8},
    {1, 3, "poissonpdf(,)", {"2", "0"}, 0.13533528323661269189},
    {1, 4, "poissoncdf(,)", {"2", "0"}, 0.13533528323661269189},
    {1, 5, "geometpdf(,)", {".5", "3"}, .125},
    {1, 6, "geometcdf(,)", {".5", "3"}, .875},
};

void evaluated_routes() {
    section = "physical evaluation";
    for (const Fixture& fixture : fixtures) {
        fresh();choose(fixture.tab, fixture.row);
        check(calc_screen() == Screen::Home && std::strcmp(calc_debug_home_expression(), fixture.text) == 0,
              "numbered menu selection inserts the complete documented template");
        check(calc_debug_home_cursor() == std::strchr(fixture.text, '(') - fixture.text + 1,
              "physical selection leaves the cursor in its first argument");
        for (int arg = 0; arg < 4 && fixture.arguments[arg] != nullptr; ++arg) {
            if (arg != 0) press(Key::Right);
            type_number(fixture.arguments[arg]);
        }
        render();
        std::memcpy(reference, display.pixels, sizeof(reference));
        now += 500;calc_tick();render();
        check(std::memcmp(reference, display.pixels, sizeof(reference)) != 0,
              "filled distribution arguments retain a visible blinking insertion point");
        press(Key::Enter);
        check(calc_debug_home_expression()[0] == '\0', "physical distribution workflow evaluates successfully");
        press(Key::Up);press(Key::Enter);
        EvalContext context{};
        const EvalResult result = evaluate_expression(calc_debug_home_expression(), context);
        const double tolerance = sizeof(CalcReal) == sizeof(float) ? 2e-6 : 2e-10;
        check(result.ok && result.imag == 0 && std::fabs(double(result.value) - fixture.expected) <= tolerance,
              "pasted displayed answer matches an independently known probability or quantile");
    }
}

void menu_and_cancel() {
    section = "menu help and cancellation";
    fresh();type_number("42");open_distribution();render();save_frame("distr-menu-continuous");
    std::memcpy(reference, display.pixels, sizeof(reference));
    press(Key::Down);render();save_frame("distr-menu-normalcdf-help");
    int help_changes = 0;
    for (int y = 202; y < 230; ++y) for (int x = 0; x < kLcdWidth; ++x)
        help_changes += display.pixels[y * kLcdWidth + x] != reference[y * kLcdWidth + x];
    check(help_changes > 20, "moving the selection updates argument help, independently of the selected row");
    press(Key::Right);repeat(Key::Down, 2);render();save_frame("distr-menu-invbinom-help");
    press(Key::Clear);
    check(calc_screen() == Screen::Home && std::strcmp(calc_debug_home_expression(), "42") == 0 &&
          calc_debug_home_cursor() == 2, "Clear exits DISTR without changing the existing expression or cursor");
    open_distribution();press(Key::Math);press(Key::Digit3);
    check(std::strcmp(calc_debug_home_expression(), "42^(3)") == 0,
          "Math switches out of DISTR and retains the original editor target");
    press(Key::Clear);press(Key::Math);open_distribution(1);press(Key::Digit7);
    check(std::strcmp(calc_debug_home_expression(), "geometcdf(,)") == 0,
          "Second + Vars switches from Math into DISTR without losing the target");
}

void draft_persistence_and_capacity() {
    section = "drafts and capacity";
    fresh();type_number("42");press(Key::Add);choose(0, 1);type_number("-1");
    char expected[kExpressionCapacity]{};std::strcpy(expected, calc_debug_home_expression());
    const int cursor = calc_debug_home_cursor();
    open_distribution(1);save();restore();render();
    check(calc_screen() == Screen::Home && std::strcmp(calc_debug_home_expression(), expected) == 0 &&
          calc_debug_home_cursor() == cursor, "restarting while DISTR is open restores the unfinished underlying draft");
    press(Key::Right);type_number("1");render();save_frame("distr-restored-arguments");
    press(Key::Enter);check(calc_debug_home_expression()[0] == '\0', "a restored incomplete template remains fillable");

    for (const Fixture& fixture : fixtures) {
        const int added = static_cast<int>(std::strlen(fixture.text));
        for (int over = 0; over < 2; ++over) {
            fresh();
            const int length = kExpressionCapacity - 1 - added + over;
            std::memset(expected, '1', std::size_t(length));expected[length] = '\0';
            const int at = length / 2;
            calc_debug_set_home_expression(expected, at);
            choose(fixture.tab, fixture.row);
            if (over != 0) {
                check(std::strcmp(calc_debug_home_expression(), expected) == 0 && calc_debug_home_cursor() == at,
                      "a too-large template preserves existing draft bytes and insertion point atomically");
            } else {
                check(std::strlen(calc_debug_home_expression()) == kExpressionCapacity - 1 &&
                      calc_debug_home_cursor() == at + std::strchr(fixture.text, '(') - fixture.text + 1,
                      "a exactly-fitting template fills capacity and positions its first argument");
                std::strcpy(expected, calc_debug_home_expression());
                save();restore();
                check(std::strcmp(calc_debug_home_expression(), expected) == 0,
                      "a full-capacity distribution draft survives restart without normalization or evaluation");
            }
            render();
        }
    }
}

bool saved_editor_is(std::size_t offset, const char* text) {
    const std::size_t length = std::strlen(text);
    return offset + kExpressionCapacity < sizeof(record) && record[offset] == length &&
           std::memcmp(record + offset + 1, text, length) == 0;
}
std::size_t payload_end() {
    std::uint32_t size = 0;
    for (int i = 0; i < 4; ++i) size |= std::uint32_t(record[16 + i]) << (i * 8);
    return 24 + size;
}
void editor_routes() {
    section = "editor destinations";
    fresh();type_number("17");press(Key::YEquals);choose(0, 0);press(Key::X);
    check(calc_screen() == Screen::YEquals && std::strcmp(calc_debug_home_expression(), "17") == 0,
          "Y= insertion retains its own screen and does not change the Home draft");
    save();
    constexpr std::size_t y_offset = 24 + 26 * (1 + 2 * sizeof(CalcReal)) + 2 * sizeof(CalcReal) + 4 + 3 +
                                     97 + 1 + 8 * 161 + 2;
    check(saved_editor_is(y_offset, "normalpdf(X,0,1)"), "Y= persists the function in the selected equation");
    restore();press(Key::Graph);render();save_frame("distr-normalpdf-graph");
    check(std::count(std::begin(display.pixels), std::end(display.pixels), Color(0xf800)) > 0,
          "the distribution graph evaluates and renders after restart");

    fresh();press(Key::Stat);choose(1, 0);type_number("4");press(Key::Right);type_number(".5");
    press(Key::Right);type_number("2");save();restore();
    check(calc_screen() == Screen::Statistics, "distribution list-cell draft restores to its own editor");
    press(Key::Enter);
    const NumericList* list = calc_debug_list(0);
    check(list != nullptr && list->count == 1 && std::fabs(double(list->values[0]) - .375) <=
              (sizeof(CalcReal) == sizeof(float) ? 2e-6 : 1e-12),
          "DISTR input computes and commits a list-cell value through Enter");
    for (int i = 1; i < kListCapacity; ++i) { press(Key::Digit1);press(Key::Enter); }
    press(Key::Second);press(Key::Vars);render();save();
    check(calc_screen() == Screen::Statistics && calc_debug_list(0)->count == kListCapacity,
          "DISTR at a full-list append row keeps a valid recoverable statistics state");
    press(Key::Up);choose(1, 6);press(Key::Clear);press(Key::Home);
    check(calc_screen() == Screen::Home, "full-list rejection remains navigable and recoverable");

    fresh();press(Key::Math);press(Key::Alpha);press(Key::Program);
    check(calc_screen() == Screen::Solver, "existing physical Alpha + PRGM selects the numeric solver menu entry");
    choose(0, 2);type_number(".5");repeat(Key::Right, 20);press(Key::Add);press(Key::X);press(Key::Subtract);type_number("1");
    check(calc_screen() == Screen::Solver, "DISTR returns into the Solver equation field");
    save();
    // Session-v1 ends with Solver EQ, variable, three 32-byte number editors,
    // and selection. Inspect the public storage record without private state.
    const std::size_t solver_offset = payload_end() - (97 + 1 + 3 * (kNumberBufferCapacity + 1) + 1);
    check(saved_editor_is(solver_offset, "invNorm(.5,0,1)+X-1"), "Solver persists the intended distribution equation");
    restore();press(Key::Enter);press(Key::Home);press(Key::Clear);press(Key::Ans);press(Key::Enter);press(Key::Up);press(Key::Enter);
    check(std::strcmp(calc_debug_home_expression(), "1") == 0,
          "restored distribution equation solves and publishes its root through Ans");
}
}  // namespace

int main(int argc, char** argv) {
    if (argc > 1) output_directory = argv[1];
    evaluated_routes();menu_and_cancel();draft_persistence_and_capacity();editor_routes();
    std::printf("Independent DISTR UI review: %d checks, %d failures (%s)\n", checks, failures,
                sizeof(CalcReal) == sizeof(float) ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
