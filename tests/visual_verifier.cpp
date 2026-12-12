#include "calc/calculator.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

constexpr calc::Color kWhite = 0xffff;
constexpr calc::Color kGray = 0xbdf7;
using Frame = std::vector<calc::Color>;

int g_failures = 0;

void check(bool condition, const char* name) {
    if (!condition) {
        std::printf("FAIL: %s\n", name);
        ++g_failures;
    }
}

struct TestClock {
    std::uint32_t now;
};

std::uint32_t clock_millis(void* context) {
    return static_cast<TestClock*>(context)->now;
}

struct Harness {
    std::array<calc::Color, calc::kLcdWidth * calc::kLcdHeight> pixels{};
    TestClock clock{0};
    calc::Platform platform{};

    void init() {
        pixels.fill(kWhite);
        platform = {};
        platform.display = {pixels.data(), calc::kLcdWidth, calc::kLcdHeight};
        platform.clock = {&clock, clock_millis};
        clock.now = 0;
        calc::calc_init(platform);
    }

    void press(calc::Key key) {
        calc::calc_key_down(key);
        calc::calc_key_up(key);
    }

    Frame render() {
        calc::calc_render();
        return Frame(pixels.begin(), pixels.end());
    }

    Frame render_cursor_off() {
        clock.now += 500;
        calc::calc_tick();
        return render();
    }

    Frame render_cursor_on() {
        clock.now += 500;
        calc::calc_tick();
        return render();
    }
};

void save_ppm(const std::filesystem::path& path, const Frame& pixels) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << "P6\n" << calc::kLcdWidth << " " << calc::kLcdHeight << "\n255\n";
    for (calc::Color pixel : pixels) {
        const unsigned char r = static_cast<unsigned char>(((pixel >> 11u) & 0x1fu) * 255u / 31u);
        const unsigned char g = static_cast<unsigned char>(((pixel >> 5u) & 0x3fu) * 255u / 63u);
        const unsigned char b = static_cast<unsigned char>((pixel & 0x1fu) * 255u / 31u);
        out.put(static_cast<char>(r));
        out.put(static_cast<char>(g));
        out.put(static_cast<char>(b));
    }
}

void write_u16(std::ofstream& out, std::uint16_t value) {
    out.put(static_cast<char>(value & 0xffu));
    out.put(static_cast<char>((value >> 8u) & 0xffu));
}

void write_u32(std::ofstream& out, std::uint32_t value) {
    out.put(static_cast<char>(value & 0xffu));
    out.put(static_cast<char>((value >> 8u) & 0xffu));
    out.put(static_cast<char>((value >> 16u) & 0xffu));
    out.put(static_cast<char>((value >> 24u) & 0xffu));
}

void save_bmp(const std::filesystem::path& path, const Frame& pixels) {
    constexpr int row_stride = ((calc::kLcdWidth * 3 + 3) / 4) * 4;
    constexpr std::uint32_t pixel_bytes = row_stride * calc::kLcdHeight;
    constexpr std::uint32_t header_bytes = 14 + 40;
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out.put('B');
    out.put('M');
    write_u32(out, header_bytes + pixel_bytes);
    write_u16(out, 0);
    write_u16(out, 0);
    write_u32(out, header_bytes);
    write_u32(out, 40);
    write_u32(out, calc::kLcdWidth);
    write_u32(out, calc::kLcdHeight);
    write_u16(out, 1);
    write_u16(out, 24);
    write_u32(out, 0);
    write_u32(out, pixel_bytes);
    write_u32(out, 2835);
    write_u32(out, 2835);
    write_u32(out, 0);
    write_u32(out, 0);
    for (int y = calc::kLcdHeight - 1; y >= 0; --y) {
        int bytes = 0;
        for (int x = 0; x < calc::kLcdWidth; ++x) {
            const calc::Color pixel = pixels[y * calc::kLcdWidth + x];
            const unsigned char r = static_cast<unsigned char>(((pixel >> 11u) & 0x1fu) * 255u / 31u);
            const unsigned char g = static_cast<unsigned char>(((pixel >> 5u) & 0x3fu) * 255u / 63u);
            const unsigned char b = static_cast<unsigned char>((pixel & 0x1fu) * 255u / 31u);
            out.put(static_cast<char>(b));
            out.put(static_cast<char>(g));
            out.put(static_cast<char>(r));
            bytes += 3;
        }
        while (bytes < row_stride) {
            out.put('\0');
            ++bytes;
        }
    }
}

void save_screenshot(const std::filesystem::path& path_without_extension,
                     const Frame& pixels) {
    save_ppm(path_without_extension.string() + ".ppm", pixels);
    save_bmp(path_without_extension.string() + ".bmp", pixels);
}

int changed_pixels(const Frame& a, const Frame& b) {
    int changed = 0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a[i] != b[i]) {
            ++changed;
        }
    }
    return changed;
}

int non_white_count(const Frame& pixels) {
    int count = 0;
    for (calc::Color pixel : pixels) {
        if (pixel != kWhite) {
            ++count;
        }
    }
    return count;
}

bool edge_is_clean(const Frame& pixels) {
    for (int y = 0; y < calc::kLcdHeight; ++y) {
        if (pixels[y * calc::kLcdWidth] != kWhite || pixels[y * calc::kLcdWidth + calc::kLcdWidth - 1] != kWhite) {
            return false;
        }
    }
    for (int x = 0; x < calc::kLcdWidth; ++x) {
        if (pixels[x] != kWhite || pixels[(calc::kLcdHeight - 1) * calc::kLcdWidth + x] != kWhite) {
            return false;
        }
    }
    return true;
}

int row_non_white_non_gray(const Frame& pixels, int y) {
    int count = 0;
    if (y < 0 || y >= calc::kLcdHeight) {
        return 0;
    }
    for (int x = 0; x < calc::kLcdWidth; ++x) {
        const calc::Color pixel = pixels[y * calc::kLcdWidth + x];
        if (pixel != kWhite && pixel != kGray) {
            ++count;
        }
    }
    return count;
}

