#include "calc/calculator.hpp"
#include "calc/number_format.hpp"
#include "calc/statistics.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>

namespace {
using namespace calc;
int checks = 0;
int failures = 0;
Color pixels[kLcdWidth * kLcdHeight]{};
std::uint32_t now = 0;
std::uint8_t baseline[kSessionSnapshotSize]{};

struct MemoryStorage {
    std::uint8_t bytes[kSessionSnapshotSize]{};
    std::size_t length = 0;
    int reads = 0;
    int writes = 0;
    bool fail_read = false;
    bool fail_write = false;
} storage;

void check(bool condition, const char* message) {
    ++checks;
    if (!condition) { ++failures; std::printf("FAIL: %s\n", message); }
}

bool read(void*, const char* key, void* output, std::size_t size) {
    ++storage.reads;
    check(std::strcmp(key, "session-v1") == 0 && size == kSessionSnapshotSize, "stable storage record contract");
    if (storage.fail_read || storage.length != size) {
        // Failed hooks are permitted to have partially filled their output.
        std::memset(output, 0xe7, size / 2);
        return false;
    }
    std::memcpy(output, storage.bytes, size);
    return true;
}

bool write(void*, const char* key, const void* data, std::size_t size) {
    ++storage.writes;
    check(std::strcmp(key, "session-v1") == 0 && size == kSessionSnapshotSize, "one bounded snapshot write");
    if (storage.fail_write) return false;
    std::memcpy(storage.bytes, data, size);
    storage.length = size;
    return true;
}

std::uint32_t millis(void*) { return now; }
Platform platform{{pixels, kLcdWidth, kLcdHeight}, {nullptr, read, write}, {nullptr, millis}, {}};
void press(Key key) { calc_key_down(key); calc_key_up(key); }
void repeat(Key key, int count) { for (int i = 0; i < count; ++i) press(key); }

void type(const char* text) {
    for (const char* p = text; *p; ++p) {
        if (*p >= '0' && *p <= '9') press(static_cast<Key>(static_cast<int>(Key::Digit0) + *p - '0'));
        else {
            switch (*p) {
                case 'X': press(Key::X); break;
                case 'A': press(Key::LetterA); break;
                case 'E': press(Key::ConstE); break;
                case '+': press(Key::Add); break;
                case '-': press(Key::Negate); break;
                case '*': press(Key::Multiply); break;
                case '/': press(Key::Divide); break;
                case '^': press(Key::Power); break;
                case '(': press(Key::LParen); break;
                case ')': press(Key::RParen); break;
                case '.': press(Key::Dot); break;
                case '=': press(Key::Equal); break;
                default: check(false, "supported test input character"); break;
            }
        }
    }
}

void evaluate(const char* expression) {
    press(Key::Home);
    calc_debug_set_home_expression(expression, static_cast<int>(std::strlen(expression)));
    press(Key::Enter);
}

void fresh() {
    storage = MemoryStorage{};
    now = 0;
    calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::NoSnapshot, "missing snapshot leaves defaults");
}

void defaults() {
    check(calc_screen() == Screen::Home && calc_debug_home_expression()[0] == '\0', "invalid restore leaves home clean");
    check(!calc_debug_angle_degrees() && !calc_debug_fraction_output(), "invalid restore leaves mode defaults");
    for (int i = 0; i < kListCount; ++i) check(calc_debug_list(i)->count == 0, "invalid restore leaves list defaults");
}

std::uint32_t word(std::size_t at) {
    return static_cast<std::uint32_t>(storage.bytes[at]) |
           (static_cast<std::uint32_t>(storage.bytes[at + 1]) << 8) |
           (static_cast<std::uint32_t>(storage.bytes[at + 2]) << 16) |
           (static_cast<std::uint32_t>(storage.bytes[at + 3]) << 24);
}

