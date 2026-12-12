#include "calc/calculator.hpp"
#include "calc/graph.hpp"
#include "calc/number_format.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <limits>

namespace {
using namespace calc;
int checks = 0;
int failures = 0;
const char* section = "mapping";
const char* output_directory = nullptr;

void check(bool condition, const char* message) {
    ++checks;
    if (!condition && ++failures <= 40) std::printf("FAIL [%s]: %s\n", section, message);
}

CalcReal ulp(CalcReal value) {
    const CalcReal toward_zero = std::nextafter(value, CalcReal(0));
    const CalcReal away = std::nextafter(value, value < 0 ? -std::numeric_limits<CalcReal>::infinity()
                                                        : std::numeric_limits<CalcReal>::infinity());
    CalcReal result = std::fabs(value - toward_zero);
    if (std::isfinite(away)) result = std::max(result, std::fabs(away - value));
    return std::max(result, std::numeric_limits<CalcReal>::denorm_min());
}

bool valid_axis(CalcReal minimum, CalcReal maximum) {
    return std::isfinite(minimum) && std::isfinite(maximum) && maximum > minimum &&
           std::isfinite(maximum - minimum);
}

bool valid_window(const GraphWindow& window) {
    return valid_axis(window.xmin, window.xmax) && valid_axis(window.ymin, window.ymax);
}

void mapping_for_axis(CalcReal minimum, CalcReal maximum) {
    const GraphWindow window{minimum, maximum, minimum, maximum};
    const CalcReal span = maximum - minimum;
    check(valid_window(window), "oracle supplies a finite ordered finite-span window");
    int x = -12345;
    int y = 12345;
    check(graph_to_screen(window, minimum, maximum, x, y) && x == 0 && y == 0,
          "upper left endpoint maps exactly");
    check(graph_to_screen(window, maximum, minimum, x, y) && x == kLcdWidth - 1 && y == kLcdHeight - 1,
          "lower right endpoint maps exactly");
    check(screen_to_graph_x(window, 0) == minimum && screen_to_graph_x(window, kLcdWidth - 1) == maximum &&
          screen_to_graph_y(window, 0) == maximum && screen_to_graph_y(window, kLcdHeight - 1) == minimum,
          "inverse mapping preserves every endpoint exactly");

    for (int axis = 0; axis < 2; ++axis) {
        const int pixels = axis == 0 ? kLcdWidth : kLcdHeight;
        CalcReal previous = axis == 0 ? minimum : maximum;
        for (int pixel = 0; pixel < pixels; ++pixel) {
            const CalcReal value = axis == 0 ? screen_to_graph_x(window, pixel) : screen_to_graph_y(window, pixel);
            check(std::isfinite(value) && value >= minimum && value <= maximum,
                  "every inverse viewport coordinate is finite and inside its axis");
            check(axis == 0 ? value >= previous : value <= previous, "inverse mapping is monotone");
            previous = value;
            int sx = -1;
            int sy = -1;
            const bool mapped = axis == 0 ? graph_to_screen(window, value, maximum, sx, sy)
                                         : graph_to_screen(window, minimum, value, sx, sy);
            check(mapped, "inverse coordinates remain forward-mappable");
            if (mapped) {
                // When the axis has fewer representable values than pixels,
                // collisions are inevitable. Bound them by its endpoint ULP;
                // broad ranges still have a one-pixel round-trip allowance.
                const CalcReal quantum = std::max({ulp(minimum), ulp(maximum), ulp(value)});
                const double allowance = std::ceil(std::min(1.0, static_cast<double>(quantum / span)) * (pixels - 1)) + 1;
                check(std::abs((axis == 0 ? sx : sy) - pixel) <= allowance,
                      "coordinate round trip stays within representable quantization");
            }
        }
    }
}

void finite_mapping() {
    section = "finite mapping";
    const CalcReal maximum = std::numeric_limits<CalcReal>::max();
    const CalcReal normal = std::numeric_limits<CalcReal>::min();
    const CalcReal least = std::numeric_limits<CalcReal>::denorm_min();
    const CalcReal axes[][2] = {
        {-10, 10}, {0, 1}, {-1, 0}, {0, least}, {-least, least},
        {normal / 2, normal}, {normal, std::nextafter(normal, maximum)},
        {1, std::nextafter(CalcReal(1), maximum)}, {-1, std::nextafter(CalcReal(-1), CalcReal(0))},
        {maximum / 2, maximum}, {-maximum, -maximum / 2}, {-maximum / 2, maximum / 2},
        {0, maximum}, {-maximum, 0}, {std::nextafter(maximum, CalcReal(0)), maximum}
    };
    for (const auto& axis : axes) mapping_for_axis(axis[0], axis[1]);
    // Power-of-two scaling spans all normal exponent bins without depending on
    // a decimal parser or an external numerical library.
    for (int exponent = std::numeric_limits<CalcReal>::min_exponent;
         exponent < std::numeric_limits<CalcReal>::max_exponent - 2; exponent += 31) {
        const CalcReal scale = std::ldexp(CalcReal(1), exponent);
        mapping_for_axis(-scale, scale);
        mapping_for_axis(scale, scale + scale / 2);
    }
}

void invalid_mapping() {
    section = "invalid mapping";
    const CalcReal maximum = std::numeric_limits<CalcReal>::max();
    const CalcReal infinity = std::numeric_limits<CalcReal>::infinity();
    const CalcReal nan = std::numeric_limits<CalcReal>::quiet_NaN();
    const CalcReal axes[][2] = {{0, 0}, {1, -1}, {nan, 1}, {-1, nan},
                               {-infinity, 1}, {-1, infinity}, {-maximum, maximum}};
    for (const auto& axis : axes) {
        for (int selected = 0; selected < 2; ++selected) {
            GraphWindow window{-1, 1, -1, 1};
            if (selected == 0) { window.xmin = axis[0];window.xmax = axis[1]; }
            else { window.ymin = axis[0];window.ymax = axis[1]; }
            int sx = 87;
            int sy = 93;
            check(!graph_to_screen(window, 0, 0, sx, sy) && sx == 87 && sy == 93,
                  "invalid forward mapping rejects without changing outputs");
            check(std::isnan(selected == 0 ? screen_to_graph_x(window, 17) : screen_to_graph_y(window, 17)),
                  "inverse mapping rejects its invalid relevant axis");
            check(std::isfinite(selected == 0 ? screen_to_graph_y(window, 17) : screen_to_graph_x(window, 17)),
                  "inverse mapping does not depend on the unrelated axis");
        }
    }
    const GraphWindow window{-1, 1, -1, 1};
    for (const CalcReal invalid : {nan, infinity, -infinity, maximum, -maximum, CalcReal(10), CalcReal(-10)}) {
        for (int selected = 0; selected < 2; ++selected) {
            int sx = 87;
            int sy = 93;
            check(!graph_to_screen(window, selected == 0 ? invalid : 0, selected == 0 ? 0 : invalid, sx, sy) &&
                  sx == 87 && sy == 93, "offscreen or nonfinite point leaves output coordinates untouched");
        }
    }
}

void helper_contract() {
    section = "helper contract";
    const CalcReal maximum = std::numeric_limits<CalcReal>::max();
    const CalcReal infinity = std::numeric_limits<CalcReal>::infinity();
    const CalcReal nan = std::numeric_limits<CalcReal>::quiet_NaN();
    const GraphWindow window{-1, 1, -1, 1};
    check(graph_window_valid(window) && graph_axis_valid(0, std::numeric_limits<CalcReal>::denorm_min()),
          "shared validity accepts ordinary and smallest representable axes");
    for (CalcReal invalid : {nan, infinity, -infinity}) {
        check(std::isnan(graph_axis_value(-1, 1, invalid)), "nonfinite interpolation fraction is rejected");
        check(std::isnan(graph_axis_fraction(-1, 1, invalid)), "nonfinite source coordinate is rejected");
        check(!graph_axis_valid(invalid, 1) && !graph_axis_valid(-1, invalid), "nonfinite bound is rejected");
    }
    for (const auto& axis : {GraphWindow{0, 0, -1, 1}, GraphWindow{1, -1, -1, 1},
                             GraphWindow{-maximum, maximum, -1, 1}}) {
        check(!graph_window_valid(axis), "shared window validity rejects collapsed, reversed, and infinite span");
        check(std::isnan(graph_axis_value(axis.xmin, axis.xmax, CalcReal(0.5))) &&
              std::isnan(graph_axis_fraction(axis.xmin, axis.xmax, 0)), "axis helpers reject invalid finite bounds");
    }
    int sx = 71;
    int sy = 83;
    for (const auto& viewport : {GraphWindow{-1, 239, 0, 0}, GraphWindow{0, 240, 0, 0},
                                 GraphWindow{30, 30, 0, 0}, GraphWindow{40, 30, 0, 0}}) {
        check(!graph_to_viewport(window, 0, 0, int(viewport.xmin), int(viewport.xmax), sx, sy) && sx == 71 && sy == 83,
              "invalid viewport rows preserve both output coordinates");
    }
    check(graph_to_viewport(window, -1, 1, 18, 239, sx, sy) && sx == 0 && sy == 18,
          "inset plot viewport preserves the upper-left endpoint");
    check(graph_to_viewport(window, 1, -1, 18, 239, sx, sy) && sx == 319 && sy == 239,
          "inset plot viewport preserves the lower-right endpoint");
    check(graph_to_viewport(window, -2, 2, 18, 239, sx, sy) && sx < 0 && sy < 18,
          "bounded offscreen points remain available to line clipping");
    sx = 71;sy = 83;
    check(!graph_to_viewport(window, maximum, 0, 18, 239, sx, sy) && sx == 71 && sy == 83,
          "unbounded clipping coordinate is rejected before integer conversion");
    check(graph_axis_fraction(-maximum / 2, maximum / 2, maximum) == CalcReal(1.5),
          "finite offscreen ratio survives overflowing raw subtraction");
    for (int pixel : {std::numeric_limits<int>::min(), std::numeric_limits<int>::max()}) {
        check(std::isfinite(screen_to_graph_x(window, pixel)) && std::isfinite(screen_to_graph_y(window, pixel)),
              "integer-limit inverse coordinates extrapolate without integer overflow");
    }
}

struct GuardedDisplay {
    Color before[32];
    Color pixels[kLcdWidth * kLcdHeight];
    Color after[32];
} display;
Color reference[kLcdWidth * kLcdHeight];
unsigned char record[kSessionSnapshotSize];
bool record_present = false;
std::uint32_t now = 0;
bool storage_read(void*, const char*, void* output, std::size_t size) {
    if (!record_present || size != sizeof(record)) return false;
    std::memcpy(output, record, size);return true;
}
bool storage_write(void*, const char*, const void* input, std::size_t size) {
    if (size != sizeof(record)) return false;
    std::memcpy(record, input, size);record_present = true;return true;
}
std::uint32_t clock_millis(void*) { return now; }
Platform platform{{display.pixels, kLcdWidth, kLcdHeight}, {nullptr, storage_read, storage_write},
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
          "graph rendering preserves both framebuffer canaries");
    check(!calc_needs_render(), "graph rendering consumes pending changes");
}