bool separators_have_clearance(const Frame& pixels) {
    int separators = 0;
    for (int y = 1; y < calc::kLcdHeight - 1; ++y) {
        int gray = 0;
        for (int x = 0; x < calc::kLcdWidth; ++x) {
            if (pixels[y * calc::kLcdWidth + x] == kGray) {
                ++gray;
            }
        }
        if (gray >= 20) {
            ++separators;
            if (row_non_white_non_gray(pixels, y - 1) > 6 || row_non_white_non_gray(pixels, y + 1) > 6) {
                return false;
            }
        }
    }
    return separators > 0;
}

bool cursor_blink_visible(Harness& h) {
    const Frame cursor_on = h.render();
    const Frame cursor_off = h.render_cursor_off();
    h.render_cursor_on();
    return changed_pixels(cursor_on, cursor_off) >= 4;
}

void enter_expression(Harness& h, const char* expression) {
    calc::calc_debug_set_home_expression(expression, static_cast<int>(std::strlen(expression)));
    h.press(calc::Key::Enter);
}

void test_layout_measurement() {
    const char* expressions[] = {
        "sqrt(3)",
        "3^2",
        "()/()",
        "(sqrt(3))/(2^3)",
        "((sqrt(1+2))/(3^4))/(5+6)",
        "(1)/((2)/((3)/(sqrt(4^5))))",
        "1234567890+1234567890+1234567890+1234567890+1234567890+1234567890+1234567890+1234567890+1234",
    };
    for (const char* expression : expressions) {
        calc::LayoutDebugInfo info{};
        check(calc::calc_debug_layout_expression(expression, info), "layout debug expression does not overflow");
        check(info.width > 0 && info.height > 0 && info.anchor_count > 0, "layout debug expression has measurable output");
    }

    calc::LayoutDebugInfo top_sqrt{};
    check(calc::calc_debug_layout_expression("sqrt(12)+3", top_sqrt) && top_sqrt.large_text_count >= 3 &&
              top_sqrt.small_text_count == 0 && top_sqrt.sqrt_count == 1,
          "top-level sqrt keeps large font");

    calc::LayoutDebugInfo fraction_sqrt{};
    check(calc::calc_debug_layout_expression("(sqrt(12))/(3)", fraction_sqrt) && fraction_sqrt.small_text_count >= 3 &&
              fraction_sqrt.large_text_count == 0 && fraction_sqrt.fraction_count >= 1 && fraction_sqrt.sqrt_count >= 1,
          "fraction contents use small font including sqrt body");

    calc::LayoutDebugInfo exponent_sqrt{};
    check(calc::calc_debug_layout_expression("2^sqrt(3)", exponent_sqrt) && exponent_sqrt.large_text_count >= 1 &&
              exponent_sqrt.small_text_count >= 1 && exponent_sqrt.sqrt_count >= 1 && exponent_sqrt.superscript_count >= 1,
          "sqrt inside exponent remains small and distinct");

    calc::LayoutDebugInfo fraction_exponent{};
    check(calc::calc_debug_layout_expression("(2^3)/(sqrt(4))", fraction_exponent) && fraction_exponent.fraction_count >= 1 &&
              fraction_exponent.superscript_count >= 1 && fraction_exponent.sqrt_count >= 1 && fraction_exponent.small_text_count >= 3,
          "exponent and sqrt inside fraction remain distinct");
}

void test_cursor_and_navigation(const std::filesystem::path& out_dir) {
    Harness h;
    h.init();
    auto empty_home = h.render();
    save_screenshot(out_dir / "00_empty_home_no_base_placeholder", empty_home);
    int input_pixels = 0;
    for (int y = 188; y < calc::kLcdHeight; ++y) {
        for (int x = 0; x < calc::kLcdWidth; ++x) {
            if (empty_home[y * calc::kLcdWidth + x] != kWhite) ++input_pixels;
        }
    }
    check(input_pixels < 120, "empty base-level input has no dotted placeholder box");
    check(non_white_count(empty_home) > 120, "empty home offers visible function and graph guidance");

    calc::calc_debug_set_home_expression("3^2+5", 2);
    auto exponent_cursor = h.render();
    save_screenshot(out_dir / "01_exponent_cursor", exponent_cursor);
    auto exponent_cursor_off = h.render_cursor_off();
    check(changed_pixels(exponent_cursor, exponent_cursor_off) >= 4, "exponent cursor blink is visible");
    h.render_cursor_on();
    h.press(calc::Key::Right);
    check(calc::calc_debug_home_cursor() == 3, "right exits non-empty exponent in one press");
    auto after_exponent = h.render();
    save_screenshot(out_dir / "02_exponent_after_right", after_exponent);
    check(changed_pixels(exponent_cursor, after_exponent) > 2, "exponent right arrow has visible effect");
    check(cursor_blink_visible(h), "baseline cursor after exponent blink is visible");
    h.press(calc::Key::Left);
    check(calc::calc_debug_home_cursor() == 2, "left re-enters exponent in one press");
    check(cursor_blink_visible(h), "exponent cursor after left blink is visible");

    h.init();
    calc::calc_debug_set_home_expression("()/()", 1);
    auto numerator = h.render();
    save_screenshot(out_dir / "03_empty_fraction_numerator", numerator);
    auto numerator_off = h.render_cursor_off();
    check(changed_pixels(numerator, numerator_off) >= 4, "fraction numerator cursor blink is visible");
    h.render_cursor_on();
    h.press(calc::Key::Right);
    check(calc::calc_debug_home_cursor() == 4, "right moves empty numerator to denominator in one press");
    auto denominator = h.render();
    save_screenshot(out_dir / "04_empty_fraction_denominator", denominator);
    check(changed_pixels(numerator, denominator) > 2, "fraction right arrow has visible effect");
    check(cursor_blink_visible(h), "fraction denominator cursor blink is visible");
    h.press(calc::Key::Up);
    check(calc::calc_debug_home_cursor() == 1, "up moves denominator to numerator in one press");
    h.press(calc::Key::Down);
    check(calc::calc_debug_home_cursor() == 4, "down moves numerator to denominator in one press");

    h.init();
    calc::calc_debug_set_home_expression("()/(2)", 1);
    h.press(calc::Key::Delete);
    check(std::strcmp(calc::calc_debug_home_expression(), "") == 0,
          "delete on blank numerator removes whole fraction and denominator contents");
    auto deleted_num_fraction = h.render();
    save_screenshot(out_dir / "05_delete_blank_numerator_fraction", deleted_num_fraction);

    calc::calc_debug_set_home_expression("(2)/()", 5);
    h.press(calc::Key::Delete);
    check(std::strcmp(calc::calc_debug_home_expression(), "") == 0,
          "delete on blank denominator removes whole fraction and numerator contents");
    auto deleted_den_fraction = h.render();
    save_screenshot(out_dir / "06_delete_blank_denominator_fraction", deleted_den_fraction);

    calc::calc_debug_set_home_expression("2^(3+2)", 3);
    h.press(calc::Key::Left);
    check(calc::calc_debug_home_cursor() == 1,
          "left from exponent start lands on right side of adjacent base character");
    calc::calc_debug_set_home_expression("2^3+2", 2);
    h.press(calc::Key::Left);
    check(calc::calc_debug_home_cursor() == 1,
          "left from simple exponent start lands on right side of adjacent base character");
}

