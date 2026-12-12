#include "calc/calculator.hpp"
#include "host_input.hpp"
#include "session_store.hpp"

#include <SDL.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr int kLcdX = 20;
constexpr int kLcdY = 20;
constexpr int kButtonW = 58;
constexpr int kButtonH = 28;
constexpr int kButtonGap = 7;
constexpr int kRows = 10;
constexpr int kCols = 5;
constexpr int kKeyboardX = 20;
constexpr int kKeyboardY = kLcdY + calc::kLcdHeight + 18;
constexpr int kKeyboardW = kCols * kButtonW + (kCols - 1) * kButtonGap;
constexpr int kLcdAreaW = kLcdX + calc::kLcdWidth + 20;
constexpr int kKeyboardAreaW = kKeyboardX + kKeyboardW + 20;
constexpr int kWindowW = kLcdAreaW > kKeyboardAreaW ? kLcdAreaW : kKeyboardAreaW;
constexpr int kWindowH = kKeyboardY + kRows * kButtonH + (kRows - 1) * kButtonGap + 20;

struct Button {
    const char* primary;
    const char* second;
    const char* alpha;
    calc::Key key;
    int x;
    int y;
    int w;
    int h;
};

struct EmulatorClock {
    std::chrono::steady_clock::time_point start;
    bool manual = false;
    std::uint32_t manual_ms = 0;
};

std::uint32_t millis(void* context) {
    const auto* clock = static_cast<EmulatorClock*>(context);
    if (clock->manual) {
        return clock->manual_ms;
    }
    const auto elapsed = std::chrono::steady_clock::now() - clock->start;
    return static_cast<std::uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());
}

void log_message(void*, const char* message) {
    std::fprintf(stderr, "%s\n", message);
}

void add_button_at(std::vector<Button>& buttons,
                   int x,
                   int y,
                   int w,
                   int h,
                   const char* primary,
                   const char* second,
                   const char* alpha,
                   calc::Key key) {
    Button button{};
    button.primary = primary;
    button.second = second;
    button.alpha = alpha;
    button.key = key;
    button.x = x;
    button.y = y;
    button.w = w;
    button.h = h;
    buttons.push_back(button);
}

void add_button(std::vector<Button>& buttons,
                int row,
                int col,
                const char* primary,
                const char* second,
                const char* alpha,
                calc::Key key) {
    add_button_at(buttons,
                  kKeyboardX + col * (kButtonW + kButtonGap),
                  kKeyboardY + row * (kButtonH + kButtonGap),
                  kButtonW,
                  kButtonH,
                  primary,
                  second,
                  alpha,
                  key);
}

std::vector<Button> make_buttons() {
    std::vector<Button> buttons;
    buttons.reserve(kRows * kCols);
    add_button(buttons, 0, 0, "Y=", "STATPLT", "F1", calc::Key::YEquals);
    add_button(buttons, 0, 1, "WINDOW", "TBLSET", "F2", calc::Key::Window);
    add_button(buttons, 0, 2, "ZOOM", "FORMAT", "F3", calc::Key::Zoom);
    add_button(buttons, 0, 3, "TRACE", "CALC", "F4", calc::Key::Trace);
    add_button(buttons, 0, 4, "GRAPH", "TABLE", "F5", calc::Key::Graph);
    add_button(buttons, 1, 0, "2ND", "", "", calc::Key::Second);
    add_button(buttons, 1, 1, "n/d", "MODE", "", calc::Key::Fraction);
    add_button(buttons, 1, 4, "DEL", "", "", calc::Key::Delete);
    add_button(buttons, 2, 0, "ALPHA", "A-LOCK", "", calc::Key::Alpha);
    add_button(buttons, 2, 1, "X,T,t,n", "LINK", "", calc::Key::X);
    add_button(buttons, 2, 4, "STAT", "LIST", "", calc::Key::Stat);
    add_button(buttons, 3, 0, "MATH", "TEST", "A", calc::Key::Math);
    add_button(buttons, 3, 1, "APPS", "ANGLE", "B", calc::Key::Apps);
    add_button(buttons, 3, 2, "PRGM", "DRAW", "C", calc::Key::Program);
    add_button(buttons, 3, 3, "VARS", "DISTR", "", calc::Key::Vars);
    add_button(buttons, 3, 4, "CLEAR", "", "", calc::Key::Clear);
    add_button(buttons, 4, 0, "^", "ROOT", "D", calc::Key::Power);
    add_button(buttons, 4, 1, "SIN", "SIN^-1", "E", calc::Key::Sin);
    add_button(buttons, 4, 2, "COS", "COS^-1", "F", calc::Key::Cos);
    add_button(buttons, 4, 3, "TAN", "TAN^-1", "G", calc::Key::Tan);
    add_button(buttons, 4, 4, "<>", u8"\u03c0", "H", calc::Key::FracDecimal);
    add_button(buttons, 5, 0, "x^2", "SQRT", "I", calc::Key::Square);
    add_button(buttons, 5, 1, ",", "EE", "J", calc::Key::Comma);
    add_button(buttons, 5, 2, "(", "{", "K", calc::Key::LParen);
    add_button(buttons, 5, 3, ")", "}", "L", calc::Key::RParen);
    add_button(buttons, 5, 4, u8"\u00f7", u8"\U0001d452", "M", calc::Key::Divide);
    add_button(buttons, 6, 0, "LOG", "10^x", "N", calc::Key::Log);
    add_button(buttons, 6, 1, "7", "u", "O", calc::Key::Digit7);
    add_button(buttons, 6, 2, "8", "v", "P", calc::Key::Digit8);
    add_button(buttons, 6, 3, "9", "w", "Q", calc::Key::Digit9);
    add_button(buttons, 6, 4, u8"\u00d7", "[", "R", calc::Key::Multiply);
    add_button(buttons, 7, 0, "LN", u8"\U0001d452^x", "S", calc::Key::Ln);
    add_button(buttons, 7, 1, "4", "L4", "T", calc::Key::Digit4);
    add_button(buttons, 7, 2, "5", "L5", "U", calc::Key::Digit5);
    add_button(buttons, 7, 3, "6", "L6", "V", calc::Key::Digit6);
    add_button(buttons, 7, 4, "-", "]", "W", calc::Key::Subtract);
    add_button(buttons, 8, 0, "STO>", "RCL", "X", calc::Key::Store);
    add_button(buttons, 8, 1, "1", "L1", "Y", calc::Key::Digit1);
    add_button(buttons, 8, 2, "2", "L2", "Z", calc::Key::Digit2);
    add_button(buttons, 8, 3, "3", "L3", "t", calc::Key::Digit3);
    add_button(buttons, 8, 4, "+", "MEM", "\"", calc::Key::Add);
    add_button(buttons, 9, 0, "ON", "OFF", "", calc::Key::On);
    add_button(buttons, 9, 1, "0", "CATALOG", "SPACE", calc::Key::Digit0);
    add_button(buttons, 9, 2, ".", "", u8"\U0001d456", calc::Key::Dot);
    add_button(buttons, 9, 3, "(-)", "ANS", "?", calc::Key::Negate);
    add_button(buttons, 9, 4, "ENTER", "ENTRY", "SOLVE", calc::Key::Enter);

    const int arrow_area_x = kKeyboardX + 2 * (kButtonW + kButtonGap);
    const int arrow_area_y = kKeyboardY + 1 * (kButtonH + kButtonGap);
    const int arrow_area_w = 2 * kButtonW + kButtonGap;
    const int arrow_area_h = 2 * kButtonH + kButtonGap;
    constexpr int arrow_w = 35;
    constexpr int arrow_h = 22;
    const int arrow_center_x = arrow_area_x + (arrow_area_w - arrow_w) / 2;
    const int arrow_center_y = arrow_area_y + (arrow_area_h - arrow_h) / 2;
    add_button_at(buttons, arrow_center_x, arrow_area_y, arrow_w, arrow_h, "UP", "BRI+", "", calc::Key::Up);
    add_button_at(buttons, arrow_area_x + 7, arrow_center_y, arrow_w, arrow_h, "LEFT", "", "", calc::Key::Left);
    add_button_at(buttons, arrow_area_x + arrow_area_w - arrow_w - 7, arrow_center_y, arrow_w, arrow_h, "RIGHT", "", "", calc::Key::Right);
    add_button_at(buttons, arrow_center_x, arrow_area_y + arrow_area_h - arrow_h, arrow_w, arrow_h, "DOWN", "BRI-", "", calc::Key::Down);
    return buttons;
}