void checksum() {
    std::uint32_t crc = 0xffffffffu;
    for (std::size_t i = 0; i < kSessionSnapshotSize; ++i) {
        if (i >= 20 && i < 24) continue;
        crc ^= storage.bytes[i];
        for (int j = 0; j < 8; ++j) crc = (crc & 1) ? (crc >> 1) ^ 0xedb88320u : crc >> 1;
    }
    crc = ~crc;
    for (int i = 0; i < 4; ++i) storage.bytes[20 + i] = static_cast<std::uint8_t>(crc >> (8 * i));
}

constexpr std::size_t kReal = sizeof(CalcReal);
constexpr std::size_t kModes = 24 + 26 * (1 + 2 * kReal) + 2 * kReal + 4;
constexpr std::size_t kHome = kModes + 3;
constexpr std::size_t kHistoryCount = kHome + kExpressionCapacity + 1;
constexpr std::size_t kY = kHistoryCount + 1 + 8 * (96 + 64 + 1) + 2;
constexpr std::size_t kWindow = kY + 10 * (96 + 1) + 1;
constexpr std::size_t kShortField = kNumberBufferCapacity;
constexpr std::size_t kTableValues = kWindow + 4 * kReal + 6 * (kShortField + 1) + 3;
constexpr std::size_t kManual = kTableValues + 2 * kReal + 4 + 1;
constexpr std::size_t kManualSize = kShortField + 6;
constexpr std::size_t kLists = kManual + 32 * kManualSize;
constexpr std::size_t kStats = kLists + 6 * (2 + 128 * kReal);

CalcReal number(std::size_t at) {
    CalcReal value = 0;
    if (sizeof(CalcReal) == 4) {
        const std::uint32_t bits = word(at);
        std::memcpy(&value, &bits, 4);
    } else {
        const std::uint64_t bits = word(at) | (static_cast<std::uint64_t>(word(at + 4)) << 32);
        std::memcpy(&value, &bits, 8);
    }
    return value;
}

void replace_number(std::size_t at, CalcReal value) {
    std::uint64_t bits = 0;
    if (sizeof(CalcReal) == 4) {
        std::uint32_t narrow = 0;
        std::memcpy(&narrow, &value, 4);
        bits = narrow;
    } else {
        std::memcpy(&bits, &value, 8);
    }
    for (std::size_t i = 0; i < sizeof(CalcReal); ++i) storage.bytes[at + i] = static_cast<std::uint8_t>(bits >> (8 * i));
}

void basic_hooks_and_retry() {
    Platform absent = platform;
    absent.storage = {};
    calc_init(absent);
    check(calc_persistence_status() == PersistenceStatus::Unavailable && calc_save_state() == PersistenceStatus::Unavailable,
          "unavailable storage is explicit");
    fresh();
    check(calc_save_state() == PersistenceStatus::Saved && storage.writes == 1, "first save writes defaults once");
    const int writes = storage.writes;
    check(calc_save_state() == PersistenceStatus::Unchanged && storage.writes == writes, "unchanged save skips write hook");
    calc_render(); now += 500; calc_tick(); calc_render();
    check(calc_save_state() == PersistenceStatus::Unchanged, "cursor blink and render do not change snapshot");
    std::memcpy(baseline, storage.bytes, sizeof(baseline));
    calc_debug_set_home_expression("\x01", 1);
    check(calc_save_state() == PersistenceStatus::InvalidState && storage.writes == writes,
          "invalid live state is distinct from a bad stored snapshot");
    check(std::memcmp(baseline, storage.bytes, sizeof(baseline)) == 0, "invalid live state never reaches the write hook");
    calc_debug_set_home_expression("1/(2+", 4);
    storage.fail_write = true;
    check(calc_save_state() == PersistenceStatus::WriteFailed, "write failure is visible");
    check(std::memcmp(baseline, storage.bytes, sizeof(baseline)) == 0, "failed save preserves prior backend record");
    storage.fail_write = false;
    check(calc_save_state() == PersistenceStatus::Saved, "identical retry is not mistaken for saved data");
    calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::Restored, "initialization restores saved state");
    check(std::strcmp(calc_debug_home_expression(), "1/(2+") == 0 && calc_debug_home_cursor() == 4,
          "incomplete draft and cursor survive restart without evaluation");
    check(calc_save_state() == PersistenceStatus::Unchanged, "restored record resaves byte identically");
    storage.fail_read = true;
    calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::NoSnapshot, "partial failing read is ignored");
    defaults();
    storage.fail_read = false;
    check(calc_save_state() == PersistenceStatus::Saved, "new initialization does not reuse stale unchanged flag");
    calc_debug_set_home_expression("A=rand", 6);
    check(calc_save_state() == PersistenceStatus::Saved, "save unevaluated assignment draft");
    calc_init(platform);
    check(calc_save_state() == PersistenceStatus::Unchanged, "restore never executes draft assignment or random generator");

    std::memcpy(baseline, storage.bytes, sizeof(baseline));
    evaluate("rand");
    check(calc_save_state() == PersistenceStatus::Saved, "save next random draw");
    constexpr std::size_t ans = 24 + 26 * (1 + 2 * kReal);
    const CalcReal expected = number(ans);
    const std::uint32_t expected_rng = word(ans + 2 * kReal);
    std::memcpy(storage.bytes, baseline, sizeof(baseline));
    calc_init(platform);
    evaluate("rand");
    check(calc_save_state() == PersistenceStatus::Saved && number(ans) == expected && word(ans + 2 * kReal) == expected_rng,
          "random sequence continues exactly across restart");
}