void test_exponent_editing_sequences(const std::filesystem::path& out_dir) {
    Harness h;
    h.init();
    h.press(calc::Key::Digit2);
    h.press(calc::Key::Power);
    h.press(calc::Key::Digit3);
    h.press(calc::Key::Add);
    h.press(calc::Key::Digit2);
    check(std::strcmp(calc::calc_debug_home_expression(), "2^(3+2)") == 0,
          "operators typed after power remain inside hidden exponent group");
    auto exponent_sum = h.render();
    save_screenshot(out_dir / "07_exponent_operator_sequence", exponent_sum);
    check(cursor_blink_visible(h), "cursor remains visible inside exponent after operator sequence");
    h.press(calc::Key::Right);
    h.press(calc::Key::Add);
    h.press(calc::Key::Digit5);
    check(std::strcmp(calc::calc_debug_home_expression(), "2^(3+2)+5") == 0,
          "right arrow explicitly exits exponent group before baseline insertion");
    auto exponent_exited = h.render();
    save_screenshot(out_dir / "08_exponent_after_explicit_exit", exponent_exited);
    check(changed_pixels(exponent_sum, exponent_exited) > 20, "explicit exponent exit has visible effect");

    h.init();
    h.press(calc::Key::Digit2);
    h.press(calc::Key::Power);
    h.press(calc::Key::LParen);
    h.press(calc::Key::Digit5);
    h.press(calc::Key::Add);
    h.press(calc::Key::Digit5);
    check(std::strcmp(calc::calc_debug_home_expression(), "2^((5+5))") == 0,
          "open parenthesis inside exponent shows auto closing parenthesis");
    auto open_paren = h.render();
    save_screenshot(out_dir / "09_exponent_open_parenthesis_visible", open_paren);
    h.press(calc::Key::RParen);
    check(std::strcmp(calc::calc_debug_home_expression(), "2^((5+5))") == 0,
          "typed closing parenthesis replaces exponent placeholder");
    auto closed_paren = h.render();
    save_screenshot(out_dir / "10_exponent_closed_parenthesis_visible", closed_paren);
    check(changed_pixels(open_paren, closed_paren) > 2, "closing parenthesis has visible exponent-local effect");

    h.init();
    h.press(calc::Key::Digit2);
    h.press(calc::Key::Power);
    h.press(calc::Key::Fraction);
    h.press(calc::Key::Digit2);
    h.press(calc::Key::Down);
    h.press(calc::Key::Digit2);
    check(std::strcmp(calc::calc_debug_home_expression(), "2^((2)/(2))") == 0,
          "fraction typed after power remains inside exponent group");
    auto exponent_fraction = h.render();
    save_screenshot(out_dir / "11_fraction_inside_exponent", exponent_fraction);
    check(non_white_count(exponent_fraction) > 80, "fraction inside exponent renders visible output");

    h.press(calc::Key::Right);
    h.press(calc::Key::Add);
    h.press(calc::Key::Digit1);
    auto exponent_fraction_plus = h.render();
    save_screenshot(out_dir / "12_fraction_inside_exponent_with_plus", exponent_fraction_plus);
    check(changed_pixels(exponent_fraction, exponent_fraction_plus) > 10,
          "fraction inside exponent remains aligned when followed by plus");

    h.init();
    calc::calc_debug_set_home_expression("2^((2)/(3)+1)+(2)/(3)+1", 21);
    auto mixed_fraction_plus = h.render();
    save_screenshot(out_dir / "13_exponent_and_base_fraction_plus_alignment", mixed_fraction_plus);
    check(non_white_count(mixed_fraction_plus) > 180,
          "exponent and base fractions next to plus render visible output");
}

void test_cursor_blink_and_scroll(const std::filesystem::path& out_dir) {
    Harness h;
    h.init();
    const char* long_expression =
        "1234567890+1234567890+1234567890+1234567890+1234567890+1234567890+1234567890+1234567890";
    calc::calc_debug_set_home_expression(long_expression, static_cast<int>(std::strlen(long_expression)));
    auto cursor_on = h.render();
    auto cursor_off = h.render_cursor_off();
    save_screenshot(out_dir / "14_long_expression_cursor_on", cursor_on);
    save_screenshot(out_dir / "15_long_expression_cursor_off", cursor_off);
    check(calc::calc_debug_home_scroll_x() > 0, "long expression scrolls to keep cursor visible");
    check(changed_pixels(cursor_on, cursor_off) >= 6, "cursor blink changes visible pixels");
    check(edge_is_clean(cursor_on), "long expression does not draw on LCD edge pixels");

    const int scroll_before = calc::calc_debug_home_scroll_x();
    for (int i = 0; i < 60; ++i) {
        h.press(calc::Key::Left);
    }
    auto scrolled_left = h.render_cursor_on();
    save_screenshot(out_dir / "16_long_expression_after_left", scrolled_left);
    check(changed_pixels(cursor_on, scrolled_left) > 20, "left arrow across long expression changes visual state");
    const int scroll_after_left = calc::calc_debug_home_scroll_x();
    check(scroll_after_left < scroll_before, "left arrow scrolls long expression back toward the start");
    for (int i = 0; i < 60; ++i) {
        h.press(calc::Key::Right);
    }
    auto scrolled_right = h.render_cursor_on();
    save_screenshot(out_dir / "17_long_expression_after_right", scrolled_right);
    check(changed_pixels(scrolled_left, scrolled_right) > 20, "right arrow across long expression changes visual state");
    check(calc::calc_debug_home_scroll_x() > scroll_after_left, "right arrow scrolls long expression back toward the end");
}