void blit_lcd(calc::Display& canvas, const calc::Color* lcd) {
    for (int y = 0; y < calc::kLcdHeight; ++y) {
        for (int x = 0; x < calc::kLcdWidth; ++x) {
            calc::set_pixel(canvas, kLcdX + x, kLcdY + y, lcd[y * calc::kLcdWidth + x]);
        }
    }
}

struct InputState {
    std::array<calc::Key, SDL_NUM_SCANCODES> keyboard{};
    std::array<bool, SDL_NUM_SCANCODES> physical_down{};
    std::array<bool, SDL_NUM_SCANCODES> repeat_blocked{};
    calc::Key mouse = calc::Key::None;
    calc::Key scripted = calc::Key::None;
    int hovered = -1;
    bool second = false;
    bool alpha = false;
    bool accept_text = false;
    bool text_repeat = false;
    SDL_Scancode text_scancode = SDL_SCANCODE_UNKNOWN;
};

void press_key(InputState& input, calc::Key key) {
    if (key == calc::Key::None) {
        return;
    }
    if (key == calc::Key::Second) {
        input.second = !input.second;
        input.alpha = false;
    } else if (key == calc::Key::Alpha) {
        input.alpha = !input.alpha;
        input.second = false;
    } else {
        input.second = false;
        input.alpha = false;
    }
    calc::calc_key_down(key);
}

void tap_key(InputState& input, calc::Key key) {
    press_key(input, key);
    calc::calc_key_up(key);
}

void release_all(InputState& input) {
    for (calc::Key& key : input.keyboard) {
        if (key != calc::Key::None) {
            calc::calc_key_up(key);
            key = calc::Key::None;
        }
    }
    calc::calc_key_up(input.mouse);
    calc::calc_key_up(input.scripted);
    input.mouse = calc::Key::None;
    input.scripted = calc::Key::None;
    input.physical_down.fill(false);
    input.repeat_blocked.fill(false);
    input.accept_text = false;
}

bool is_pressed(const InputState& input, calc::Key key) {
    return input.mouse == key || input.scripted == key ||
           std::find(input.keyboard.begin(), input.keyboard.end(), key) != input.keyboard.end();
}

bool keyboard_event(InputState& input, const SDL_KeyboardEvent& event) {
    const int scan = static_cast<int>(event.keysym.scancode);
    if (scan < 0 || scan >= SDL_NUM_SCANCODES) {
        return false;
    }
    if (event.type == SDL_KEYUP) {
        const calc::Key released = input.keyboard[scan];
        calc::calc_key_up(released);
        input.keyboard[scan] = calc::Key::None;
        input.physical_down[scan] = false;
        input.repeat_blocked[scan] = false;
        if (event.keysym.scancode == input.text_scancode) input.text_repeat = false;
        return released != calc::Key::None;
    }
    input.physical_down[scan] = true;
    if (event.repeat == 0) input.repeat_blocked[scan] = false;
    const auto modifiers = static_cast<SDL_Keymod>(event.keysym.mod);
    input.accept_text = emulator::uses_text_input(event.keysym.sym, modifiers);
    input.text_scancode = event.keysym.scancode;
    input.text_repeat = event.repeat != 0;
    if (input.accept_text) {
        return false;
    }
    const calc::Key key = emulator::host_key(event.keysym.sym, modifiers);
    if (key == calc::Key::None || (event.repeat != 0 &&
        (input.repeat_blocked[scan] || !emulator::repeatable_key(key)))) {
        return false;
    }
    input.repeat_blocked[scan] = input.repeat_blocked[scan] || input.second || input.alpha;
    input.keyboard[scan] = key;
    press_key(input, key);
    return true;
}

bool text_event(InputState& input, const char* text) {
    if (!input.accept_text) {
        return false;
    }
    bool changed = false;
    const int scan = static_cast<int>(input.text_scancode);
    if (input.text_repeat && input.repeat_blocked[scan]) return false;
    for (const char* p = text; *p != '\0'; ++p) {
        const calc::Key key = emulator::text_key(*p);
        if (key != calc::Key::None && (!input.text_repeat || emulator::repeatable_key(key))) {
            if (!input.physical_down[scan]) {
                // An IME can commit after key-up. Insert that text as a tap,
                // without resurrecting a pressed key that has been released.
                tap_key(input, key);
                changed = true;
                continue;
            }
            input.repeat_blocked[scan] = input.repeat_blocked[scan] || input.second || input.alpha;
            calc::Key& held = input.keyboard[scan];
            if (held != calc::Key::None && held != key) {
                calc::calc_key_up(held);
            }
            held = key;
            press_key(input, key);
            changed = true;
        }
    }
    return changed;
}