CalcReal read_number(std::size_t offset) {
    std::uint64_t bits = 0;
    for (std::size_t i = 0; i < sizeof(CalcReal); ++i) bits |= std::uint64_t(record[offset + i]) << (8 * i);
    CalcReal result = 0;
    if (sizeof(CalcReal) == 4) {
        const std::uint32_t narrow = static_cast<std::uint32_t>(bits);std::memcpy(&result, &narrow, 4);
    } else std::memcpy(&result, &bits, 8);
    return result;
}

GraphWindow saved_window() {
    // Session-v1 is an explicit format, independent of CalculatorState layout.
    // Inspect its durable window through public storage hooks, with no private
    // core inclusion or test-only mutation of calculator state.
    constexpr std::size_t offset = 24 + 26 * (1 + 2 * sizeof(CalcReal)) + 2 * sizeof(CalcReal) + 4 + 3 +
                                   97 + 1 + 8 * 161 + 2 + 10 * 97 + 1;
    const PersistenceStatus status = calc_save_state();
    check(status == PersistenceStatus::Saved || status == PersistenceStatus::Unchanged,
          "graph state remains valid and savable after navigation");
    check(record[8] == 1 && record[9] == 0 && record[10] == sizeof(CalcReal), "durable window fixture uses session-v1");
    return {read_number(offset), read_number(offset + sizeof(CalcReal)),
            read_number(offset + 2 * sizeof(CalcReal)), read_number(offset + 3 * sizeof(CalcReal))};
}