void test_tall_history_and_nested_input(const std::filesystem::path& out_dir) {
    Harness h;
    h.init();
    enter_expression(h, "(sqrt(3))/(2^3)");
    enter_expression(h, "((1)/(2))/(sqrt(3^2))");
    enter_expression(h, "((sqrt(1+2))/(3^4))/(5+6)");
    auto history = h.render();
    save_screenshot(out_dir / "18_tall_history", history);
    check(non_white_count(history) > 500, "tall history renders non-empty output");
    check(edge_is_clean(history), "tall history does not draw on LCD edge pixels");
    check(separators_have_clearance(history), "history separators have whitespace clearance");

    h.press(calc::Key::Up);
    auto first_history_selection = h.render();
    save_screenshot(out_dir / "19_history_selection_latest", first_history_selection);
    h.press(calc::Key::Up);
    auto second_history_selection = h.render();
    save_screenshot(out_dir / "20_history_selection_older", second_history_selection);
    check(changed_pixels(history, first_history_selection) > 20, "up arrow visibly selects latest history row");
    check(changed_pixels(first_history_selection, second_history_selection) > 20, "up arrow visibly moves history selection");
    h.press(calc::Key::Down);
    auto down_history_selection = h.render();
    save_screenshot(out_dir / "21_history_selection_down", down_history_selection);
    check(changed_pixels(second_history_selection, down_history_selection) > 20, "down arrow visibly moves history selection");

    h.init();
    calc::calc_debug_set_home_expression("(1)/((2)/((3)/(sqrt(4^5))))", 30);
    auto nested = h.render();
    save_screenshot(out_dir / "22_deep_nested_input", nested);
    check(non_white_count(nested) > 100, "deep nested input renders non-empty output");
    check(edge_is_clean(nested), "deep nested input does not draw on LCD edge pixels");

    h.init();
    calc::calc_debug_set_home_expression("2^sqrt(3+4)", 6);
    auto sqrt_in_exponent = h.render();
    save_screenshot(out_dir / "23_sqrt_inside_exponent", sqrt_in_exponent);
    check(non_white_count(sqrt_in_exponent) > 100, "sqrt inside exponent renders visible output");
    check(edge_is_clean(sqrt_in_exponent), "sqrt inside exponent does not draw on LCD edge pixels");

    h.init();
    calc::calc_debug_set_home_expression("(2^3)/(sqrt(4+5))", 3);
    auto exponent_in_fraction = h.render();
    save_screenshot(out_dir / "24_exponent_and_sqrt_inside_fraction", exponent_in_fraction);
    check(non_white_count(exponent_in_fraction) > 150, "exponent and sqrt inside fraction render visible output");
    check(edge_is_clean(exponent_in_fraction), "exponent and sqrt inside fraction do not draw on LCD edge pixels");
}

void test_distribution_menu(const std::filesystem::path& out_dir) {
    Harness h;
    h.init();
    h.press(calc::Key::Second);
    h.press(calc::Key::Vars);
    check(calc::calc_screen() == calc::Screen::MathMenu, "2ND VARS opens DISTR");
    const Frame continuous = h.render();
    save_screenshot(out_dir / "25_distribution_continuous", continuous);
    h.press(calc::Key::Down);
    const Frame cdf = h.render();
    save_screenshot(out_dir / "26_distribution_cdf_help", cdf);
    check(changed_pixels(continuous, cdf) > 100, "distribution selection updates visible argument help");
    h.press(calc::Key::Right);
    save_screenshot(out_dir / "27_distribution_discrete", h.render());
    h.press(calc::Key::Digit3);
    check(calc::calc_screen() == calc::Screen::Home &&
              std::strcmp(calc::calc_debug_home_expression(), "invBinom(,,)") == 0 &&
              calc::calc_debug_home_cursor() == 9,
          "inverse binomial menu inserts area-first template at first argument");
    h.press(calc::Key::Dot);
    h.press(calc::Key::Digit9);
    h.press(calc::Key::Digit5);
    h.press(calc::Key::Right);
    h.press(calc::Key::Digit1);
    h.press(calc::Key::Digit0);
    h.press(calc::Key::Right);
    h.press(calc::Key::Dot);
    h.press(calc::Key::Digit5);
    const Frame expression = h.render();
    save_screenshot(out_dir / "28_distribution_arguments", expression);
    check(std::strcmp(calc::calc_debug_home_expression(), "invBinom(.95,10,.5)") == 0,
          "distribution slots fill through calculator keys");
    check(changed_pixels(expression, h.render_cursor_off()) >= 6, "distribution argument cursor is visible");
    h.press(calc::Key::Enter);
    check(calc::calc_debug_home_expression()[0] == '\0', "distribution UI expression evaluates successfully");
    save_screenshot(out_dir / "29_distribution_result", h.render());

    // All displayed templates place the cursor at the first argument and
    // preserve the existing physical-key routes.
    const char* continuous_names[] = {"normalpdf(", "normalcdf(", "invNorm(", "tpdf(", "tcdf(",
                                      "invT(", "chi2pdf(", "chi2cdf(", "Fpdf(", "Fcdf("};
    const char* discrete_names[] = {"binompdf(", "binomcdf(", "invBinom(", "poissonpdf(",
                                    "poissoncdf(", "geometpdf(", "geometcdf("};
    for (int tab = 0; tab < 2; ++tab) {
        const int count = tab == 0 ? 10 : 7;
        for (int row = 0; row < count; ++row) {
            h.init();
            h.press(calc::Key::Second);
            h.press(calc::Key::Vars);
            if (tab == 1) h.press(calc::Key::Right);
            for (int move = 0; move < row; ++move) h.press(calc::Key::Down);
            h.press(calc::Key::Enter);
            const char* prefix = tab == 0 ? continuous_names[row] : discrete_names[row];
            check(std::strncmp(calc::calc_debug_home_expression(), prefix, std::strlen(prefix)) == 0 &&
                      calc::calc_debug_home_cursor() == static_cast<int>(std::strlen(prefix)),
                  "distribution menu template cursor starts at first argument");
        }
    }
}