int button_at(const std::vector<Button>& buttons, int x, int y) {
    for (std::size_t i = 0; i < buttons.size(); ++i) {
        const Button& button = buttons[i];
        if (x >= button.x && x < button.x + button.w && y >= button.y && y < button.y + button.h) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

const char* compact_label(const char* label) {
    if (std::strcmp(label, "STATPLT") == 0) return "PLOT";
    if (std::strcmp(label, "TBLSET") == 0) return "TBL";
    if (std::strcmp(label, "TABLE") == 0) return "TBL";
    if (std::strcmp(label, "FORMAT") == 0) return "FMT";
    if (std::strcmp(label, "SIN^-1") == 0) return "ASIN";
    if (std::strcmp(label, "COS^-1") == 0) return "ACOS";
    if (std::strcmp(label, "TAN^-1") == 0) return "ATAN";
    if (std::strcmp(label, "X,T,t,n") == 0) return "X,T,N";
    if (std::strcmp(label, "CATALOG") == 0) return "CAT";
    if (std::strcmp(label, "SPACE") == 0) return "SP";
    if (std::strcmp(label, "ENTRY") == 0) return "ENT";
    if (std::strcmp(label, "SOLVE") == 0) return "SLV";
    return label;
}

int text_width(const char* text) {
    return calc::measure_text_width(text);
}

void round_face(calc::Display& display, const Button& button, calc::Color color) {
    calc::fill_rect(display, button.x + 2, button.y, button.w - 4, button.h, color);
    calc::fill_rect(display, button.x, button.y + 2, button.w, button.h - 4, color);
    calc::fill_rect(display, button.x + 1, button.y + 1, button.w - 2, button.h - 2, color);
}

void draw_arrow(calc::Display& display, const Button& button, calc::Color color, int offset) {
    const int x = button.x + button.w / 2;
    const int y = button.y + button.h / 2 + offset;
    int dx = 0;
    int dy = 0;
    if (button.key == calc::Key::Left) dx = -1;
    if (button.key == calc::Key::Right) dx = 1;
    if (button.key == calc::Key::Up) dy = -1;
    if (button.key == calc::Key::Down) dy = 1;
    for (int stroke = 0; stroke < 2; ++stroke) {
        calc::draw_line(display, x + dx * 4, y + dy * 4 + stroke,
                        x - dx * 3 - dy * 4, y - dy * 3 + dx * 4 + stroke, color);
        calc::draw_line(display, x + dx * 4, y + dy * 4 + stroke,
                        x - dx * 3 + dy * 4, y - dy * 3 - dx * 4 + stroke, color);
    }
}

void draw_buttons(calc::Display& canvas, const std::vector<Button>& buttons, const InputState& input) {
    const calc::Color border = calc::rgb565(9, 17, 29);
    for (std::size_t i = 0; i < buttons.size(); ++i) {
        const Button& button = buttons[i];
        const bool held = is_pressed(input, button.key);
        const bool number = (button.key >= calc::Key::Digit0 && button.key <= calc::Key::Digit9) ||
                            button.key == calc::Key::Dot || button.key == calc::Key::Negate;
        const bool modifier = button.key == calc::Key::Second || button.key == calc::Key::Alpha;
        const bool latched = (button.key == calc::Key::Second && input.second) ||
                             (button.key == calc::Key::Alpha && input.alpha);
        const bool arrow = button.key >= calc::Key::Left && button.key <= calc::Key::Down;
        const bool operation = button.key >= calc::Key::Add && button.key <= calc::Key::Divide;
        const bool light = number || modifier;
        calc::Color face = number ? calc::rgb565(228, 234, 241) : calc::rgb565(52, 65, 84);
        if (operation) face = calc::rgb565(61, 88, 126);
        if (button.key == calc::Key::Enter) face = calc::rgb565(42, 94, 191);
        if (button.key == calc::Key::Second) face = calc::rgb565(235, 184, 61);
        if (button.key == calc::Key::Alpha) face = calc::rgb565(118, 193, 166);
        if (held) face = light ? calc::rgb565(163, 213, 234) : calc::rgb565(36, 114, 166);
        const calc::Color text = light ? calc::rgb565(23, 36, 53) : calc::rgb565(242, 246, 252);
        const calc::Color second = light ? calc::rgb565(116, 77, 7) : calc::rgb565(247, 199, 92);
        const calc::Color alpha = light ? calc::rgb565(22, 100, 62) : calc::rgb565(145, 225, 180);
        round_face(canvas, button, held || latched ? calc::rgb565(144, 221, 255) : border);
        Button inner = button;
        ++inner.x;
        ++inner.y;
        inner.w -= 2;
        inner.h -= 3;
        round_face(canvas, inner, face);
        if (held || latched || static_cast<int>(i) == input.hovered) {
            calc::draw_line(canvas, button.x + 4, button.y + button.h - 2,
                            button.x + button.w - 5, button.y + button.h - 2,
                            held || latched ? calc::rgb565(144, 221, 255) : calc::rgb565(101, 134, 167));
        }
        if (arrow) {
            draw_arrow(canvas, button, text, held ? 1 : 0);
            continue;
        }
        const char* secondary = compact_label(button.second);
        const char* alpha_label = compact_label(button.alpha);
        // Top-row F-key labels are host shortcuts, not ALPHA functions.
        calc::draw_text(canvas, button.x + 3, button.y + 2, secondary, second, face);
        calc::draw_text(canvas, button.x + button.w - text_width(alpha_label) - 3,
                        button.y + 2, alpha_label,
                        button.y == kKeyboardY ? calc::rgb565(185, 201, 220) : alpha, face);
        const char* primary = compact_label(button.primary);
        const bool has_legends = secondary[0] != '\0' || alpha_label[0] != '\0';
        const int label_y = has_legends ? button.y + button.h - 12 : button.y + (button.h - 10) / 2;
        calc::draw_text(canvas, button.x + (button.w - text_width(primary)) / 2,
                        label_y + (held ? 1 : 0), primary, text, face);
    }
}

void draw_frame(calc::Display& canvas, const calc::Color* lcd,
                const std::vector<Button>& buttons, const InputState& input, const char* notice = "") {
    if (calc::calc_needs_render()) {
        calc::calc_render();
    }
    const calc::Color background = calc::rgb565(24, 33, 47);
    const calc::Color muted = calc::rgb565(164, 182, 203);
    calc::clear(canvas, background);
    calc::draw_text(canvas, 20, 4, "CALCULATOR", muted, background);
    calc::draw_text(canvas, kWindowW - 76, 4, "DESKTOP", muted, background);
    calc::fill_rect(canvas, kLcdX - 3, kLcdY - 3, calc::kLcdWidth + 6, calc::kLcdHeight + 6,
                    calc::rgb565(8, 14, 23));
    blit_lcd(canvas, lcd);
    draw_buttons(canvas, buttons, input);
    char hint[80]{};
    if (notice[0] != '\0') {
        std::snprintf(hint, sizeof(hint), "%s", notice);
    } else if (input.hovered >= 0) {
        const Button& button = buttons[static_cast<std::size_t>(input.hovered)];
        std::snprintf(hint, sizeof(hint), "%s%s%s%s%s", button.primary,
                      button.second[0] == '\0' ? "" : "  2ND ", button.second,
                      button.alpha[0] == '\0' ? "" : button.y == kKeyboardY ? "  " : "  ALPHA ", button.alpha);
    } else {
        std::snprintf(hint, sizeof(hint), "F6 HOME  TAB 2ND  F12 SHOT");
    }
    hint[40] = '\0';
    calc::draw_text(canvas, 20, kWindowH - 14, hint, muted, background);
}

bool save_screenshot(const char* path, const calc::Color* pixels, int width, int height) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        return false;
    }
    out << "P6\n" << width << " " << height << "\n255\n";
    for (int i = 0; i < width * height; ++i) {
        const std::uint16_t c = pixels[i];
        out.put(static_cast<char>(((c >> 11u) & 0x1fu) * 255u / 31u));
        out.put(static_cast<char>(((c >> 5u) & 0x3fu) * 255u / 63u));
        out.put(static_cast<char>((c & 0x1fu) * 255u / 31u));
    }
    return static_cast<bool>(out);
}