void populate_user_data() {
    for (int i = 0; i < 26; ++i) {
        char expression[32]{};
        std::snprintf(expression, sizeof(expression), "%c=%d+%di", 'A' + i, i + 1, 26 - i);
        evaluate(expression);
    }
    evaluate(sizeof(CalcReal) == 4 ? "Z=1.4012984643248171e-45" : "Z=4.9406564584124654e-324");
    evaluate("rand");
    evaluate("1/0");  // Error history is meaningful state too.
    calc_debug_set_home_expression("(A+1)/(2+3)", 8);
    press(Key::Settings); press(Key::Right); press(Key::Down); press(Key::Right);
    press(Key::YEquals);
    for (int i = 0; i < 10; ++i) {
        char expression[16]{};
        std::snprintf(expression, sizeof(expression), "X^2+%d", i);
        type(expression);
        if (i < 9) press(Key::Down);
    }
    press(Key::Left);
    press(Key::Window);
    press(Key::Clear); type("-25"); press(Key::Enter);
    repeat(Key::Down, 4); press(Key::Clear); type("2.5"); press(Key::Enter);
    press(Key::Down); press(Key::Clear); type("0.5"); press(Key::Enter);
    press(Key::Down); press(Key::Right); press(Key::Table);
    for (int i = 0; i < 32; ++i) { type("1/7"); press(Key::Down); }
    press(Key::Window);  // Selection6 must not index the six numeric edit arrays.
    press(Key::Home); press(Key::Math); press(Key::LetterC);
    check(calc_screen() == Screen::Solver, "open solver for durable input");
    type("X^2=4"); press(Key::Down); press(Key::LetterA); press(Key::Down);
    repeat(Key::Back, 4); type("-20"); press(Key::Down);
    repeat(Key::Back, 4); type("20"); press(Key::Down);
    repeat(Key::Back, 4); type("1");
    press(Key::Stat);
    for (int list = 0; list < 6; ++list) {
        for (int row = 0; row < 128; ++row) {
            char value[16]{};
            std::snprintf(value, sizeof(value), "%d", 1000 * list + row);
            type(value); press(Key::Enter);
        }
        if (list < 5) press(Key::Right);
    }
    press(Key::Up); type("6*7"); press(Key::Left);
}