void test_solver_result_status(const std::filesystem::path& out_dir) {
    Harness h;
    h.init();
    h.press(calc::Key::Math);
    h.press(calc::Key::Alpha);
    h.press(calc::Key::Program);
    h.press(calc::Key::X);
    h.press(calc::Key::Subtract);
    h.press(calc::Key::Digit2);
    h.press(calc::Key::Enter);
    const Frame solved = h.render();
    save_screenshot(out_dir / "30_solver_result", solved);
    h.press(calc::Key::Back);
    h.press(calc::Key::Digit3);
    const Frame edited = h.render();
    save_screenshot(out_dir / "31_solver_result_invalidated", edited);
    bool changed = false;
    for (int y = 164; y < 184; ++y) {
        for (int x = 0; x < calc::kLcdWidth; ++x) {
            changed = changed || solved[y * calc::kLcdWidth + x] != edited[y * calc::kLcdWidth + x];
        }
    }
    check(changed, "editing a solved equation removes its old visible result");
    h.press(calc::Key::Enter);
    save_screenshot(out_dir / "32_solver_updated_result", h.render());
    h.press(calc::Key::Home);
    h.press(calc::Key::Ans);
    h.press(calc::Key::Enter);
    h.press(calc::Key::Up);
    h.press(calc::Key::Enter);
    check(std::strcmp(calc::calc_debug_home_expression(), "3") == 0,
          "solving the changed equation publishes only the updated result");
}

void test_piecewise_and_test_menu(const std::filesystem::path& out_dir) {
    Harness h;
    h.init();
    h.press(calc::Key::Digit2);
    h.press(calc::Key::Second);
    h.press(calc::Key::Math);
    check(calc::calc_screen() == calc::Screen::MathMenu, "2ND MATH opens TEST");
    save_screenshot(out_dir / "33_test_menu", h.render());
    h.press(calc::Key::Right);
    save_screenshot(out_dir / "34_logic_menu", h.render());
    h.press(calc::Key::Left);
    h.press(calc::Key::Digit5);
    h.press(calc::Key::Digit3);
    check(std::strcmp(calc::calc_debug_home_expression(), "2<3") == 0,
          "TEST inserts a comparison without replacing the pending expression");
    h.press(calc::Key::Enter);
    check(calc::calc_debug_home_expression()[0] == '\0', "physical TEST comparison evaluates");

    h.press(calc::Key::Math);
    for (int i = 0; i < 11; ++i) h.press(calc::Key::Down);
    save_screenshot(out_dir / "35_piecewise_help", h.render());
    h.press(calc::Key::Enter);
    h.press(calc::Key::Digit1);
    h.press(calc::Key::Divide);
    h.press(calc::Key::X);
    h.press(calc::Key::Right);
    h.press(calc::Key::X);
    h.press(calc::Key::Second);
    h.press(calc::Key::Math);
    h.press(calc::Key::Digit2);
    h.press(calc::Key::Digit0);
    h.press(calc::Key::Right);
    h.press(calc::Key::Digit0);
    h.press(calc::Key::Right);
    h.press(calc::Key::Digit1);
    check(std::strcmp(calc::calc_debug_home_expression(), "piecewise(1/X,X!=0,0,1)") == 0,
          "piecewise values and tests fill through physical keys");
    const Frame expression = h.render();
    save_screenshot(out_dir / "36_piecewise_arguments", expression);
    check(changed_pixels(expression, h.render_cursor_off()) >= 6,
          "piecewise last condition retains a visible insertion cursor");
    h.press(calc::Key::Enter);
    check(calc::calc_debug_home_expression()[0] == '\0',
          "piecewise skips the unselected divide-by-zero branch at X=0");
    save_screenshot(out_dir / "37_piecewise_result", h.render());
    h.press(calc::Key::Ans);
    h.press(calc::Key::Enter);
    h.press(calc::Key::Up);
    h.press(calc::Key::Enter);
    check(std::strcmp(calc::calc_debug_home_expression(), "0") == 0,
          "piecewise returns the chosen branch value for reuse");
}

void test_integral_entry(const std::filesystem::path& out_dir) {
    Harness h;
    h.init();
    h.press(calc::Key::Math);
    for (int i = 0; i < 8; ++i) h.press(calc::Key::Down);
    save_screenshot(out_dir / "38_integral_help", h.render());
    h.press(calc::Key::Enter);
    h.press(calc::Key::X);
    h.press(calc::Key::Multiply);
    h.press(calc::Key::X);
    h.press(calc::Key::Right);
    h.press(calc::Key::X);
    h.press(calc::Key::Right);
    h.press(calc::Key::Digit0);
    h.press(calc::Key::Right);
    h.press(calc::Key::Digit1);
    check(std::strcmp(calc::calc_debug_home_expression(), "fnInt(X*X,X,0,1)") == 0,
          "integral expression, variable and bounds fill through physical keys");
    const Frame expression = h.render();
    save_screenshot(out_dir / "39_integral_arguments", expression);
    check(changed_pixels(expression, h.render_cursor_off()) >= 6,
          "integral upper-bound cursor remains visible");
    h.press(calc::Key::Enter);
    check(calc::calc_debug_home_expression()[0] == '\0', "integral UI expression evaluates");
    save_screenshot(out_dir / "40_integral_result", h.render());
    h.press(calc::Key::Ans);
    h.press(calc::Key::Enter);
    h.press(calc::Key::Up);
    h.press(calc::Key::Enter);
    calc::EvalContext context{};
    calc::eval_context_init(context);
    const calc::EvalResult result = calc::evaluate_expression(calc::calc_debug_home_expression(), context);
    check(result.ok && result.imag == 0 &&
              std::fabs(result.value - calc::CalcReal(1) / 3) < calc::CalcReal(1e-6),
          "integral result can be recalled as an accurate reusable number");
}