bool recreate_texture(SDL_Renderer* renderer, SDL_Texture*& texture) {
    SDL_DestroyTexture(texture);
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, kWindowW, kWindowH);
    return texture != nullptr;
}

struct NamedKey {
    const char* name;
    calc::Key key;
};

#define NAMED_KEY(name) {#name, calc::Key::name}
constexpr NamedKey kNamedKeys[] = {
    NAMED_KEY(Digit0), NAMED_KEY(Digit1), NAMED_KEY(Digit2), NAMED_KEY(Digit3), NAMED_KEY(Digit4),
    NAMED_KEY(Digit5), NAMED_KEY(Digit6), NAMED_KEY(Digit7), NAMED_KEY(Digit8), NAMED_KEY(Digit9),
    NAMED_KEY(Dot), NAMED_KEY(Add), NAMED_KEY(Subtract), NAMED_KEY(Multiply), NAMED_KEY(Divide),
    NAMED_KEY(Power), NAMED_KEY(LParen), NAMED_KEY(RParen), NAMED_KEY(Equal), NAMED_KEY(Enter),
    NAMED_KEY(Clear), NAMED_KEY(Delete), NAMED_KEY(Back), NAMED_KEY(Left), NAMED_KEY(Right),
    NAMED_KEY(Up), NAMED_KEY(Down), NAMED_KEY(Home), NAMED_KEY(Graph), NAMED_KEY(YEquals),
    NAMED_KEY(Window), NAMED_KEY(Settings), NAMED_KEY(About), NAMED_KEY(Table), NAMED_KEY(Vars),
    NAMED_KEY(Sin), NAMED_KEY(Cos), NAMED_KEY(Tan), NAMED_KEY(ASin), NAMED_KEY(ACos), NAMED_KEY(ATan),
    NAMED_KEY(Sqrt), NAMED_KEY(Log), NAMED_KEY(Ln), NAMED_KEY(Ans), NAMED_KEY(Pi), NAMED_KEY(ConstE),
    NAMED_KEY(X), NAMED_KEY(Second), NAMED_KEY(Alpha), NAMED_KEY(Mode), NAMED_KEY(Zoom),
    NAMED_KEY(Trace), NAMED_KEY(Stat), NAMED_KEY(Math), NAMED_KEY(Apps), NAMED_KEY(Program),
    NAMED_KEY(NthRoot), NAMED_KEY(FracDecimal), NAMED_KEY(Square), NAMED_KEY(Comma), NAMED_KEY(Store),
    NAMED_KEY(On), NAMED_KEY(Negate), NAMED_KEY(Fraction), NAMED_KEY(Imaginary), NAMED_KEY(TenPower),
    NAMED_KEY(ExpPower),
};
#undef NAMED_KEY

calc::Key named_key(const std::string& name) {
    if (name.size() == 7 && name.compare(0, 6, "Letter") == 0 && name[6] >= 'A' && name[6] <= 'Z') {
        return emulator::text_key(name[6]);
    }
    for (const NamedKey& entry : kNamedKeys) {
        if (name == entry.name) {
            return entry.key;
        }
    }
    return calc::Key::None;
}

std::string trim(const std::string& value) {
    const std::size_t first = value.find_first_not_of(" \t\r\n");
    return first == std::string::npos ? "" : value.substr(first, value.find_last_not_of(" \t\r\n") - first + 1);
}

calc::Key scripted_host_key(std::string name) {
    int modifiers = KMOD_NONE;
    std::size_t separator = 0;
    while ((separator = name.find('+')) != std::string::npos && separator != 0) {
        const std::string modifier = name.substr(0, separator);
        if (modifier == "Shift") modifiers |= KMOD_SHIFT;
        else if (modifier == "Alt") modifiers |= KMOD_ALT;
        else if (modifier == "Ctrl") modifiers |= KMOD_CTRL;
        else if (modifier == "Cmd") modifiers |= KMOD_GUI;
        else break;
        name.erase(0, separator + 1);
    }
    SDL_Keycode code = SDLK_UNKNOWN;
    if (name.size() == 3 && name.compare(0, 2, "KP") == 0 && name[2] >= '0' && name[2] <= '9') {
        code = name[2] == '0' ? SDLK_KP_0 : SDLK_KP_1 + name[2] - '1';
    } else if (name == "Enter") code = SDLK_RETURN;
    else if (name == "Esc") code = SDLK_ESCAPE;
    else if (name == "Backquote") code = SDLK_BACKQUOTE;
    else if (name == "Plus") code = SDLK_PLUS;
    else if (name == "Minus") code = SDLK_MINUS;
    else if (name == "Multiply") code = SDLK_ASTERISK;
    else if (name == "Divide") code = SDLK_SLASH;
    else if (name == "Period") code = SDLK_PERIOD;
    else code = SDL_GetKeyFromName(name.c_str());
    return emulator::host_key(code, static_cast<SDL_Keymod>(modifiers));
}

const char* screen_name(calc::Screen screen) {
    switch (screen) {
        case calc::Screen::Home: return "Home";
        case calc::Screen::Graph: return "Graph";
        case calc::Screen::YEquals: return "YEquals";
        case calc::Screen::Window: return "Window";
        case calc::Screen::Settings: return "Settings";
        case calc::Screen::About: return "About";
        case calc::Screen::Table: return "Table";
        case calc::Screen::MathMenu: return "MathMenu";
        case calc::Screen::Solver: return "Solver";
        case calc::Screen::Statistics: return "Statistics";
        default: return "Unknown";
    }
}