void durable_roundtrip() {
    fresh();
    populate_user_data();
    check(calc_save_state() == PersistenceStatus::Saved, "complete user session saves");
    std::memcpy(baseline, storage.bytes, sizeof(baseline));
    check(word(12) == kSessionSnapshotSize && word(16) < kSessionSnapshotSize - 24, "bounded versioned payload");
    check(number(25) == 1 && number(25 + kReal) == 26, "complex scalar variable encoded exactly");
    check(number(25 + 25 * (1 + 2 * kReal)) == std::numeric_limits<CalcReal>::denorm_min(), "subnormal scalar preserved exactly");
    const int writes = storage.writes;
    calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::Restored && storage.writes == writes, "restore performs no writes");
    check(calc_debug_angle_degrees() && calc_debug_fraction_output(), "angle and fraction choices restore");
    check(std::strcmp(calc_debug_home_expression(), "(A+1)/(2+3)") == 0 && calc_debug_home_cursor() == 8, "home input preserved across other screens");
    check(calc_screen() == Screen::Statistics && !calc_debug_stats_results(), "pending list screen restores without stale computed results");
    for (int list = 0; list < 6; ++list) {
        const NumericList* data = calc_debug_list(list);
        check(data->count == 128, "all list capacities survive restart");
        for (int row = 0; row < 128; ++row) check(data->values[row] == 1000 * list + row, "every committed list value restores");
    }
    calc_render();
    check(calc_save_state() == PersistenceStatus::Unchanged && std::memcmp(baseline, storage.bytes, sizeof(baseline)) == 0,
          "all durable fields round trip to identical canonical bytes");
    press(Key::Enter);
    check(calc_debug_list(5)->values[127] == 42, "pending list replacement remains editable and commits to correct cell");
    press(Key::Home); press(Key::Clear); press(Key::Up);
    check(calc_debug_history_selection() >= 0, "history navigation survives restore");
    press(Key::YEquals); calc_render();
    press(Key::Window); calc_render();
    press(Key::Table); calc_render();
    check(calc_save_state() == PersistenceStatus::Saved, "restored screens and manual-table state remain usable");
    calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::Restored && calc_save_state() == PersistenceStatus::Unchanged,
          "second restart remains stable");
}

void malformed_records() {
    fresh();
    check(calc_save_state() == PersistenceStatus::Saved, "save baseline for corruption tests");
    std::memcpy(baseline, storage.bytes, sizeof(baseline));
    const std::size_t offsets[] = {0, 24, 1000, kSessionSnapshotSize - 1};
    for (std::size_t offset : offsets) {
        std::memcpy(storage.bytes, baseline, sizeof(baseline));
        storage.bytes[offset] ^= 0x40;
        calc_init(platform);
        check(calc_persistence_status() == PersistenceStatus::InvalidSnapshot, "checksum or magic damage rejected");
        defaults();
    }
    struct Mutation { std::size_t offset; std::uint8_t value; } mutations[] = {
        {24, 2}, {kModes, 2}, {kModes + 2, 255}, {kHome, 96},
        {kHome + 1, 1}, {kHome + 96, 1}, {kHistoryCount, 9},
        {kY + 10 * 97, 10}, {kLists, 129}, {kStats + 1, 6},
        {kStats + 2, 1}, {kStats + 6, 7}, {11, 1},
    };
    for (const Mutation& mutation : mutations) {
        std::memcpy(storage.bytes, baseline, sizeof(baseline));
        storage.bytes[mutation.offset] = mutation.value;
        if (mutation.offset != kModes) storage.bytes[kModes] = 1;
        checksum();
        calc_init(platform);
        check(calc_persistence_status() == PersistenceStatus::InvalidSnapshot, "CRC-valid invalid field rejected atomically");
        defaults();
    }
    std::memcpy(storage.bytes, baseline, sizeof(baseline));
    replace_number(24 + 26 * (1 + 2 * kReal), std::numeric_limits<CalcReal>::quiet_NaN());
    checksum(); calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::InvalidSnapshot, "CRC-valid nonfinite Ans rejected");
    defaults();
    std::memcpy(storage.bytes, baseline, sizeof(baseline));
    replace_number(kWindow, -std::numeric_limits<CalcReal>::max());
    replace_number(kWindow + kReal, std::numeric_limits<CalcReal>::max());
    checksum(); calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::InvalidSnapshot, "unrepresentable graph span rejected");
    defaults();
    std::memcpy(storage.bytes, baseline, sizeof(baseline));
    storage.bytes[kManual] = storage.bytes[kManual + kManualSize] = 1;
    checksum(); calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::InvalidSnapshot, "duplicate active manual-table rows rejected");
    defaults();
    for (std::size_t length : {std::size_t(0), std::size_t(23), kSessionSnapshotSize - 1}) {
        storage.length = length;
        calc_init(platform);
        check(calc_persistence_status() == PersistenceStatus::NoSnapshot, "truncated read rejected");
        defaults();
    }
    storage.length = kSessionSnapshotSize;
    for (std::size_t offset : {std::size_t(8), std::size_t(10)}) {
        std::memcpy(storage.bytes, baseline, sizeof(baseline));
        storage.bytes[offset] = offset == 8 ? 2 : (sizeof(CalcReal) == 4 ? 8 : 4);
        checksum();
        calc_init(platform);
        check(calc_persistence_status() == PersistenceStatus::IncompatibleSnapshot, "unsupported version or precision distinguished");
        defaults();
        const int writes = storage.writes;
        type("123");
        check(calc_save_state() == PersistenceStatus::IncompatibleSnapshot && storage.writes == writes,
              "unsupported record never overwritten by autosave");
    }
}