void test_derivative_entry(const std::filesystem::path& out_dir) {
    Harness h;
    h.init();
    h.press(calc::Key::Math);
    for (int i = 0; i < 7; ++i) h.press(calc::Key::Down);
    save_screenshot(out_dir / "41_derivative_help", h.render());
    h.press(calc::Key::Enter);
    h.press(calc::Key::X);
    h.press(calc::Key::Multiply);
    h.press(calc::Key::X);
    h.press(calc::Key::Right);
    h.press(calc::Key::X);
    h.press(calc::Key::Right);
    h.press(calc::Key::Digit3);
    h.press(calc::Key::Comma);
    h.press(calc::Key::Dot);
    h.press(calc::Key::Digit1);
    check(std::strcmp(calc::calc_debug_home_expression(), "nDeriv(X*X,X,3,.1)") == 0,
          "derivative optional step can be entered with physical keys");
    const Frame expression = h.render();
    save_screenshot(out_dir / "42_derivative_arguments", expression);
    check(changed_pixels(expression, h.render_cursor_off()) >= 6,
          "derivative optional-step cursor remains visible");
    h.press(calc::Key::Enter);
    check(calc::calc_debug_home_expression()[0] == '\0', "fixed-step derivative evaluates");
    save_screenshot(out_dir / "43_derivative_result", h.render());
    h.press(calc::Key::Ans);
    h.press(calc::Key::Enter);
    h.press(calc::Key::Up);
    h.press(calc::Key::Enter);
    calc::EvalContext context{};
    calc::eval_context_init(context);
    const calc::EvalResult result = calc::evaluate_expression(calc::calc_debug_home_expression(), context);
    check(result.ok && result.imag == 0 && std::fabs(result.value - calc::CalcReal(6)) < calc::CalcReal(.003),
          "fixed-step derivative result remains available through Ans and history");
}

void test_extremum_entry(const std::filesystem::path& out_dir) {
    for (bool maximum : {false, true}) {
        Harness h;
        h.init();
        h.press(calc::Key::Math);
        for (int i = 0; i < (maximum ? 6 : 5); ++i) h.press(calc::Key::Down);
        save_screenshot(out_dir / (maximum ? "47_maximum_help" : "44_minimum_help"), h.render());
        h.press(calc::Key::Enter);
        if (maximum) { h.press(calc::Key::Digit7); h.press(calc::Key::Subtract); }
        for (int factor = 0; factor < 2; ++factor) {
            if (factor != 0) h.press(calc::Key::Multiply);
            h.press(calc::Key::LParen);
            h.press(calc::Key::X);
            h.press(calc::Key::Subtract);
            h.press(calc::Key::Digit2);
            h.press(calc::Key::RParen);
        }
        if (!maximum) { h.press(calc::Key::Add); h.press(calc::Key::Digit7); }
        h.press(calc::Key::Right);
        h.press(calc::Key::X);
        h.press(calc::Key::Right);
        h.press(calc::Key::Digit0);
        h.press(calc::Key::Right);
        h.press(calc::Key::Digit4);
        h.press(calc::Key::Comma);
        h.press(calc::Key::Dot);
        h.press(calc::Key::Digit0);
        h.press(calc::Key::Digit0);
        h.press(calc::Key::Digit1);
        check(std::strcmp(calc::calc_debug_home_expression(), maximum ?
                  "fMax(7-(X-2)*(X-2),X,0,4,.001)" : "fMin((X-2)*(X-2)+7,X,0,4,.001)") == 0,
              "extremum optional tolerance fills through physical keys");
        const Frame expression = h.render();
        save_screenshot(out_dir / (maximum ? "48_maximum_arguments" : "45_minimum_arguments"), expression);
        check(changed_pixels(expression, h.render_cursor_off()) >= 6,
              "extremum tolerance cursor remains visible");
        h.press(calc::Key::Enter);
        check(calc::calc_debug_home_expression()[0] == '\0', "extremum UI expression evaluates");
        save_screenshot(out_dir / (maximum ? "49_maximum_result" : "46_minimum_result"), h.render());
        h.press(calc::Key::Ans);
        h.press(calc::Key::Enter);
        h.press(calc::Key::Up);
        h.press(calc::Key::Enter);
        calc::EvalContext context{};
        calc::eval_context_init(context);
        const calc::EvalResult result = calc::evaluate_expression(calc::calc_debug_home_expression(), context);
        check(result.ok && result.imag == 0 && std::fabs(result.value - calc::CalcReal(2)) < calc::CalcReal(.002),
              "extremum returns the reusable location, not the objective value");
    }
}

void test_catalog(const std::filesystem::path& out_dir) {
    Harness h;
    h.init();
    h.press(calc::Key::Second);
    h.press(calc::Key::Digit0);
    check(calc::calc_screen() == calc::Screen::MathMenu, "Second + 0 opens Catalog");
    const Frame all = h.render();
    save_screenshot(out_dir / "50_catalog_all", all);
    check(calc::calc_millis_until_tick() == UINT32_MAX, "Catalog search has no idle redraw deadline");

    // The physical alpha legends filter without ALPHA prefixes.
    for (calc::Key key : {calc::Key::Log, calc::Key::Digit7, calc::Key::Multiply,
                         calc::Key::Divide, calc::Key::Math, calc::Key::RParen})
        h.press(key);
    h.press(calc::Key::Down);  // normalpdf, after normalcdf
    const Frame filtered = h.render();
    save_screenshot(out_dir / "51_catalog_filtered", filtered);
    check(changed_pixels(all, filtered) > 100, "Catalog filtering visibly updates the list");
    h.press(calc::Key::Enter);
    check(std::strcmp(calc::calc_debug_home_expression(), "normalpdf(,0,1)") == 0,
          "Catalog pastes a shared distribution template");
    h.press(calc::Key::Digit0);
    const Frame expression = h.render();
    save_screenshot(out_dir / "52_catalog_arguments", expression);
    check(changed_pixels(expression, h.render_cursor_off()) >= 6, "Catalog insertion leaves a visible argument cursor");
    h.press(calc::Key::Enter);
    check(calc::calc_debug_home_expression()[0] == '\0', "Catalog distribution template evaluates");
    save_screenshot(out_dir / "53_catalog_result", h.render());

    h.press(calc::Key::Second);
    h.press(calc::Key::Digit0);
    h.press(calc::Key::LetterZ);
    h.press(calc::Key::LetterZ);
    h.press(calc::Key::Enter);
    check(calc::calc_screen() == calc::Screen::MathMenu && calc::calc_debug_home_expression()[0] == '\0',
          "empty Catalog results cannot paste an unrelated command");
    save_screenshot(out_dir / "54_catalog_no_matches", h.render());
    h.press(calc::Key::Clear);

    char full[calc::kExpressionCapacity]{};
    std::memset(full, '1', sizeof(full) - 1);
    calc::calc_debug_set_home_expression(full, 47);
    h.press(calc::Key::Second);
    h.press(calc::Key::Digit0);
    h.press(calc::Key::Enter);  // abs() cannot fit
    check(calc::calc_screen() == calc::Screen::MathMenu && calc::calc_debug_home_cursor() == 47 &&
          std::strcmp(calc::calc_debug_home_expression(), full) == 0,
          "full editor rejects Catalog paste without damaging its cursor or draft");
    save_screenshot(out_dir / "55_catalog_full_editor", h.render());
    h.press(calc::Key::Clear);
    check(calc::calc_screen() == calc::Screen::Home, "Catalog cancellation returns to the editor");
}