bool run_script(const char* path, EmulatorClock& clock, InputState& input, calc::Display& canvas,
                const calc::Color* lcd, const std::vector<Button>& buttons) {
    std::ifstream file(path);
    if (!file) {
        std::fprintf(stderr, "Could not open script: %s\n", path);
        return false;
    }
    std::string line;
    int line_number = 0;
    while (std::getline(file, line)) {
        ++line_number;
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        std::istringstream stream(line);
        std::string command;
        stream >> command;
        std::string argument;
        std::getline(stream, argument);
        argument = trim(argument);
        bool ok = true;
        if (command == "key") {
            std::istringstream keys(argument);
            std::string name;
            ok = !argument.empty();
            while (ok && keys >> name) {
                const calc::Key key = named_key(name);
                ok = key != calc::Key::None;
                if (ok) tap_key(input, key);
            }
        } else if (command == "text") {
            for (char ch : argument) {
                if (ch == ' ') continue;
                const calc::Key key = emulator::text_key(ch);
                if (key == calc::Key::None) {
                    ok = false;
                    break;
                }
                tap_key(input, key);
            }
        } else if (command == "host") {
            const calc::Key key = scripted_host_key(argument);
            ok = key != calc::Key::None;
            if (ok) tap_key(input, key);
        } else if (command == "click") {
            std::istringstream coordinates(argument);
            int x = 0;
            int y = 0;
            ok = static_cast<bool>(coordinates >> x >> y);
            const int index = ok ? button_at(buttons, x, y) : -1;
            ok = index >= 0;
            if (ok) {
                input.hovered = index;
                tap_key(input, buttons[static_cast<std::size_t>(index)].key);
            }
        } else if (command == "down") {
            const calc::Key key = named_key(argument);
            ok = key != calc::Key::None;
            if (ok) {
                calc::calc_key_up(input.scripted);
                input.scripted = key;
                press_key(input, key);
            }
        } else if (command == "up") {
            calc::calc_key_up(input.scripted);
            input.scripted = calc::Key::None;
            ok = argument.empty();
        } else if (command == "tick") {
            std::istringstream duration(argument);
            int milliseconds = 0;
            ok = static_cast<bool>(duration >> milliseconds) && milliseconds >= 0 && milliseconds <= 60000;
            if (ok) {
                clock.manual_ms += static_cast<std::uint32_t>(milliseconds);
                calc::calc_tick();
            }
        } else if (command == "screenshot" || command == "lcd") {
            draw_frame(canvas, lcd, buttons, input);
            ok = !argument.empty() && (command == "lcd"
                ? save_screenshot(argument.c_str(), lcd, calc::kLcdWidth, calc::kLcdHeight)
                : save_screenshot(argument.c_str(), canvas.pixels, kWindowW, kWindowH));
        } else if (command == "expect") {
            std::istringstream expectation(argument);
            std::string kind;
            std::string value;
            expectation >> kind;
            std::getline(expectation, value);
            value = trim(value);
            if (kind == "expression") ok = value == calc::calc_debug_home_expression();
            else if (kind == "screen") ok = value == screen_name(calc::calc_screen());
            else if (kind == "layer") ok = value == (input.second ? "second" : input.alpha ? "alpha" : "none");
            else ok = false;
        } else {
            ok = false;
        }
        if (!ok) {
            std::fprintf(stderr, "%s:%d: failed: %s\n", path, line_number, line.c_str());
            return false;
        }
    }
    return !file.bad();
}