void large_window_invariants() {
    fresh();
    evaluate("A=1e30");
    press(Key::Window); press(Key::Clear); type("1E30"); press(Key::Enter);
    check(calc_save_state() == PersistenceStatus::Saved, "large adjacent graph bounds remain savable");
    const CalcReal xmin = number(kWindow);
    const CalcReal xmax = number(kWindow + kReal);
    check(xmax > xmin && xmax == std::nextafter(xmin, std::numeric_limits<CalcReal>::infinity()),
          "large xmin advances xmax to the next representable number");
    calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::Restored, "large finite graph span reloads");
    evaluate(sizeof(CalcReal) == 4 ? "A=3.4028234663852886e38" : "A=1.7976931348623157e308");
    press(Key::Window); press(Key::Clear);
    type(sizeof(CalcReal) == 4 ? "3.4028234663852886E38" : "1.7976931348623157E308");
    press(Key::Enter);
    check(calc_save_state() == PersistenceStatus::Saved && number(kWindow) == xmin && number(kWindow + kReal) == xmax,
          "impossible maximum-finite xmin preserves last valid window");
    calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::Restored && calc_save_state() == PersistenceStatus::Unchanged,
          "invalid window draft still permits reliable session recovery");

    fresh();
    press(Key::Window); repeat(Key::Down, 4);
    press(Key::Clear); type(sizeof(CalcReal) == 4 ? "-1E-38" : "-1E-308"); press(Key::Enter);
    press(Key::Down); press(Key::Clear); type(sizeof(CalcReal) == 4 ? "-1E-38" : "-1E-308"); press(Key::Enter);
    check(calc_save_state() == PersistenceStatus::Saved, "tiny negative table configuration saves");
    const CalcReal tiny = number(kTableValues);
    check(tiny < 0 && tiny == number(kTableValues + kReal), "tiny start and step both remain nonzero");
    press(Key::Home); press(Key::Window); press(Key::Enter);
    const PersistenceStatus reopened = calc_save_state();
    check((reopened == PersistenceStatus::Saved || reopened == PersistenceStatus::Unchanged) &&
          number(kTableValues) == tiny && number(kTableValues + kReal) == tiny,
          "full precision short fields preserve negative subnormal values on reopen");
    calc_init(platform);
    check(calc_persistence_status() == PersistenceStatus::Restored, "negative tiny table state restores");
    press(Key::Home); press(Key::Window); press(Key::Enter);
    const PersistenceStatus after = calc_save_state();
    check((after == PersistenceStatus::Saved || after == PersistenceStatus::Unchanged) &&
          number(kTableValues) == tiny && number(kTableValues + kReal) == tiny,
          "negative tiny start and step stay exact after restart and recommit");
}
}  // namespace

int main() {
    basic_hooks_and_retry();
    durable_roundtrip();
    malformed_records();
    large_window_invariants();
    std::printf("Persistence checks: %d, failures: %d (%s)\n", checks, failures,
                sizeof(CalcReal) == 4 ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