bool same_window(const GraphWindow& a, const GraphWindow& b) {
    return a.xmin == b.xmin && a.xmax == b.xmax && a.ymin == b.ymin && a.ymax == b.ymax;
}

void type_number(CalcReal value) {
    char text[kNumberBufferCapacity]{};
    check(format_number(value, text, sizeof(text)), "full-precision window value fits its editor");
    for (const char* p = text; *p; ++p) {
        if (*p >= '0' && *p <= '9') press(static_cast<Key>(static_cast<int>(Key::Digit0) + *p - '0'));
        else if (*p == '-') press(Key::Subtract);
        else if (*p == '+') press(Key::Add);
        else if (*p == '.') press(Key::Dot);
        else if (*p == 'E') press(Key::ConstE);
    }
}

void set_window(const GraphWindow& window) {
    press(Key::Window);repeat(Key::Up, 7);
    const CalcReal values[] = {window.xmin, window.xmax, window.ymin, window.ymax};
    for (int row = 0; row < 4; ++row) {
        press(Key::Clear);type_number(values[row]);press(Key::Enter);
        if (row < 3) press(Key::Down);
    }
    check(same_window(saved_window(), window), "Window honors every entered valid bound exactly");
}

void save_frame(const char* name) {
    if (output_directory == nullptr) return;
    char path[512]{};std::snprintf(path, sizeof(path), "%s/%s.ppm", output_directory, name);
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

void window_and_render() {
    section = "window/render";
    const CalcReal maximum = std::numeric_limits<CalcReal>::max();
    const CalcReal normal = std::numeric_limits<CalcReal>::min();
    const CalcReal least = std::numeric_limits<CalcReal>::denorm_min();
    const CalcReal axes[][2] = {{CalcReal(1e-12), CalcReal(2e-12)}, {0, least}, {-least, least},
        {normal, normal * 2}, {1, std::nextafter(CalcReal(1), maximum)},
        {CalcReal(1e30), std::nextafter(CalcReal(1e30), maximum)},
        {maximum / 2, maximum}, {-maximum, -maximum / 2}, {-maximum / 2, maximum / 2}};
    for (const auto& axis : axes) {
        fresh();press(Key::YEquals);press(Key::X);
        const GraphWindow requested{axis[0], axis[1], axis[0], axis[1]};
        set_window(requested);press(Key::Graph);render();
        check(same_window(saved_window(), requested), "render never broadens or replaces a valid requested window");
        check(calc_debug_last_graph_evaluations() <= kLcdWidth, "one graph curve has bounded pixel sampling");
        const int red = static_cast<int>(std::count(std::begin(display.pixels), std::end(display.pixels), Color(0xf800)));
        check(red > 0, "Y=X has visible curve pixels at each tested scale");
        press(Key::Trace);render();
        check(calc_millis_until_tick() == 500, "finite extreme Y=X supports an active trace cursor");
        std::memcpy(reference, display.pixels, sizeof(reference));now += 500;calc_tick();render();
        check(std::memcmp(reference, display.pixels, sizeof(reference)) != 0, "trace cursor remains visible while blinking");
        press(Key::Right);render();press(Key::Left);render();
        check(valid_window(saved_window()), "trace stepping preserves valid extreme bounds");
        calc_init(platform);render();
        check(calc_persistence_status() == PersistenceStatus::Restored,
              "extreme graph state restarts through the public session hook");
    }
    fresh();press(Key::YEquals);press(Key::X);
    set_window({CalcReal(-1e-12), CalcReal(1e-12), CalcReal(-1e-12), CalcReal(1e-12)});
    press(Key::Graph);render();save_frame("graph-tiny-range");
    press(Key::Trace);render();save_frame("graph-tiny-trace");
}

void navigation_preservation() {
    section = "navigation";
    fresh();press(Key::YEquals);press(Key::X);press(Key::Graph);render();
    const GraphWindow original = saved_window();
    press(Key::Right);render();
    const GraphWindow right = saved_window();
    check(right.xmin > original.xmin && right.xmax > original.xmax &&
          right.ymin == original.ymin && right.ymax == original.ymax,
          "ordinary graph arrows pan and retain the change through redraw");
    press(Key::Left);render();
    check(same_window(saved_window(), original), "ordinary inverse pan restores a simple starting window");

    const CalcReal maximum = std::numeric_limits<CalcReal>::max();
    const CalcReal least = std::numeric_limits<CalcReal>::denorm_min();
    const GraphWindow windows[] = {{maximum / 2, maximum, -1, 1}, {-maximum, -maximum / 2, -1, 1},
                                  {0, least, 0, least}, {1, std::nextafter(CalcReal(1), maximum), -1, 1}};
    for (const auto& requested : windows) {
        fresh();press(Key::YEquals);press(Key::X);set_window(requested);press(Key::Graph);render();
        const Key directions[] = {Key::Right, Key::Left, Key::Up, Key::Down};
        for (Key key : directions) {
            press(key);render();check(valid_window(saved_window()), "pan never stores collapsed or nonfinite bounds");
        }
        for (Key key : {Key::Add, Key::Subtract}) {
            for (int i = 0; i < 8; ++i) {
                press(Key::Zoom);press(key);render();
                check(valid_window(saved_window()), "repeated zooms keep representable finite bounds");
            }
        }
        press(Key::Trace);render();
        type_number(maximum);press(Key::Enter);render();
        check(valid_window(saved_window()), "a distant trace jump cannot corrupt the current window");
        press(Key::Clear);press(Key::Home);press(Key::Clear);press(Key::Digit2);press(Key::Add);press(Key::Digit3);
        press(Key::Enter);press(Key::Up);press(Key::Enter);
        check(std::strcmp(calc_debug_home_expression(), "5") == 0, "ordinary arithmetic remains recoverable after extreme navigation");
    }
}

void rejected_navigation() {
    section = "atomic navigation";
    const CalcReal maximum = std::numeric_limits<CalcReal>::max();
    const CalcReal least = std::numeric_limits<CalcReal>::denorm_min();
    fresh();set_window({maximum / 2, maximum, -1, 1});press(Key::Graph);render();
    const GraphWindow pan_before = saved_window();
    press(Key::Right);render();
    check(same_window(saved_window(), pan_before), "overflowing ordinary pan retains every axis bound");
    press(Key::Zoom);press(Key::Right);render();
    check(same_window(saved_window(), pan_before), "overflowing accelerated pan retains every axis bound");

    for (const auto& fixture : {GraphWindow{-maximum / 2, maximum / 2, -1, 1}, GraphWindow{0, least, -1, 1}}) {
        fresh();set_window(fixture);press(Key::Graph);render();
        const GraphWindow before = saved_window();
        press(Key::Zoom);press(fixture.xmin == 0 ? Key::Add : Key::Subtract);render();
        check(same_window(saved_window(), before), "zoom rejects both axes atomically when one would become invalid");
    }

    fresh();press(Key::YEquals);press(Key::Digit2);press(Key::Multiply);press(Key::X);
    set_window({-maximum / 4, 0, -maximum / 2, 0});press(Key::Graph);press(Key::Trace);render();
    const GraphWindow trace_before = saved_window();
    type_number(maximum / 2);press(Key::Enter);render();
    check(same_window(saved_window(), trace_before),
          "trace jump preserves the whole window if only its Y expansion is unrepresentable");
}

void narrow_trace_movement() {
    section = "narrow trace";
    const CalcReal maximum = std::numeric_limits<CalcReal>::max();
    const CalcReal axes[][2] = {{0, std::numeric_limits<CalcReal>::denorm_min()},
                               {1, std::nextafter(CalcReal(1), maximum)}};
    for (const auto& axis : axes) {
        fresh();press(Key::YEquals);press(Key::X);set_window({axis[0], axis[1], axis[0], axis[1]});
        press(Key::Graph);press(Key::Trace);render();
        repeat(Key::Left, 201);render();
        std::memcpy(reference, display.pixels, sizeof(reference));
        press(Key::Right);render();
        check(std::memcmp(reference, display.pixels, sizeof(reference)) != 0,
              "trace Right reaches the next representable point without invisible duplicate-grid steps");
        std::memcpy(reference, display.pixels, sizeof(reference));
        press(Key::Left);render();
        check(std::memcmp(reference, display.pixels, sizeof(reference)) != 0,
              "trace Left reaches the preceding representable point without invisible duplicate-grid steps");
    }
}
}  // namespace

int main(int argc, char** argv) {
    const bool mapping_only = argc > 1 && std::strcmp(argv[1], "--mapping-only") == 0;
    if (argc > 1 && !mapping_only) output_directory = argv[1];
    finite_mapping();
    invalid_mapping();
    helper_contract();
    if (!mapping_only) {
        window_and_render();
        navigation_preservation();
        rejected_navigation();
        narrow_trace_movement();
    }
    std::printf("Independent graph review: %d checks, %d failures (%s)\n", checks, failures,
                sizeof(CalcReal) == sizeof(float) ? "float" : "double");
    return failures == 0 ? 0 : 1;
}