bool self_test(calc::Platform& platform, const std::vector<Button>& buttons) {
    int failures = 0;
    int checks = 0;
    const auto check = [&](bool condition, const char* message) {
        ++checks;
        if (!condition) {
            ++failures;
            std::fprintf(stderr, "FAIL: %s\n", message);
        }
    };
    check(buttons.size() == 50, "the physical keypad must retain 50 keys");
    std::size_t index = 0;
    for (int row = 0; row < 10; ++row) {
        for (int col = 0; col < 5; ++col) {
            if ((row == 1 || row == 2) && (col == 2 || col == 3)) continue;
            const Button& button = buttons[index++];
            check(button.x == 20 + 65 * col && button.y == 278 + 35 * row && button.w == 58 && button.h == 28,
                  "a keypad rectangle moved");
            check(button_at(buttons, button.x + button.w / 2, button.y + button.h / 2) == static_cast<int>(index - 1),
                  "button centers must hit their own key");
            check(text_width(compact_label(button.primary)) <= button.w - 4, "primary legend must fit its key");
            const char* secondary = compact_label(button.second);
            const char* alpha = compact_label(button.alpha);
            const int legend_gap = secondary[0] != '\0' && alpha[0] != '\0' ? 4 : 0;
            check(text_width(secondary) + text_width(alpha) + legend_gap <= button.w - 6,
                  "secondary and alpha legends must not overlap");
        }
    }
    constexpr int arrow_rectangles[4][4] = {{194, 313, 35, 22}, {157, 333, 35, 22}, {231, 333, 35, 22}, {194, 354, 35, 22}};
    for (const auto& expected : arrow_rectangles) {
        const Button& button = buttons[index++];
        check(button.x == expected[0] && button.y == expected[1] && button.w == expected[2] && button.h == expected[3],
              "an arrow rectangle moved");
    }
    check(button_at(buttons, 0, 0) == -1, "blank areas must not press a key");
    for (int letter = 0; letter < 26; ++letter) {
        const auto expected = static_cast<calc::Key>(static_cast<int>(calc::Key::LetterA) + letter);
        check(emulator::text_key(static_cast<char>('a' + letter)) == expected &&
              emulator::text_key(static_cast<char>('A' + letter)) == expected, "all letters must enter variables");
    }
    for (int digit = 0; digit < 10; ++digit) {
        const SDL_Keycode code = digit == 0 ? SDLK_KP_0 : SDLK_KP_1 + digit - 1;
        check(emulator::host_key(code) == static_cast<calc::Key>(static_cast<int>(calc::Key::Digit0) + digit),
              "all numeric keypad digits must work");
    }
    struct Binding { SDL_Keycode code; SDL_Keymod modifiers; calc::Key expected; };
    const Binding bindings[] = {
        {SDLK_EQUALS, KMOD_SHIFT, calc::Key::Add}, {SDLK_8, KMOD_SHIFT, calc::Key::Multiply},
        {SDLK_6, KMOD_SHIFT, calc::Key::Power}, {SDLK_9, KMOD_SHIFT, calc::Key::LParen},
        {SDLK_0, KMOD_SHIFT, calc::Key::RParen}, {SDLK_1, KMOD_SHIFT, calc::Key::None},
        {SDLK_KP_PLUS, KMOD_NONE, calc::Key::Add}, {SDLK_KP_MINUS, KMOD_NONE, calc::Key::Subtract},
        {SDLK_KP_MULTIPLY, KMOD_NONE, calc::Key::Multiply}, {SDLK_KP_DIVIDE, KMOD_NONE, calc::Key::Divide},
        {SDLK_KP_ENTER, KMOD_NONE, calc::Key::Enter}, {SDLK_KP_PERIOD, KMOD_NONE, calc::Key::Dot},
        {SDLK_F1, KMOD_NONE, calc::Key::YEquals}, {SDLK_F2, KMOD_NONE, calc::Key::Window},
        {SDLK_F3, KMOD_NONE, calc::Key::Zoom}, {SDLK_F4, KMOD_NONE, calc::Key::Trace},
        {SDLK_F5, KMOD_NONE, calc::Key::Graph}, {SDLK_F6, KMOD_NONE, calc::Key::Home},
        {SDLK_F7, KMOD_NONE, calc::Key::Mode}, {SDLK_F8, KMOD_NONE, calc::Key::Math},
        {SDLK_F9, KMOD_NONE, calc::Key::Vars}, {SDLK_F10, KMOD_NONE, calc::Key::Stat},
        {SDLK_F11, KMOD_NONE, calc::Key::Table}, {SDLK_TAB, KMOD_NONE, calc::Key::Second},
        {SDLK_BACKQUOTE, KMOD_NONE, calc::Key::Alpha}, {SDLK_SPACE, KMOD_CTRL, calc::Key::Second},
        {SDLK_SPACE, KMOD_ALT, calc::Key::Alpha}, {SDLK_s, KMOD_ALT, calc::Key::Sin},
        {SDLK_s, static_cast<SDL_Keymod>(KMOD_ALT | KMOD_SHIFT), calc::Key::ASin},
        {SDLK_c, KMOD_NONE, calc::Key::LetterC}, {SDLK_s, KMOD_CTRL, calc::Key::None},
        {SDLK_q, KMOD_GUI, calc::Key::None},
    };
    for (const Binding& binding : bindings) {
        check(emulator::host_key(binding.code, binding.modifiers) == binding.expected, "host binding mismatch");
    }
    check(scripted_host_key("Shift+8") == calc::Key::Multiply, "scripted shifted character");
    check(scripted_host_key("KP7") == calc::Key::Digit7, "scripted keypad character");
    check(emulator::uses_text_input(SDLK_8, KMOD_SHIFT), "live shifted symbols use layout-aware text events");
    check(!emulator::uses_text_input(SDLK_s, KMOD_ALT), "Alt shortcuts must not insert duplicate text");
    check(emulator::repeatable_key(calc::Key::Back) && emulator::repeatable_key(calc::Key::Left) &&
          !emulator::repeatable_key(calc::Key::Second) && !emulator::repeatable_key(calc::Key::Enter),
          "editing repeats, layer toggles and evaluation do not");

    calc::calc_init(platform);
    InputState input;
    SDL_KeyboardEvent event{};
    event.type = SDL_KEYDOWN;
    event.keysym.sym = SDLK_2;
    event.keysym.scancode = SDL_SCANCODE_2;
    keyboard_event(input, event);
    text_event(input, "2");
    event.keysym.sym = SDLK_EQUALS;
    event.keysym.scancode = SDL_SCANCODE_EQUALS;
    event.keysym.mod = KMOD_SHIFT;
    keyboard_event(input, event);
    text_event(input, "+");
    event.keysym.sym = SDLK_3;
    event.keysym.scancode = SDL_SCANCODE_3;
    event.keysym.mod = KMOD_NONE;
    keyboard_event(input, event);
    text_event(input, "3");
    check(std::strcmp(calc::calc_debug_home_expression(), "2+3") == 0, "real text event sequence must enter 2+3 once");
    check(is_pressed(input, calc::Key::Add), "shifted key has pressed feedback");
    event.type = SDL_KEYUP;
    event.keysym.sym = SDLK_EQUALS;
    event.keysym.scancode = SDL_SCANCODE_EQUALS;
    keyboard_event(input, event);
    check(!is_pressed(input, calc::Key::Add) && is_pressed(input, calc::Key::Digit3),
          "releasing Shift before its symbol releases only the original semantic key");
    release_all(input);
    check(!is_pressed(input, calc::Key::Digit2) && !is_pressed(input, calc::Key::Digit3), "focus loss clears held feedback");
    tap_key(input, calc::Key::Clear);
    event.type = SDL_KEYDOWN;
    event.repeat = 0;
    event.keysym.sym = 0x00e9;
    event.keysym.scancode = SDL_SCANCODE_2;
    event.keysym.mod = KMOD_SHIFT;
    keyboard_event(input, event);
    text_event(input, "2");
    check(std::strcmp(calc::calc_debug_home_expression(), "2") == 0,
          "a shifted Unicode layout key can produce an ASCII digit");
    event.type = SDL_KEYUP;
    keyboard_event(input, event);
    text_event(input, "3");
    check(std::strcmp(calc::calc_debug_home_expression(), "23") == 0 && !is_pressed(input, calc::Key::Digit3),
          "composition text committed after release is inserted without a stuck pressed state");
    tap_key(input, calc::Key::Clear);
    tap_key(input, calc::Key::Alpha);
    event.type = SDL_KEYDOWN;
    event.keysym.sym = SDLK_1;
    event.keysym.scancode = SDL_SCANCODE_1;
    event.keysym.mod = KMOD_NONE;
    keyboard_event(input, event);
    text_event(input, "1");
    event.repeat = 1;
    keyboard_event(input, event);
    text_event(input, "1");
    check(std::strcmp(calc::calc_debug_home_expression(), "Y") == 0,
          "holding a key that consumes ALPHA does not change its meaning on repeat");
    event.type = SDL_KEYUP;
    event.repeat = 0;
    keyboard_event(input, event);
    tap_key(input, calc::Key::Clear);
    tap_key(input, calc::Key::Alpha);
    event.type = SDL_KEYDOWN;
    event.keysym.sym = SDLK_KP_1;
    event.keysym.scancode = SDL_SCANCODE_KP_1;
    keyboard_event(input, event);
    event.repeat = 1;
    keyboard_event(input, event);
    check(std::strcmp(calc::calc_debug_home_expression(), "Y") == 0,
          "keypad repeats also stop after consuming a one-shot layer");
    release_all(input);
    tap_key(input, calc::Key::Clear);
    for (char letter = 'a'; letter <= 'z'; ++letter) tap_key(input, emulator::text_key(letter));
    check(std::strcmp(calc::calc_debug_home_expression(), "ABCDEFGHIJKLMNOPQRSTUVWXYZ") == 0,
          "typing every letter must not navigate, clear or insert functions");
    tap_key(input, calc::Key::Clear);
    tap_key(input, emulator::host_key(SDLK_TAB));
    check(input.second, "2ND is visibly latched");
    tap_key(input, calc::Key::Square);
    check(!input.second && std::strncmp(calc::calc_debug_home_expression(), "sqrt(", 5) == 0,
          "2ND plus square inserts a root and clears the latch");
    tap_key(input, calc::Key::Clear);
    tap_key(input, emulator::host_key(SDLK_BACKQUOTE));
    tap_key(input, calc::Key::Math);
    check(!input.alpha && std::strcmp(calc::calc_debug_home_expression(), "A") == 0,
          "ALPHA plus MATH enters A and clears the latch");
    tap_key(input, emulator::host_key(SDLK_F2));
    check(calc::calc_screen() == calc::Screen::Window, "F2 opens the window editor");
    tap_key(input, emulator::host_key(SDLK_F6));
    check(calc::calc_screen() == calc::Screen::Home, "F6 returns home");
    calc::calc_render();
    check(!calc::calc_needs_render(), "core can remain idle after rendering");
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, kWindowW, kWindowH, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer* renderer = surface == nullptr ? nullptr : SDL_CreateSoftwareRenderer(surface);
    SDL_Texture* texture = nullptr;
    check(renderer != nullptr && recreate_texture(renderer, texture) && recreate_texture(renderer, texture),
          "display texture can be recreated after device loss without a window");
    if (texture != nullptr) {
        Uint32 format = 0;
        int access = 0;
        int width = 0;
        int height = 0;
        check(SDL_QueryTexture(texture, &format, &access, &width, &height) == 0 &&
              format == SDL_PIXELFORMAT_RGB565 && access == SDL_TEXTUREACCESS_STREAMING &&
              width == kWindowW && height == kWindowH, "restored texture retains its fixed framebuffer contract");
    }
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(surface);
    std::printf("Emulator self-test: %d checks, %d failures\n", checks, failures);
    return failures == 0;
}

