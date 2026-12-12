#pragma once

#include "calc/calculator.hpp"

#include <SDL.h>

namespace emulator {

inline calc::Key text_key(char ch) {
    if (ch >= '0' && ch <= '9') {
        return static_cast<calc::Key>(static_cast<int>(calc::Key::Digit0) + ch - '0');
    }
    if (ch >= 'a' && ch <= 'z') {
        return static_cast<calc::Key>(static_cast<int>(calc::Key::LetterA) + ch - 'a');
    }
    if (ch >= 'A' && ch <= 'Z') {
        return static_cast<calc::Key>(static_cast<int>(calc::Key::LetterA) + ch - 'A');
    }
    switch (ch) {
        case '.': return calc::Key::Dot;
        case ',': return calc::Key::Comma;
        case '+': return calc::Key::Add;
        case '-': return calc::Key::Subtract;
        case '*': return calc::Key::Multiply;
        case '/': return calc::Key::Divide;
        case '^': return calc::Key::Power;
        case '(': return calc::Key::LParen;
        case ')': return calc::Key::RParen;
        case '=': return calc::Key::Equal;
        case '_': return calc::Key::Negate;
        default: return calc::Key::None;
    }
}

// Printable input comes from SDL_TEXTINPUT in the live window, so shifted
// symbols follow the user's keyboard layout. This also supplies a US-layout
// fallback for deterministic "host Shift+8" scripts and keypad events.
inline calc::Key host_key(SDL_Keycode code, SDL_Keymod modifiers = KMOD_NONE) {
    const bool shift = (modifiers & KMOD_SHIFT) != 0;
    if ((modifiers & KMOD_GUI) != 0) {
        return calc::Key::None;
    }
    if (code == SDLK_SPACE && (modifiers & KMOD_CTRL) != 0) {
        return calc::Key::Second;
    }
    if (code == SDLK_SPACE && (modifiers & KMOD_ALT) != 0) {
        return calc::Key::Alpha;
    }
    if ((modifiers & KMOD_CTRL) != 0) {
        return calc::Key::None;
    }
    if ((modifiers & KMOD_ALT) != 0) {
        switch (code) {
            case SDLK_s: return shift ? calc::Key::ASin : calc::Key::Sin;
            case SDLK_c: return shift ? calc::Key::ACos : calc::Key::Cos;
            case SDLK_t: return shift ? calc::Key::ATan : calc::Key::Tan;
            case SDLK_l: return shift ? calc::Key::TenPower : calc::Key::Log;
            case SDLK_n: return shift ? calc::Key::ExpPower : calc::Key::Ln;
            case SDLK_r: return shift ? calc::Key::NthRoot : calc::Key::Sqrt;
            case SDLK_q: return calc::Key::Square;
            case SDLK_p: return calc::Key::Pi;
            case SDLK_e: return calc::Key::ConstE;
            case SDLK_i: return calc::Key::Imaginary;
            case SDLK_a: return calc::Key::Ans;
            case SDLK_f: return calc::Key::Fraction;
            case SDLK_d: return calc::Key::FracDecimal;
            case SDLK_o: return calc::Key::Store;
            case SDLK_b: return calc::Key::Apps;
            case SDLK_j: return calc::Key::Program;
            default: return calc::Key::None;
        }
    }
    switch (code) {
        case SDLK_KP_0: return calc::Key::Digit0;
        case SDLK_KP_1: return calc::Key::Digit1;
        case SDLK_KP_2: return calc::Key::Digit2;
        case SDLK_KP_3: return calc::Key::Digit3;
        case SDLK_KP_4: return calc::Key::Digit4;
        case SDLK_KP_5: return calc::Key::Digit5;
        case SDLK_KP_6: return calc::Key::Digit6;
        case SDLK_KP_7: return calc::Key::Digit7;
        case SDLK_KP_8: return calc::Key::Digit8;
        case SDLK_KP_9: return calc::Key::Digit9;
        case SDLK_KP_PERIOD:
        case SDLK_KP_DECIMAL: return calc::Key::Dot;
        case SDLK_KP_COMMA: return calc::Key::Comma;
        case SDLK_KP_PLUS: return calc::Key::Add;
        case SDLK_KP_MINUS: return calc::Key::Subtract;
        case SDLK_KP_MULTIPLY: return calc::Key::Multiply;
        case SDLK_KP_DIVIDE: return calc::Key::Divide;
        case SDLK_KP_POWER: return calc::Key::Power;
        case SDLK_KP_LEFTPAREN: return calc::Key::LParen;
        case SDLK_KP_RIGHTPAREN: return calc::Key::RParen;
        case SDLK_KP_EQUALS: return calc::Key::Equal;
        case SDLK_RETURN:
        case SDLK_KP_ENTER: return calc::Key::Enter;
        case SDLK_BACKSPACE: return calc::Key::Back;
        case SDLK_DELETE: return calc::Key::Delete;
        case SDLK_ESCAPE: return calc::Key::Clear;
        case SDLK_LEFT: return calc::Key::Left;
        case SDLK_RIGHT: return calc::Key::Right;
        case SDLK_UP: return calc::Key::Up;
        case SDLK_DOWN: return calc::Key::Down;
        case SDLK_HOME:
        case SDLK_F6: return calc::Key::Home;
        case SDLK_F1: return calc::Key::YEquals;
        case SDLK_F2: return calc::Key::Window;
        case SDLK_F3: return calc::Key::Zoom;
        case SDLK_F4: return calc::Key::Trace;
        case SDLK_F5: return calc::Key::Graph;
        case SDLK_F7: return calc::Key::Mode;
        case SDLK_F8: return calc::Key::Math;
        case SDLK_F9: return calc::Key::Vars;
        case SDLK_F10: return calc::Key::Stat;
        case SDLK_F11: return calc::Key::Table;
        case SDLK_TAB: return calc::Key::Second;
        case SDLK_BACKQUOTE: return calc::Key::Alpha;
        default: break;
    }
    if (shift) {
        switch (code) {
            case SDLK_EQUALS: return calc::Key::Add;
            case SDLK_8: return calc::Key::Multiply;
            case SDLK_6: return calc::Key::Power;
            case SDLK_9: return calc::Key::LParen;
            case SDLK_0: return calc::Key::RParen;
            case SDLK_MINUS: return calc::Key::Negate;
            default:
                if ((code >= SDLK_0 && code <= SDLK_9) || code == SDLK_COMMA ||
                    code == SDLK_PERIOD || code == SDLK_SLASH) {
                    return calc::Key::None;
                }
                break;
        }
    }
    return code >= 0 && code < 128 ? text_key(static_cast<char>(code)) : calc::Key::None;
}

inline bool uses_text_input(SDL_Keycode code, SDL_Keymod modifiers) {
    // SDL's printable keycodes are Unicode; a French key can report U+00E9
    // before Shift produces the ASCII "2" in its following text event.
    return code >= SDLK_SPACE && code <= 0x10ffff && code != SDLK_DELETE && code != SDLK_BACKQUOTE &&
           (modifiers & (KMOD_CTRL | KMOD_ALT | KMOD_GUI)) == 0;
}

inline bool repeatable_key(calc::Key key) {
    return (key >= calc::Key::Digit0 && key <= calc::Key::Equal) ||
           (key >= calc::Key::LetterA && key <= calc::Key::LetterZ) ||
           key == calc::Key::Back || key == calc::Key::Delete ||
           key == calc::Key::Left || key == calc::Key::Right ||
           key == calc::Key::Up || key == calc::Key::Down;
}

}  // namespace emulator
