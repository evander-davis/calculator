#include "calc/calculator.hpp"
#include "calc/statistics.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>

namespace {
using namespace calc;

constexpr std::size_t kRecordCapacity = kSessionSnapshotSize;
struct MemoryStorage {
    unsigned char record[kRecordCapacity]{};
    std::size_t size = 0;
    unsigned reads = 0;
    unsigned writes = 0;
    bool exists = false;
    bool read_fails = false;
    bool write_fails = false;
    bool partial_failed_read = false;
};

MemoryStorage disk;
unsigned char pristine[kRecordCapacity]{};
unsigned char saved[kRecordCapacity]{};
Color pixels[kLcdWidth * kLcdHeight]{};
Color reference_pixels[kLcdWidth * kLcdHeight]{};
std::uint32_t now = 0;
int checks = 0;
int failures = 0;
const char* screenshot_directory = nullptr;

void check(bool condition, const char* message) {
    ++checks;
    if (!condition) { ++failures; std::printf("FAIL: %s\n", message); }
}

bool read_record(void* context, const char* key, void* out, std::size_t size) {
    auto& storage = *static_cast<MemoryStorage*>(context);
    ++storage.reads;
    check(std::strcmp(key, "session-v1") == 0, "restore uses the versioned session key");
    check(size <= kRecordCapacity, "restore buffer is fixed and bounded");
    if (storage.partial_failed_read && size > 0) std::memset(out, 0xa5, size / 2);
    if (!storage.exists || storage.read_fails || storage.size != size || size > kRecordCapacity) return false;
    std::memcpy(out, storage.record, size);
    return true;
}

bool write_record(void* context, const char* key, const void* data, std::size_t size) {
    auto& storage = *static_cast<MemoryStorage*>(context);
    ++storage.writes;
    check(std::strcmp(key, "session-v1") == 0, "save uses the versioned session key");
    check(size <= kRecordCapacity, "save record stays fixed and bounded");
    if (storage.write_fails || size > kRecordCapacity) return false;
    std::memcpy(storage.record, data, size);
    storage.size = size;
    storage.exists = true;
    return true;
}

std::uint32_t clock_millis(void*) { return now; }
Platform platform{{pixels, kLcdWidth, kLcdHeight}, {}, {nullptr, clock_millis}, {}};
void boot(bool storage = true) {
    platform.storage = storage ? Storage{&disk, read_record, write_record} : Storage{};
    calc_init(platform);
}
void press(Key key) { calc_key_down(key); calc_key_up(key); }
void repeat(Key key, int count) { for (int i = 0; i < count; ++i) press(key); }
void input(const char* value) { calc_debug_set_home_expression(value, static_cast<int>(std::strlen(value))); }
void calculate(const char* value) { press(Key::Home); input(value); press(Key::Enter); }
bool result_is(const char* expression, const char* expected) {
    calculate(expression); press(Key::Up); press(Key::Enter);
    return std::strcmp(calc_debug_home_expression(), expected) == 0;
}
bool list_value(int list, int row, CalcReal expected) {
    const NumericList* values = calc_debug_list(list);
    return values != nullptr && row < values->count && values->values[row] == expected;
}
void restore_saved() {
    std::memcpy(disk.record, saved, sizeof(saved));
    disk.exists = true;
    disk.size = kRecordCapacity;
    disk.read_fails = false;
    disk.write_fails = false;
    disk.partial_failed_read = false;
    boot();
    check(calc_persistence_status() == PersistenceStatus::Restored, "saved session restores");
}

void write_u32(unsigned char* at, std::uint32_t value) {
    for (int i = 0; i < 4; ++i) at[i] = static_cast<unsigned char>(value >> (8 * i));
}

std::uint32_t read_u32(const unsigned char* at) {
    return static_cast<std::uint32_t>(at[0]) | (static_cast<std::uint32_t>(at[1]) << 8) |
           (static_cast<std::uint32_t>(at[2]) << 16) | (static_cast<std::uint32_t>(at[3]) << 24);
}

void repair_checksum() {
    // Session-v1 specifies standard reflected CRC32 over the complete record,
    // excluding the four checksum bytes at offset 20. Recompute it here so
    // malformed-state tests reach semantic validation rather than just CRC.
    std::uint32_t crc = 0xffffffffu;
    for (std::size_t i = 0; i < disk.size; ++i) {
        if (i >= 20 && i < 24) continue;
        crc ^= disk.record[i];
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    write_u32(disk.record + 20, crc ^ 0xffffffffu);
}

void rejected_as_defaults(const char* message) {
    boot();
    check(calc_persistence_status() == PersistenceStatus::InvalidSnapshot, message);
    check(calc_save_state() == PersistenceStatus::Saved, "a rejected record leaves a valid fresh session");
    check(std::memcmp(disk.record, pristine, sizeof(pristine)) == 0,
          "rejection applies no early fields from the malformed record");
}

void storage_lifecycle() {
    boot(false);
    check(calc_persistence_status() == PersistenceStatus::Unavailable &&
          calc_save_state() == PersistenceStatus::Unavailable, "missing hooks are a supported configuration");
    disk = MemoryStorage{};
    boot();
    check(calc_persistence_status() == PersistenceStatus::NoSnapshot, "first boot distinguishes absence from corruption");
    check(calc_save_state() == PersistenceStatus::Saved && disk.writes == 1 && disk.size == kRecordCapacity,
          "first save writes one complete record");
    std::memcpy(pristine, disk.record, sizeof(pristine));
    const unsigned writes = disk.writes;
    now += 500; calc_tick(); calc_render();
    check(calc_save_state() == PersistenceStatus::Unchanged && disk.writes == writes,
          "cursor blink and rendering never rewrite an unchanged session");
    boot();
    check(calc_persistence_status() == PersistenceStatus::Restored, "default snapshot restores");
    check(calc_save_state() == PersistenceStatus::Unchanged && disk.writes == writes,
          "restore followed by save is byte stable");
    input("7+8");
    disk.write_fails = true;
    check(calc_save_state() == PersistenceStatus::WriteFailed, "failed write is reported");
    check(std::memcmp(disk.record, pristine, sizeof(pristine)) == 0, "failed backend write preserves its old record");
    disk.write_fails = false;
    check(calc_save_state() == PersistenceStatus::Saved, "identical retry remains pending after a failed write");
    boot();
    check(std::strcmp(calc_debug_home_expression(), "7+8") == 0, "retry saves the intended new session");
    disk.exists = false;
    boot();
    check(calc_persistence_status() == PersistenceStatus::NoSnapshot && calc_debug_home_expression()[0] == '\0',
          "new empty backend does not inherit a previous session or unchanged marker");
    check(calc_save_state() == PersistenceStatus::Saved, "a new empty backend receives the default session");
    disk.read_fails = disk.partial_failed_read = true;
    boot();
    check(calc_debug_home_expression()[0] == '\0' && calc_debug_list(0)->count == 0,
          "failed partial read cannot apply record bytes to live state");
    disk.read_fails = disk.partial_failed_read = false;
}

void durable_round_trip() {
    disk = MemoryStorage{};
    boot();
    calculate("A=2+3i");
    calculate("0.125");
    press(Key::Settings); press(Key::Right); press(Key::Down); press(Key::Right); press(Key::Home);
    press(Key::YEquals); press(Key::Digit2); press(Key::X); press(Key::Add); press(Key::Digit1);
    press(Key::Down); press(Key::Sqrt); press(Key::Digit7);
    press(Key::Home); press(Key::Sqrt); press(Key::Digit3);
    const int home_cursor = calc_debug_home_cursor();
    char home[kExpressionCapacity]{};std::strcpy(home, calc_debug_home_expression());
    press(Key::Stat); press(Key::Digit1); press(Key::Enter); press(Key::Digit2); press(Key::Enter);
    press(Key::Right); press(Key::Digit1); press(Key::Digit0); press(Key::Enter);
    press(Key::Digit6); press(Key::Multiply); press(Key::Home);
    check(calc_save_state() == PersistenceStatus::Saved, "populated session saves");
    std::memcpy(saved, disk.record, sizeof(saved));
    boot();
    check(calc_persistence_status() == PersistenceStatus::Restored, "populated session restores");
    check(calc_debug_angle_degrees() && calc_debug_fraction_output(), "both modes survive restart");
    check(std::strcmp(calc_debug_home_expression(), home) == 0 && calc_debug_home_cursor() == home_cursor,
          "incomplete home template and insertion point survive restart");
    check(list_value(0, 0, 1) && list_value(0, 1, 2) && list_value(1, 0, 10), "saved list observations survive restart");
    check(calc_save_state() == PersistenceStatus::Unchanged, "populated record has a canonical round trip");
    press(Key::Stat); press(Key::Digit7); press(Key::Enter);
    check(list_value(1, 1, 42), "pending list edit resumes in the selected cell");
    restore_saved();
    check(result_is("A", "2+3i"), "complex stored variable survives restart");
    restore_saved();
    check(result_is("Ans", "(1)/(8)"), "Ans survives restart with the saved result mode");
    restore_saved();
    press(Key::Home); press(Key::Clear); press(Key::Up); press(Key::Enter);
    check(std::strcmp(calc_debug_home_expression(), "0.125") == 0, "saved history result can be recalled");
    restore_saved();
    press(Key::YEquals); repeat(Key::Up, 10); press(Key::Table); calc_render();
    Display reference{reference_pixels, kLcdWidth, kLcdHeight};clear(reference, 0xffff);
    draw_text(reference, 68, 40, "1", 0xf800, 0xffff);
    bool matching = true;
    for (int y = 40; y < 50; ++y) for (int x = 68; x < 76; ++x)
        matching = matching && pixels[y * kLcdWidth + x] == reference_pixels[y * kLcdWidth + x];
    check(matching, "restored Y equation evaluates in the table");
}

void malformed_headers_and_checksum() {
    restore_saved();
    const std::uint32_t payload_size = read_u32(saved + 16);
    check(payload_size > 0 && payload_size <= kRecordCapacity - 24, "session payload length fits its fixed envelope");
    const std::uint32_t original_crc = read_u32(disk.record + 20);
    repair_checksum();
    check(read_u32(disk.record + 20) == original_crc, "record checksum follows the documented wire format");
    for (std::size_t position = 24; position < 24 + payload_size; position += 127) {
        std::memcpy(disk.record, saved, sizeof(saved));
        disk.record[position] ^= 0x80;
        rejected_as_defaults("payload damage is rejected before mutation");
    }
    for (const std::uint32_t invalid_size : {0u, 23u, 12287u, 12289u, 0xffffffffu}) {
        std::memcpy(disk.record, saved, sizeof(saved));
        write_u32(disk.record + 12, invalid_size);repair_checksum();
        rejected_as_defaults("checksum-valid incorrect record length is rejected");
    }
    for (const std::uint32_t invalid_payload : {0u, payload_size - 1u, payload_size + 1u, 0xffffffffu}) {
        std::memcpy(disk.record, saved, sizeof(saved));
        write_u32(disk.record + 16, invalid_payload);repair_checksum();
        rejected_as_defaults("checksum-valid incorrect payload length is rejected");
    }
    for (const int offset : {8, 10}) {
        std::memcpy(disk.record, saved, sizeof(saved));
        disk.record[offset] = offset == 8 ? 2 : (sizeof(CalcReal) == sizeof(float) ? 8 : 4);
        repair_checksum();
        const unsigned writes = disk.writes;
        boot();
        check(calc_persistence_status() == PersistenceStatus::IncompatibleSnapshot,
              "future version or different precision is explicitly incompatible");
        input("9+1");
        check(calc_save_state() == PersistenceStatus::IncompatibleSnapshot && disk.writes == writes,
              "an incompatible record is never overwritten by this session");
    }
    restore_saved();
}

// Independent session-v1 wire offsets. These describe the durable format, not
// CalculatorState's compiler-dependent layout. A version change must explicitly
// update this compatibility fixture.
struct Wire {
    static constexpr std::size_t real_size = sizeof(CalcReal);
    static constexpr std::size_t number_text_capacity = 32;
    static constexpr std::size_t number_editor_size = number_text_capacity + 1;
    static constexpr std::size_t manual_slot_size = 5 + number_editor_size;
    static constexpr std::size_t variables = 24;
    static constexpr std::size_t ans = variables + 26 * (1 + 2 * real_size);
    static constexpr std::size_t rng = ans + 2 * real_size;
    static constexpr std::size_t degree = rng + 4;
    static constexpr std::size_t fraction = degree + 1;
    static constexpr std::size_t screen = fraction + 1;
    static constexpr std::size_t home = screen + 1;
    static constexpr std::size_t history_count = home + 97;
    static constexpr std::size_t history = history_count + 1;
    static constexpr std::size_t history_selection = history + 8 * (96 + 64 + 1);
    static constexpr std::size_t y = history_selection + 2;
    static constexpr std::size_t y_selection = y + 10 * 97;
    static constexpr std::size_t window = y_selection + 1;
    static constexpr std::size_t window_edits = window + 4 * real_size;
    static constexpr std::size_t window_selection = window_edits + 6 * number_editor_size;
    static constexpr std::size_t settings_selection = window_selection + 1;
    static constexpr std::size_t table_auto = settings_selection + 1;
    static constexpr std::size_t table_start = table_auto + 1;
    static constexpr std::size_t table_step = table_start + real_size;
    static constexpr std::size_t table_row = table_step + real_size;
    static constexpr std::size_t table_column = table_row + 4;
    static constexpr std::size_t manual = table_column + 1;
    static constexpr std::size_t lists = manual + 32 * manual_slot_size;
    static constexpr std::size_t stats = lists + 6 * (2 + 128 * real_size);
    static constexpr std::size_t stats_edit = stats + 8;
    static constexpr std::size_t solver = stats_edit + 97;
    static constexpr std::size_t solver_variable = solver + 97;
    static constexpr std::size_t solver_values = solver_variable + 1;
    static constexpr std::size_t solver_selection = solver_values + 3 * number_editor_size;
    static constexpr std::size_t end = solver_selection + 1;
};

void reset_record() {
    std::memcpy(disk.record, saved, sizeof(saved));
    disk.size = kRecordCapacity;
    disk.exists = true;
}

void set_number(std::size_t offset, CalcReal value) {
    std::uint64_t bits = 0;
    if (sizeof(CalcReal) == 4) {
        std::uint32_t narrow = 0;
        std::memcpy(&narrow, &value, 4);
        bits = narrow;
    } else {
        std::memcpy(&bits, &value, 8);
    }
    for (std::size_t i = 0; i < sizeof(CalcReal); ++i)
        disk.record[offset + i] = static_cast<unsigned char>(bits >> (8 * i));
}

void malformed_semantic_fields() {
    check(read_u32(saved + 16) + 24 == Wire::end, "session-v1 payload matches its explicit compatibility fixture");
    const std::size_t invalid_bytes[] = {
        11, Wire::variables, Wire::degree, Wire::fraction, Wire::screen,
        Wire::home, Wire::home + 96, Wire::history_count, Wire::history,
        Wire::history + 96, Wire::history + 160, Wire::history_selection,
        Wire::history_selection + 1, Wire::y, Wire::y + 96, Wire::y_selection,
        Wire::window_edits, Wire::window_edits + Wire::number_text_capacity, Wire::window_selection,
        Wire::settings_selection, Wire::table_auto, Wire::table_column,
        Wire::manual, Wire::manual + 5, Wire::manual + Wire::manual_slot_size - 1,
        Wire::lists, Wire::lists + 1, Wire::stats, Wire::stats + 1,
        Wire::stats + 2, Wire::stats + 3, Wire::stats + 4, Wire::stats + 5,
        Wire::stats + 6, Wire::stats + 7, Wire::stats_edit, Wire::stats_edit + 96,
        Wire::solver, Wire::solver + 96, Wire::solver_variable,
        Wire::solver_values, Wire::solver_values + Wire::number_text_capacity, Wire::solver_selection,
        Wire::end, kRecordCapacity - 1
    };
    for (const std::size_t offset : invalid_bytes) {
        reset_record();disk.record[offset] = 0xff;repair_checksum();
        rejected_as_defaults("checksum-valid invalid tag, length, cursor or padding is rejected");
    }
    for (const unsigned char character : {0u, 1u, 10u, 127u, 255u}) {
        reset_record();disk.record[Wire::home + 1] = character;repair_checksum();
        rejected_as_defaults("embedded NUL, control and unsupported text bytes are rejected");
    }
    const std::size_t numeric_offsets[] = {
        Wire::variables + 1, Wire::variables + 1 + Wire::real_size, Wire::ans,
        Wire::ans + Wire::real_size, Wire::window, Wire::window + Wire::real_size,
        Wire::window + 2 * Wire::real_size, Wire::window + 3 * Wire::real_size,
        Wire::table_start, Wire::table_step, Wire::lists + 2
    };
    for (const std::size_t offset : numeric_offsets) {
        for (const CalcReal value : {std::numeric_limits<CalcReal>::infinity(),
                                    -std::numeric_limits<CalcReal>::infinity(),
                                    std::numeric_limits<CalcReal>::quiet_NaN()}) {
            reset_record();set_number(offset, value);repair_checksum();
            rejected_as_defaults("nonfinite saved numeric field is rejected");
        }
    }
    reset_record();set_number(Wire::window + Wire::real_size, -10);repair_checksum();
    rejected_as_defaults("equal graph bounds are rejected");
    reset_record();set_number(Wire::window, -std::numeric_limits<CalcReal>::max());
    set_number(Wire::window + Wire::real_size, std::numeric_limits<CalcReal>::max());repair_checksum();
    rejected_as_defaults("overflowing graph span is rejected despite finite endpoints");
    for (const std::uint32_t row : {1000000001u, 0x80000000u, 0x7fffffffu}) {
        reset_record();write_u32(disk.record + Wire::table_row, row);repair_checksum();
        rejected_as_defaults("table row leaves safe space for visible navigation arithmetic");
    }
    reset_record();
    // Two used manual entries with the same row would make editing ambiguous.
    std::memset(disk.record + Wire::manual, 0, 2 * Wire::manual_slot_size);
    disk.record[Wire::manual] = disk.record[Wire::manual + Wire::manual_slot_size] = 1;
    repair_checksum();rejected_as_defaults("duplicate manual table row identifiers are rejected");
    reset_record();
    disk.record[Wire::stats + 2] = 3;repair_checksum();
    rejected_as_defaults("selected statistics row cannot skip beyond its selected list");
    reset_record();
    disk.record[Wire::stats] = 1;repair_checksum();
    rejected_as_defaults("a pending cell editor cannot belong to a statistics calculation tab");
    restore_saved();
}

void rng_and_transient_state() {
    disk = MemoryStorage{};boot();calculate("A=5");calculate("rand");
    input("rand+(A=91");
    press(Key::Second);
    check(calc_save_state() == PersistenceStatus::Saved, "pending random/assignment expression saves unevaluated");
    std::memcpy(saved, disk.record, sizeof(saved));
    calculate("rand");press(Key::Up);press(Key::Enter);
    char expected[kExpressionCapacity]{};std::strcpy(expected, calc_debug_home_expression());
    restore_saved();
    check(std::strcmp(calc_debug_home_expression(), "rand+(A=91") == 0,
          "restore preserves incomplete source without running its side effects");
    calculate("rand");press(Key::Up);press(Key::Enter);
    check(std::strcmp(calc_debug_home_expression(), expected) == 0, "RNG resumes at exactly its next saved value");
    restore_saved();
    check(result_is("A", "5"), "restoring a pending assignment does not change its variable");
    restore_saved();
    press(Key::Home);press(Key::Clear);press(Key::Square);
    check(std::strcmp(calc_debug_home_expression(), "Ans^(2)") == 0,
          "one-shot keyboard layers are transient across restart");
}

void full_capacity_round_trip() {
    disk = MemoryStorage{};boot();
    for (int value = 0; value < 12; ++value) {
        char expression[16]{};std::snprintf(expression, sizeof(expression), "%d+1", value);calculate(expression);
    }
    press(Key::YEquals);
    for (int equation = 0; equation < 10; ++equation) {
        repeat(Key::Digit1, kExpressionCapacity - 1);press(Key::Down);
    }
    press(Key::Home);
    char expression[kExpressionCapacity]{};
    std::memset(expression, '7', sizeof(expression) - 1);input(expression);repeat(Key::Left, 31);
    press(Key::Stat);
    for (int list = 0; list < kListCount; ++list) {
        for (int row = 0; row < kListCapacity; ++row) {
            char value[8]{};std::snprintf(value, sizeof(value), "%d", row + list * 128);
            for (const char* p = value; *p; ++p)
                press(static_cast<Key>(static_cast<int>(Key::Digit0) + *p - '0'));
            press(Key::Enter);
        }
        check(calc_debug_list(list)->count == kListCapacity, "all list slots can be populated before saving");
        press(Key::Right);
    }
    press(Key::Home);press(Key::Up);repeat(Key::Up, 14);
    check(calc_save_state() == PersistenceStatus::Saved, "maximum editors, history and six full lists fit the record");
    boot();
    check(calc_persistence_status() == PersistenceStatus::Restored, "maximum-capacity session restores");
    check(std::strcmp(calc_debug_home_expression(), expression) == 0,
          "maximum home expression survives without truncation");
    for (int list = 0; list < kListCount; ++list) for (int row = 0; row < kListCapacity; ++row)
        check(list_value(list, row, row + list * 128), "every committed list cell survives restart");
    check(calc_debug_history_selection() == 14, "an older selected history expression survives restart");
    check(calc_save_state() == PersistenceStatus::Unchanged, "maximum-capacity session remains byte stable");
    calc_render();
    check(calc_save_state() == PersistenceStatus::Unchanged, "restored history scrolling is derived without rewriting");
}

void restored_solver_cursor() {
    disk = MemoryStorage{};boot();press(Key::Math);press(Key::LetterC);
    check(calc_screen() == Screen::Solver, "semantic menu keys open the numeric solver");
    repeat(Key::Digit7, 70);calc_render();
    std::memcpy(reference_pixels, pixels, sizeof(pixels));
    check(calc_save_state() == PersistenceStatus::Saved, "long solver expression saves with its end cursor");
    boot();calc_render();
    check(calc_screen() == Screen::Solver, "solver screen resumes after restart");
    check(std::memcmp(reference_pixels, pixels, sizeof(pixels)) == 0,
          "restored long solver expression recomputes scrolling to keep its caret visible");
}

void save_frame(const char* filename) {
    if (screenshot_directory == nullptr) return;
    char path[512]{};std::snprintf(path, sizeof(path), "%s/%s.ppm", screenshot_directory, filename);
    std::FILE* file = std::fopen(path, "wb");
    check(file != nullptr, "requested review screenshot can be opened");
    if (file == nullptr) return;
    std::fprintf(file, "P6\n%d %d\n255\n", kLcdWidth, kLcdHeight);
    for (const Color pixel : pixels) {
        const unsigned char rgb[] = {static_cast<unsigned char>(((pixel >> 11) & 31) * 255 / 31),
                                    static_cast<unsigned char>(((pixel >> 5) & 63) * 255 / 63),
                                    static_cast<unsigned char>((pixel & 31) * 255 / 31)};
        std::fwrite(rgb, sizeof(rgb), 1, file);
    }
    check(std::fclose(file) == 0, "requested review screenshot is complete");
}

void type_number(const char* value) {
    for (const char* p = value; *p; ++p) {
        if (*p >= '0' && *p <= '9') press(static_cast<Key>(static_cast<int>(Key::Digit0) + *p - '0'));
        else if (*p == '-') press(Key::Subtract);
        else if (*p == '.') press(Key::Dot);
        else if (*p == 'E') press(Key::ConstE);
    }
}

void check_visible_cursor(int left, int top, int bottom, int right = kLcdWidth) {
    calc_render();std::memcpy(reference_pixels, pixels, sizeof(pixels));
    now += 500;calc_tick();calc_render();
    bool visible = false;
    bool bounded = true;
    for (int y = 0; y < kLcdHeight; ++y) for (int x = 0; x < kLcdWidth; ++x) {
        if (pixels[y * kLcdWidth + x] != reference_pixels[y * kLcdWidth + x]) {
            visible = true;
            bounded = bounded && x >= left && x < right && y >= top && y < bottom;
        }
    }
    check(visible, "numeric editor caret remains visible at every position");
    check(bounded, "cursor blink affects only the selected field beyond its label");
}

void numeric_field_navigation() {
    // This full-precision double spelling requires 24 visible characters,
    // exceeding the unscrolled value region in either numeric field.
    const char* value = "-2.2250738585072014E-308";
    for (const bool solver : {false, true}) {
        disk = MemoryStorage{};boot();
        if (solver) {
            press(Key::Math);press(Key::LetterC);repeat(Key::Down, 2);repeat(Key::Back, 32);
        } else {
            press(Key::Window);press(Key::Clear);
        }
        const int left = solver ? 92 : 104;
        const int top = solver ? 82 : 20;
        const int bottom = solver ? 101 : 39;
        calc_render();
        Color label[104 * 19]{};
        for (int y = top; y < bottom; ++y) for (int x = 0; x < left; ++x)
            label[(y - top) * left + x] = pixels[y * kLcdWidth + x];
        type_number(value);calc_render();save_frame(solver ? "solver-bound-long" : "window-number-long");
        const int length = static_cast<int>(std::strlen(value));
        for (int direction = 0; direction < 2; ++direction) {
            for (int cursor = 0; cursor <= length; ++cursor) {
                calc_render();
                bool label_intact = true;
                for (int y = top; y < bottom; ++y) for (int x = 0; x < left; ++x)
                    label_intact = label_intact && label[(y - top) * left + x] == pixels[y * kLcdWidth + x];
                check(label_intact, "horizontal numeric scrolling leaves its left label intact");
                check_visible_cursor(left, top, bottom);
                press(direction == 0 ? Key::Left : Key::Right);
            }
        }
        calc_render();
        check(calc_save_state() == PersistenceStatus::Saved, "long numeric draft persists without evaluation");
        boot();check_visible_cursor(left, top, bottom);
        check(calc_save_state() == PersistenceStatus::Unchanged, "numeric scrolling stays derived after restore");
    }

    disk = MemoryStorage{};boot();press(Key::Math);press(Key::LetterC);calc_render();
    Color label[52 * 34]{};
    for (int y = 22; y < 56; ++y) for (int x = 0; x < 52; ++x)
        label[(y - 22) * 52 + x] = pixels[y * kLcdWidth + x];
    repeat(Key::Digit7, 70);calc_render();save_frame("solver-expression-long");
    bool label_intact = true;
    for (int y = 22; y < 56; ++y) for (int x = 0; x < 52; ++x)
        label_intact = label_intact && label[(y - 22) * 52 + x] == pixels[y * kLcdWidth + x];
    check(label_intact, "long solver expression never paints over the EQ label");
    check_visible_cursor(52, 22, 56);
}

void manual_cell_navigation() {
    disk = MemoryStorage{};boot();press(Key::YEquals);press(Key::Digit4);press(Key::Digit2);
    press(Key::Table);calc_render();
    check(calc_millis_until_tick() == UINT32_MAX, "automatic table remains static without an editor cursor");
    press(Key::Window);repeat(Key::Down, 6);press(Key::Right);press(Key::Table);
    const char* value = "1234567890123456789012345678901";
    type_number(value);calc_render();save_frame("manual-table-long");
    Color stable[kLcdWidth * kLcdHeight]{};
    std::memcpy(stable, pixels, sizeof(pixels));
    check(calc_millis_until_tick() == 500, "selected manual-X cell advertises its visible blink deadline");
    const int length = static_cast<int>(std::strlen(value));
    for (int direction = 0; direction < 2; ++direction) {
        for (int cursor = 0; cursor <= length; ++cursor) {
            calc_render();
            bool outside_intact = true;
            for (int y = 0; y < kLcdHeight; ++y) for (int x = 0; x < kLcdWidth; ++x) {
                if (x <= 0 || x >= 63 || y <= 36 || y >= 52)
                    outside_intact = outside_intact && pixels[y * kLcdWidth + x] == stable[y * kLcdWidth + x];
            }
            check(outside_intact, "manual-X scrolling preserves borders, headers and adjacent Y cells");
            check_visible_cursor(1, 37, 52, 63);
            if (cursor < length) press(direction == 0 ? Key::Left : Key::Right);
        }
        if (direction == 0) press(Key::Left);  // The real left edge keeps this editor selected.
    }
    press(Key::Left);press(Key::Right);calc_render();
    now += 500;calc_tick();
    check(calc_needs_render() && calc_millis_until_tick() == 0, "idle manual-X blink schedules a frame");
    calc_render();
    check(calc_save_state() == PersistenceStatus::Saved, "long manual-X source and insertion point persist");
    boot();check_visible_cursor(1, 37, 52, 63);
    check(calc_save_state() == PersistenceStatus::Unchanged, "manual-X scrolling is derived after restart");
    press(Key::Right);calc_render();
    check(calc_millis_until_tick() == UINT32_MAX, "moving from manual-X to a Y column removes the blink timer");
}

}  // namespace

int main(int argc, char** argv) {
    if (argc > 1) screenshot_directory = argv[1];
    storage_lifecycle();
    durable_round_trip();
    malformed_headers_and_checksum();
    malformed_semantic_fields();
    rng_and_transient_state();
    full_capacity_round_trip();
    restored_solver_cursor();
    numeric_field_navigation();
    manual_cell_navigation();
    std::printf("Persistence independent review: %d checks, %d failures (%s)\n", checks, failures,
                sizeof(CalcReal) == sizeof(float) ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