void test_e_variable_and_symbol(const std::filesystem::path& out_dir) {
    Harness h;
    h.init();
    h.press(calc::Key::LetterE);
    const Frame upper = h.render();
    h.press(calc::Key::Clear);
    h.press(calc::Key::ConstE);
    const Frame lower = h.render();
    check(changed_pixels(upper, lower) > 20, "variable E and Euler e have distinct large glyphs");
    calc::calc_debug_set_home_expression("2^(E)", 4);
    const Frame small_upper = h.render();
    calc::calc_debug_set_home_expression("2^(e)", 4);
    check(changed_pixels(small_upper, h.render()) > 10, "variable E and Euler e have distinct small glyphs");

    h.press(calc::Key::Clear);
    h.press(calc::Key::Digit5);
    h.press(calc::Key::Store);
    h.press(calc::Key::Alpha);
    h.press(calc::Key::Sin);  // Physical letter E.
    h.press(calc::Key::Enter);
    h.press(calc::Key::LetterE);
    h.press(calc::Key::Add);
    h.press(calc::Key::ConstE);
    check(std::strcmp(calc::calc_debug_home_expression(), "E+e") == 0,
          "stored E and Euler e remain separate expression text");
    h.press(calc::Key::Enter);
    check(calc::calc_debug_home_expression()[0] == '\0', "stored E plus Euler constant evaluates");
    save_screenshot(out_dir / "56_e_variable_history", h.render());

    calc::calc_debug_set_home_expression("(E)/(e)+e^(E)", 11);
    const Frame mixed = h.render();
    save_screenshot(out_dir / "57_e_math_symbols", mixed);
    check(changed_pixels(mixed, h.render_cursor_off()) >= 6, "E/e mixed-size cursor remains visible");
    h.press(calc::Key::Clear);
    h.press(calc::Key::Second);
    h.press(calc::Key::Digit0);
    h.press(calc::Key::LetterE);
    h.press(calc::Key::Down);  // Euler e, after angle in the filtered list
    save_screenshot(out_dir / "58_e_catalog_symbol", h.render());
    h.press(calc::Key::Enter);
    check(std::strcmp(calc::calc_debug_home_expression(), "e") == 0,
          "Catalog e retains the constant spelling");
    h.press(calc::Key::Clear);

    h.press(calc::Key::Math);
    h.press(calc::Key::Digit9);
    h.press(calc::Key::LetterE);
    h.press(calc::Key::Right);
    h.press(calc::Key::LetterE);
    h.press(calc::Key::Right);
    h.press(calc::Key::Digit0);
    h.press(calc::Key::Right);
    h.press(calc::Key::Digit1);
    check(std::strcmp(calc::calc_debug_home_expression(), "fnInt(E,E,0,1)") == 0,
          "physical variable E fills integral body and sampling variable");
    h.press(calc::Key::Enter);
    save_screenshot(out_dir / "59_e_scoped_integral", h.render());
    h.press(calc::Key::Ans);
    h.press(calc::Key::Enter);
    h.press(calc::Key::Up);
    h.press(calc::Key::Enter);
    calc::EvalContext context{};
    calc::eval_context_init(context);
    const calc::EvalResult result = calc::evaluate_expression(calc::calc_debug_home_expression(), context);
    check(result.ok && result.imag == 0 && std::fabs(result.value - calc::CalcReal(.5)) < calc::CalcReal(1e-5),
          "integral samples local E instead of Euler's constant or stored E");
}

void test_hyperbolic_entry(const std::filesystem::path& out_dir) {
    Harness h;
    struct Case { const char* name; calc::Key first; calc::Key second; double expected; };
    const Case cases[] = {
        {"sinh", calc::Key::Digit1, calc::Key::None, 1.1752011936438014569},
        {"cosh", calc::Key::Digit1, calc::Key::None, 1.5430806348152437785},
        {"tanh", calc::Key::Digit1, calc::Key::None, .7615941559557648881},
        {"asinh", calc::Key::Digit1, calc::Key::None, .8813735870195430252},
        {"acosh", calc::Key::Digit2, calc::Key::None, 1.3169578969248167086},
        {"atanh", calc::Key::Dot, calc::Key::Digit5, .5493061443340548457},
    };
    for (const Case& item : cases) {
        h.init();
        h.press(calc::Key::Second);
        h.press(calc::Key::Digit0);
        for (const char* p = item.name; *p; ++p)
            h.press(static_cast<calc::Key>(static_cast<int>(calc::Key::LetterA) + *p - 'a'));
        if (item.name[0] != 'a') h.press(calc::Key::Down);  // inverse sorts first
        if (std::strcmp(item.name, "sinh") == 0)
            save_screenshot(out_dir / "60_hyperbolic_search", h.render());
        if (std::strcmp(item.name, "atanh") == 0)
            save_screenshot(out_dir / "61_hyperbolic_domain_help", h.render());
        h.press(calc::Key::Enter);
        char expected[16]{};
        std::snprintf(expected, sizeof(expected), "%s()", item.name);
        check(std::strcmp(calc::calc_debug_home_expression(), expected) == 0,
              "hyperbolic Catalog selection inserts its unary template");
        const int argument = static_cast<int>(std::strlen(item.name)) + 1;
        check(calc::calc_debug_home_cursor() == argument, "hyperbolic cursor starts in the argument");
        h.press(calc::Key::Left);
        check(calc::calc_debug_home_cursor() == 0, "Left crosses the complete hyperbolic prefix");
        h.press(calc::Key::Right);
        check(calc::calc_debug_home_cursor() == argument, "Right returns to the hyperbolic argument");
        h.press(item.first);
        if (item.second != calc::Key::None) h.press(item.second);
        const Frame entry = h.render();
        check(changed_pixels(entry, h.render_cursor_off()) >= 6, "hyperbolic argument cursor is visible");
        h.press(calc::Key::Enter);
        check(calc::calc_debug_home_expression()[0] == '\0', "hyperbolic template evaluates");
        if (std::strcmp(item.name, "atanh") == 0)
            save_screenshot(out_dir / "63_hyperbolic_history", h.render());
        h.press(calc::Key::Ans);
        h.press(calc::Key::Enter);
        h.press(calc::Key::Up);
        h.press(calc::Key::Enter);
        calc::EvalContext context{};
        calc::eval_context_init(context);
        const calc::EvalResult answer = calc::evaluate_expression(calc::calc_debug_home_expression(), context);
        check(answer.ok && answer.imag == 0 &&
              std::fabs(answer.value - calc::CalcReal(item.expected)) < calc::CalcReal(1e-5),
              "hyperbolic result remains reusable through Ans and history");
    }
    h.init();
    calc::calc_debug_set_home_expression("asinh((1)/(2))+cosh(1)^(2)", 8);
    const Frame nested = h.render();
    save_screenshot(out_dir / "62_hyperbolic_mathprint", nested);
    check(changed_pixels(nested, h.render_cursor_off()) >= 6,
          "hyperbolic expression keeps a visible cursor in a fraction");
}