void print_help() {
    std::printf(
        "Calculator emulator\n"
        "  --self-test            Check keyboard, input flows and the fixed keypad layout\n"
        "  --screenshot PATH     Save the complete emulator as PPM and exit\n"
        "  --lcd-screenshot PATH Save only the 320x240 LCD and exit\n"
        "  --script PATH         Run deterministic key/text/click commands and exit\n"
        "  --headless            Initialize without opening a window\n"
        "  --state-dir PATH      Use this session folder (also opts scripts into saving)\n"
        "  --no-state            Start fresh without loading or saving a session\n"
        "  --help                Show this help\n\n"
        "F1-F5: Y=, Window, Zoom, Trace, Graph. F6: Home. F7: Mode.\n"
        "F8: Math. F9: Vars. F10: Stat. F11: Table. F12: full screenshot.\n"
        "Tab: 2ND. Backquote: ALPHA. A-Z: variables. Alt+S/C/T: trig.\n"
        "See docs/keymap.md for all shortcuts and the script format.\n");
}

}  // namespace

int run_emulator(int argc, char** argv) {
    bool test = false;
    bool headless = false;
    const char* screenshot = nullptr;
    const char* lcd_screenshot = nullptr;
    const char* script = nullptr;
    const char* state_directory = nullptr;
    bool no_state = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--help") == 0) {
            print_help();
            return 0;
        }
        if (std::strcmp(argv[i], "--self-test") == 0) test = true;
        else if (std::strcmp(argv[i], "--headless") == 0) headless = true;
        else if (std::strcmp(argv[i], "--no-state") == 0) no_state = true;
        else if ((std::strcmp(argv[i], "--screenshot") == 0 || std::strcmp(argv[i], "--lcd-screenshot") == 0 ||
                  std::strcmp(argv[i], "--script") == 0 || std::strcmp(argv[i], "--state-dir") == 0) && i + 1 < argc) {
            const char* option = argv[i++];
            if (std::strcmp(option, "--screenshot") == 0) screenshot = argv[i];
            else if (std::strcmp(option, "--lcd-screenshot") == 0) lcd_screenshot = argv[i];
            else if (std::strcmp(option, "--state-dir") == 0) state_directory = argv[i];
            else script = argv[i];
        } else {
            std::fprintf(stderr, "Unknown or incomplete option: %s\n", argv[i]);
            return 2;
        }
    }
    if (state_directory != nullptr && (no_state || test)) {
        std::fprintf(stderr, "--state-dir cannot be combined with --no-state or --self-test\n");
        return 2;
    }
    headless = headless || test || screenshot != nullptr || lcd_screenshot != nullptr || script != nullptr;
    std::array<calc::Color, calc::kLcdWidth * calc::kLcdHeight> lcd{};
    std::vector<calc::Color> canvas(static_cast<std::size_t>(kWindowW * kWindowH));
    calc::Display lcd_display{lcd.data(), calc::kLcdWidth, calc::kLcdHeight};
    calc::Display canvas_display{canvas.data(), kWindowW, kWindowH};
    EmulatorClock clock{std::chrono::steady_clock::now(), headless, 0};
    calc::Platform platform{};
    platform.display = lcd_display;
    emulator::SessionStore session_store;
    char storage_notice[80]{};
    const bool use_storage = !no_state && (!headless || state_directory != nullptr);
    if (use_storage) {
        // Automation stays isolated unless an explicit folder opts it in.
        char* preferred = state_directory == nullptr ? SDL_GetPrefPath("evander-davis", "calculator") : nullptr;
        const char* directory = state_directory != nullptr ? state_directory : preferred;
        if (directory != nullptr && directory[0] != '\0' &&
            session_store.open(std::filesystem::u8path(directory), sizeof(calc::CalcReal) == sizeof(float))) {
            platform.storage = {&session_store, emulator::SessionStore::read, emulator::SessionStore::write};
        } else {
            std::snprintf(storage_notice, sizeof(storage_notice), "SESSION NOT SAVED: FOLDER UNAVAILABLE");
            std::fprintf(stderr, "%s: %s\n", storage_notice,
                         session_store.error().empty() ? SDL_GetError() : session_store.error().c_str());
        }
        SDL_free(preferred);
        if (headless && !session_store.available()) return 1;
    }
    platform.clock = {&clock, millis};
    platform.logger = {nullptr, log_message};
    calc::calc_init(platform);
    if (calc::calc_persistence_status() == calc::PersistenceStatus::InvalidSnapshot ||
        (calc::calc_persistence_status() == calc::PersistenceStatus::NoSnapshot && !session_store.error().empty())) {
        session_store.preserve_rejected_snapshot();
        std::snprintf(storage_notice, sizeof(storage_notice), "SAVED SESSION DAMAGED; USING DEFAULTS");
        std::fprintf(stderr, "%s: %s (kept for recovery)\n", storage_notice, session_store.path().u8string().c_str());
    } else if (calc::calc_persistence_status() == calc::PersistenceStatus::IncompatibleSnapshot) {
        std::snprintf(storage_notice, sizeof(storage_notice), "SESSION FORMAT UNSUPPORTED; NOT SAVING");
        std::fprintf(stderr, "%s: %s\n", storage_notice, session_store.path().u8string().c_str());
    }
    // The notice stays visible until a save succeeds, including across input
    // and screenshot notifications. Never silently discard a write error.
    auto save_session = [&]() {
        const calc::PersistenceStatus status = calc::calc_save_state();
        if (status == calc::PersistenceStatus::Saved || status == calc::PersistenceStatus::Unchanged) {
            storage_notice[0] = '\0';
            return true;
        }
        if (status == calc::PersistenceStatus::IncompatibleSnapshot) {
            std::snprintf(storage_notice, sizeof(storage_notice), "SESSION FORMAT UNSUPPORTED; NOT SAVING");
        } else {
            std::snprintf(storage_notice, sizeof(storage_notice), "SESSION SAVE FAILED; CHANGES IN MEMORY");
        }
        std::fprintf(stderr, "%s: %s\n", storage_notice, session_store.error().c_str());
        return false;
    };
    const std::vector<Button> buttons = make_buttons();
    InputState input;
    if (test) return self_test(platform, buttons) ? 0 : 1;
    if (script != nullptr && !run_script(script, clock, input, canvas_display, lcd.data(), buttons)) return 1;
    draw_frame(canvas_display, lcd.data(), buttons, input);
    if (screenshot != nullptr && !save_screenshot(screenshot, canvas.data(), kWindowW, kWindowH)) {
        std::fprintf(stderr, "Could not save screenshot: %s\n", screenshot);
        return 1;
    }
    if (lcd_screenshot != nullptr && !save_screenshot(lcd_screenshot, lcd.data(), calc::kLcdWidth, calc::kLcdHeight)) {
        std::fprintf(stderr, "Could not save screenshot: %s\n", lcd_screenshot);
        return 1;
    }
    if (headless) return use_storage && script != nullptr && !save_session() ? 1 : 0;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    SDL_Window* window = SDL_CreateWindow("Calculator - F1-F5 graph tools, F6 home",
                                          SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                          kWindowW, kWindowH,
                                          SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (window == nullptr) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_SetWindowMinimumSize(window, kWindowW, kWindowH);
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (renderer == nullptr) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (renderer == nullptr) {
        std::fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_RenderSetLogicalSize(renderer, kWindowW, kWindowH);
    SDL_SetRenderDrawColor(renderer, 13, 20, 31, 255);
    SDL_Texture* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, kWindowW, kWindowH);
    if (texture == nullptr) {
        std::fprintf(stderr, "SDL_CreateTexture failed: %s\n", SDL_GetError());
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_StartTextInput();
    bool running = true;
    bool render_failed = false;
    bool redraw = true;
    bool session_used = false;
    emulator::SessionSaveDeadline save_deadline;
    const auto session_changed = [&]() {
        if (!session_store.available()) return;
        session_used = true;
        if (calc::calc_persistence_status() != calc::PersistenceStatus::IncompatibleSnapshot)
            save_deadline.changed(millis(&clock));
    };
    char notice[80]{};
    while (running) {
        calc::calc_tick();
        if (save_deadline.remaining(millis(&clock)) == 0) {
            const bool saved = save_session();
            save_deadline.completed(!saved, millis(&clock));
            redraw = true;
        }
        if (redraw || calc::calc_needs_render()) {
            draw_frame(canvas_display, lcd.data(), buttons, input,
                       storage_notice[0] != '\0' ? storage_notice : notice);
            SDL_UpdateTexture(texture, nullptr, canvas.data(), kWindowW * static_cast<int>(sizeof(calc::Color)));
            SDL_RenderClear(renderer);
            SDL_RenderCopy(renderer, texture, nullptr, nullptr);
            SDL_RenderPresent(renderer);
            redraw = false;
        }
        const std::uint32_t remaining = std::min(calc::calc_millis_until_tick(), save_deadline.remaining(millis(&clock)));
        SDL_Event event{};
        const int received = remaining == UINT32_MAX ? SDL_WaitEvent(&event)
            : SDL_WaitEventTimeout(&event, static_cast<int>(std::max(1u, remaining)));
        if (received == 0) continue;
        do {
            if (event.type == SDL_QUIT) {
                running = false;
            } else if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_F12) {
                if (event.key.repeat == 0) {
                    draw_frame(canvas_display, lcd.data(), buttons, input);
                    const bool lcd_only = (event.key.keysym.mod & KMOD_SHIFT) != 0;
                    const char* path = lcd_only ? "lcd_screenshot.ppm" : "emulator_screenshot.ppm";
                    const bool saved = lcd_only ? save_screenshot(path, lcd.data(), calc::kLcdWidth, calc::kLcdHeight)
                                                : save_screenshot(path, canvas.data(), kWindowW, kWindowH);
                    std::snprintf(notice, sizeof(notice), "%s %s", saved ? "SAVED" : "FAILED", path);
                    redraw = true;
                }
            } else if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) {
                const bool handled = keyboard_event(input, event.key);
                redraw = handled || redraw;
                if (handled && event.type == SDL_KEYDOWN) session_changed();
                if (event.type == SDL_KEYDOWN) notice[0] = '\0';
            } else if (event.type == SDL_TEXTINPUT) {
                const bool handled = text_event(input, event.text.text);
                redraw = handled || redraw;
                if (handled) session_changed();
            } else if (event.type == SDL_MOUSEMOTION) {
                // SDL_RenderSetLogicalSize scales mouse events into these fixed logical coordinates.
                const int hovered = button_at(buttons, event.motion.x, event.motion.y);
                if (hovered != input.hovered) {
                    input.hovered = hovered;
                    notice[0] = '\0';
                    redraw = true;
                }
            } else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
                const int index = button_at(buttons, event.button.x, event.button.y);
                if (index >= 0) {
                    input.mouse = buttons[static_cast<std::size_t>(index)].key;
                    press_key(input, input.mouse);
                    session_changed();
                    input.hovered = index;
                    notice[0] = '\0';
                    SDL_CaptureMouse(SDL_TRUE);
                    redraw = true;
                }
            } else if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
                calc::calc_key_up(input.mouse);
                input.mouse = calc::Key::None;
                SDL_CaptureMouse(SDL_FALSE);
                redraw = true;
            } else if (event.type == SDL_WINDOWEVENT) {
                if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                    release_all(input);
                    SDL_CaptureMouse(SDL_FALSE);
                }
                if (event.window.event == SDL_WINDOWEVENT_LEAVE) input.hovered = -1;
                redraw = true;
            } else if (event.type == SDL_RENDER_DEVICE_RESET) {
                // Device loss invalidates every texture, not just its pixels.
                if (!recreate_texture(renderer, texture)) {
                    std::fprintf(stderr, "Could not restore display texture: %s\n", SDL_GetError());
                    render_failed = true;
                    running = false;
                }
                redraw = true;
            } else if (event.type == SDL_RENDER_TARGETS_RESET) {
                redraw = true;
            }
        } while (SDL_PollEvent(&event) != 0);
    }
    const bool save_failed = session_used && !save_session();
    release_all(input);
    SDL_StopTextInput();
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return render_failed || save_failed ? 1 : 0;
}

#if !defined(CALC_EMULATOR_NO_MAIN)
int main(int argc, char** argv) { return run_emulator(argc, argv); }
#endif