void test_font_and_constants(const std::filesystem::path& out_dir) {
    Harness h;
    h.init();
    calc::Display& display = h.platform.display;
    calc::clear(display, kWhite);
    calc::draw_text(display, 4, 4, "Calculator font / 111 characters", 0x0000, kWhite);
    calc::draw_text_scaled(display, 4, 24, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", 2, 0x0000, kWhite);
    calc::draw_text_scaled(display, 4, 44, "abcdefghijklmnopqrstuvwxyz", 2, 0x0000, kWhite);
    calc::draw_text_scaled(display, 4, 66, "0123456789 + - * / =", 2, 0x0000, kWhite);
    calc::draw_text_scaled(display, 4, 88, u8"i \U0001d456  e \U0001d452  pi \u03c0", 2, 0x0000, kWhite);
    calc::draw_text(display, 4, 116, "Aa Bb Dd Ee Gg Hh Ii Jj Ll Qq Rr Tt", 0x0000, kWhite);
    calc::draw_text(display, 4, 132, "sinh cosh tanh asinh acosh atanh", 0x0000, kWhite);
    calc::draw_text(display, 4, 148, "piecewise normalcdf invNorm fnInt", 0x0000, kWhite);
    calc::draw_text(display, 4, 164, "graph frequency upper lower exponent", 0x0000, kWhite);
    calc::draw_text(display, 4, 188, u8"\u00b1 \u2264 \u2265 \u2260 \u00b7 \u00d7 \u00f7 \u00b0 \u221a \u2190 \u2192 \u2191 \u2193", 0x0000, kWhite);
    calc::draw_text(display, 4, 210, "1 I l i 0 O o | ! / \\ [ ] { } ~", 0x0000, kWhite);
    save_screenshot(out_dir / "64_font_specimen", Frame(h.pixels.begin(), h.pixels.end()));

    check(calc::measure_text_width(u8"\u03c0\U0001d456\U0001d452", 2) == 36 &&
          calc::measure_text_width(u8"\u03c0\U0001d456\U0001d452") == 24,
          "Unicode math symbols each occupy one character cell at both font sizes");
    calc::LayoutDebugInfo info{};
    check(calc::calc_debug_layout_expression("pi", info) && info.width == 12,
          "ASCII pi source renders as one large mathematical glyph");
    h.init();
    const char* expression = "(pi)/(2)+e^(i*pi)";
    calc::calc_debug_set_home_expression(expression, int(std::strlen(expression)) - 1);
    const Frame nested = h.render();
    save_screenshot(out_dir / "65_font_nested_constants", nested);
    check(std::strcmp(calc::calc_debug_home_expression(), expression) == 0,
          "mathematical symbol rendering preserves reusable ASCII expression source");
    check(changed_pixels(nested, h.render_cursor_off()) >= 6,
          "new small mathematical symbols keep the superscript cursor visible");
    h.init();
    h.press(calc::Key::Pi);
    h.press(calc::Key::Multiply);
    h.press(calc::Key::ConstE);
    h.press(calc::Key::Add);
    h.press(calc::Key::Imaginary);
    check(std::strcmp(calc::calc_debug_home_expression(), "pi*e+i") == 0,
          "symbol keys retain their existing expression grammar");
    h.press(calc::Key::Enter);
    save_screenshot(out_dir / "66_font_constants_history", h.render());
    check(calc::calc_debug_home_expression()[0] == '\0',
          "mathematical constants evaluate and remain legible in history");
}

}  // namespace

int main() {
    const std::filesystem::path out_dir = std::filesystem::current_path() / "visual_screenshots";
    std::filesystem::create_directories(out_dir);
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(out_dir)) {
        const std::filesystem::path ext = entry.path().extension();
        if (ext == ".ppm" || ext == ".bmp") {
            std::filesystem::remove(entry.path());
        }
    }

    test_layout_measurement();
    test_cursor_and_navigation(out_dir);
    test_exponent_editing_sequences(out_dir);
    test_cursor_blink_and_scroll(out_dir);
    test_tall_history_and_nested_input(out_dir);
    test_distribution_menu(out_dir);
    test_solver_result_status(out_dir);
    test_piecewise_and_test_menu(out_dir);
    test_integral_entry(out_dir);
    test_derivative_entry(out_dir);
    test_extremum_entry(out_dir);
    test_catalog(out_dir);
    test_e_variable_and_symbol(out_dir);
    test_hyperbolic_entry(out_dir);
    test_font_and_constants(out_dir);

    if (g_failures != 0) {
        std::printf("%d visual verification failure(s)\n", g_failures);
        std::printf("Screenshots written to %s\n", out_dir.string().c_str());
        return 1;
    }
    std::printf("Visual verification passed\n");
    std::printf("Screenshots written to %s\n", out_dir.string().c_str());
    return 0;
}
