import argparse
from collections import deque
from enum import IntEnum
from html import escape
from pathlib import Path
import struct
import threading
import time
import tkinter as tk

try:
    import serial
    from serial.tools import list_ports
except ModuleNotFoundError:
    serial = None
    list_ports = None


WIDTH = 320
HEIGHT = 240
FRAME_MAGIC = b"CFRM"
DIRTY_MAGIC = b"CDRT"
BATCH_MAGIC = b"CBAT"
END_MAGIC = b"CEND"
PACKET_MAGICS = (FRAME_MAGIC, DIRTY_MAGIC, BATCH_MAGIC, END_MAGIC)
RGB565_BYTES = WIDTH * HEIGHT * 2
RGB888_BYTES = WIDTH * HEIGHT * 3
PPM_HEADER = b"P6\n320 240\n255\n"


class CalcKey(IntEnum):
    None_ = 0
    Digit0 = 1
    Digit1 = 2
    Digit2 = 3
    Digit3 = 4
    Digit4 = 5
    Digit5 = 6
    Digit6 = 7
    Digit7 = 8
    Digit8 = 9
    Digit9 = 10
    Dot = 11
    Add = 12
    Subtract = 13
    Multiply = 14
    Divide = 15
    Power = 16
    LParen = 17
    RParen = 18
    Equal = 19
    Enter = 20
    Clear = 21
    Delete = 22
    Back = 23
    Left = 24
    Right = 25
    Up = 26
    Down = 27
    Home = 28
    Graph = 29
    YEquals = 30
    Window = 31
    Settings = 32
    About = 33
    Table = 34
    Vars = 35
    Sin = 36
    Cos = 37
    Tan = 38
    ASin = 39
    ACos = 40
    ATan = 41
    Sqrt = 42
    Log = 43
    Ln = 44
    Ans = 45
    Pi = 46
    ConstE = 47
    X = 48
    LetterA = 49
    LetterB = 50
    LetterC = 51
    LetterD = 52
    LetterE = 53
    LetterF = 54
    LetterG = 55
    LetterH = 56
    LetterI = 57
    LetterJ = 58
    LetterK = 59
    LetterL = 60
    LetterM = 61
    LetterN = 62
    LetterO = 63
    LetterP = 64
    LetterQ = 65
    LetterR = 66
    LetterS = 67
    LetterT = 68
    LetterU = 69
    LetterV = 70
    LetterW = 71
    LetterX = 72
    LetterY = 73
    LetterZ = 74
    Second = 75
    Alpha = 76
    Mode = 77
    Zoom = 78
    Trace = 79
    Stat = 80
    Math = 81
    Apps = 82
    Program = 83
    NthRoot = 84
    FracDecimal = 85
    Square = 86
    Comma = 87
    Store = 88
    On = 89
    Negate = 90
    Fraction = 91
    Imaginary = 92
    TenPower = 93
    ExpPower = 94


# These enum values are the USB protocol. Never reorder them to match a UI.
KEYS = {str(digit): CalcKey(CalcKey.Digit0 + digit) for digit in range(10)}
KEYS.update({chr(ord("a") + index): CalcKey(CalcKey.LetterA + index) for index in range(26)})
KEYS.update({
    ".": CalcKey.Dot, ",": CalcKey.Comma, "+": CalcKey.Add,
    "-": CalcKey.Subtract, "*": CalcKey.Multiply, "/": CalcKey.Divide,
    "^": CalcKey.Power, "(": CalcKey.LParen, ")": CalcKey.RParen,
    "=": CalcKey.Equal, "_": CalcKey.Negate,
})
SPECIAL = {
    "Return": CalcKey.Enter, "Escape": CalcKey.Clear,
    "Delete": CalcKey.Delete, "BackSpace": CalcKey.Back,
    "Left": CalcKey.Left, "Right": CalcKey.Right,
    "Up": CalcKey.Up, "Down": CalcKey.Down,
    "Home": CalcKey.Home, "Tab": CalcKey.Second, "ISO_Left_Tab": CalcKey.Second,
    "grave": CalcKey.Alpha, "asciitilde": CalcKey.Alpha,
    "F1": CalcKey.YEquals, "F2": CalcKey.Window, "F3": CalcKey.Zoom,
    "F4": CalcKey.Trace, "F5": CalcKey.Graph, "F6": CalcKey.Home,
    "F7": CalcKey.Mode, "F8": CalcKey.Math, "F9": CalcKey.Vars,
    "F10": CalcKey.Stat, "F11": CalcKey.Table,
    "KP_Enter": CalcKey.Enter, "KP_Decimal": CalcKey.Dot, "KP_Delete": CalcKey.Dot,
    "KP_Separator": CalcKey.Comma, "KP_Add": CalcKey.Add, "KP_Subtract": CalcKey.Subtract,
    "KP_Multiply": CalcKey.Multiply, "KP_Divide": CalcKey.Divide, "KP_Equal": CalcKey.Equal,
    "KP_Insert": CalcKey.Digit0, "KP_End": CalcKey.Digit1, "KP_Down": CalcKey.Digit2,
    "KP_Next": CalcKey.Digit3, "KP_Left": CalcKey.Digit4, "KP_Begin": CalcKey.Digit5,
    "KP_Right": CalcKey.Digit6, "KP_Home": CalcKey.Digit7, "KP_Up": CalcKey.Digit8,
    "KP_Prior": CalcKey.Digit9,
}
SPECIAL.update({f"KP_{digit}": CalcKey(CalcKey.Digit0 + digit) for digit in range(10)})
ALT_KEYS = {
    "s": (CalcKey.Sin, CalcKey.ASin), "c": (CalcKey.Cos, CalcKey.ACos),
    "t": (CalcKey.Tan, CalcKey.ATan), "l": (CalcKey.Log, CalcKey.TenPower),
    "n": (CalcKey.Ln, CalcKey.ExpPower), "r": (CalcKey.Sqrt, CalcKey.NthRoot),
    "q": (CalcKey.Square, CalcKey.Square), "p": (CalcKey.Pi, CalcKey.Pi),
    "e": (CalcKey.ConstE, CalcKey.ConstE), "i": (CalcKey.Imaginary, CalcKey.Imaginary),
    "a": (CalcKey.Ans, CalcKey.Ans), "f": (CalcKey.Fraction, CalcKey.Fraction),
    "d": (CalcKey.FracDecimal, CalcKey.FracDecimal), "o": (CalcKey.Store, CalcKey.Store),
    "b": (CalcKey.Apps, CalcKey.Apps), "j": (CalcKey.Program, CalcKey.Program),
}
SYMBOL_NAMES = {
    "period": ".", "comma": ",", "plus": "+", "minus": "-", "asterisk": "*",
    "slash": "/", "asciicircum": "^", "parenleft": "(", "parenright": ")",
    "equal": "=", "underscore": "_",
}


def host_key(keysym, char="", state=0, windowing_system="x11"):
    # Tk uses platform-specific modifier masks. In particular, Windows Mod1
    # is NumLock, not Alt; macOS Mod1 is Command and Mod2 is Option.
    shift = bool(state & 0x1)
    control = bool(state & 0x4)
    alt_mask = {"aqua": 0x10, "win32": 0x20000}.get(windowing_system, 0x8)
    alt = bool(state & alt_mask)
    command = windowing_system == "aqua" and bool(state & 0x8)
    if command:
        return None
    if keysym == "space" and control:
        return CalcKey.Second
    if keysym == "space" and alt:
        return CalcKey.Alpha
    if control:
        return None
    if alt:
        # Aqua may report an Option-translated keysym (e.g. ssharp for S).
        # Do not guess the original letter from a glyph or a US key position;
        # these shortcuts apply only when Tk supplies the letter keysym.
        binding = ALT_KEYS.get(keysym.lower())
        return binding[int(shift)] if binding else None
    if keysym in SPECIAL:
        return SPECIAL[keysym]
    # The translated character is authoritative, so French Shift+é can type 2
    # and shifted operators never turn back into their unshifted digits.
    if char:
        return KEYS.get(char.lower())
    return KEYS.get(SYMBOL_NAMES.get(keysym, keysym).lower())


def packed_aqua_keycodes(windowing_system, patchlevel):
    # This representation is verified in Tk 8.6.18. Keep older, unverified
    # encodings untouched; numeric magnitude cannot distinguish them because
    # a real virtual key of zero can produce a small packed keycode.
    try:
        version = tuple(int(part) for part in patchlevel.split(".")[:3])
    except ValueError:
        return False
    return windowing_system == "aqua" and version >= (8, 6, 18)


def host_token(keycode, packed_aqua=False):
    if packed_aqua:
        # Tk's macOS KeyEvent.c / MacKeycode: virt8 | Option/Shift2 | char22.
        # https://github.com/tcltk/tk/blob/core-8-6-branch/macosx/tkMacOSXPrivate.h
        virtual = (keycode >> 24) & 0xFF
        # insertText emits synthetic press-only events with virt >= 0x80.
        # They are text taps, not physical keys awaiting a release.
        return None if virtual >= 0x80 else ("host", virtual)
    return ("host", keycode)


def repeatable_key(key):
    return (CalcKey.Digit0 <= key <= CalcKey.Equal or CalcKey.LetterA <= key <= CalcKey.LetterZ or
            key in (CalcKey.Back, CalcKey.Delete, CalcKey.Left, CalcKey.Right, CalcKey.Up, CalcKey.Down))


class KeyInput:
    """Host key lifecycle only; calculator layers are still interpreted on-device."""

    def __init__(self, send, changed=lambda: None):
        self.send = send
        self.changed = changed
        self.held = {}
        self.second = False
        self.alpha = False

    def press(self, token, key):
        if key is None:
            return False
        previous = self.held.get(token)
        if previous is not None:
            original, repeat = previous
            if original != key or not repeat or self.second or self.alpha:
                return False
            return self.send(key) is not False
        self.held[token] = (key, repeatable_key(key) and not (self.second or self.alpha))
        sent = self.send(key) is not False
        if sent:
            if key == CalcKey.Second:
                self.second, self.alpha = not self.second, False
            elif key == CalcKey.Alpha:
                self.second, self.alpha = False, not self.alpha
            else:
                self.second = self.alpha = False
        self.changed()
        return sent

    def release(self, token):
        if self.held.pop(token, None) is not None:
            self.changed()

    def focus_lost(self):
        self.held.clear()
        # Keep the one-shot layer: it also remains selected in the device core.
        self.changed()

    def pressed(self, key):
        return any(held_key == key for held_key, _repeat in self.held.values())


KEYPAD_ROWS = (
    (("Y=", "STATPLT", "F1", CalcKey.YEquals), ("WINDOW", "TBLSET", "F2", CalcKey.Window), ("ZOOM", "FORMAT", "F3", CalcKey.Zoom), ("TRACE", "CALC", "F4", CalcKey.Trace), ("GRAPH", "TABLE", "F5", CalcKey.Graph)),
    (("2ND", "", "", CalcKey.Second), ("n/d", "MODE", "", CalcKey.Fraction), None, None, ("DEL", "", "", CalcKey.Delete)),
    (("ALPHA", "A-LOCK", "", CalcKey.Alpha), ("X,T,t,n", "LINK", "", CalcKey.X), None, None, ("STAT", "LIST", "", CalcKey.Stat)),
    (("MATH", "TEST", "A", CalcKey.Math), ("APPS", "ANGLE", "B", CalcKey.Apps), ("PRGM", "DRAW", "C", CalcKey.Program), ("VARS", "DISTR", "", CalcKey.Vars), ("CLEAR", "", "", CalcKey.Clear)),
    (("^", "ROOT", "D", CalcKey.Power), ("SIN", "SIN^-1", "E", CalcKey.Sin), ("COS", "COS^-1", "F", CalcKey.Cos), ("TAN", "TAN^-1", "G", CalcKey.Tan), ("<>", "π", "H", CalcKey.FracDecimal)),
    (("x^2", "SQRT", "I", CalcKey.Square), (",", "EE", "J", CalcKey.Comma), ("(", "{", "K", CalcKey.LParen), (")", "}", "L", CalcKey.RParen), ("÷", "𝑒", "M", CalcKey.Divide)),
    (("LOG", "10^x", "N", CalcKey.Log), ("7", "u", "O", CalcKey.Digit7), ("8", "v", "P", CalcKey.Digit8), ("9", "w", "Q", CalcKey.Digit9), ("×", "[", "R", CalcKey.Multiply)),
    (("LN", "𝑒^x", "S", CalcKey.Ln), ("4", "L4", "T", CalcKey.Digit4), ("5", "L5", "U", CalcKey.Digit5), ("6", "L6", "V", CalcKey.Digit6), ("-", "]", "W", CalcKey.Subtract)),
    (("STO>", "RCL", "X", CalcKey.Store), ("1", "L1", "Y", CalcKey.Digit1), ("2", "L2", "Z", CalcKey.Digit2), ("3", "L3", "t", CalcKey.Digit3), ("+", "MEM", '"', CalcKey.Add)),
    (("ON", "OFF", "", CalcKey.On), ("0", "CATALOG", "SPACE", CalcKey.Digit0), (".", "", "𝑖", CalcKey.Dot), ("(-)", "ANS", "?", CalcKey.Negate), ("ENTER", "ENTRY", "SOLVE", CalcKey.Enter)),
)

ARROW_KEYS = (
    ("▲", CalcKey.Up, 0, 1),
    ("◀", CalcKey.Left, 1, 0),
    ("▶", CalcKey.Right, 1, 2),
    ("▼", CalcKey.Down, 2, 1),
)


def keypad_button_text(primary, second, alpha):
    legends = "  ".join(label for label in (second, alpha) if label)
    return f"{legends}\n{primary}" if legends else f"\n{primary}"


KEYPAD_BACKGROUND = "#18212f"
BUTTON_GEOMETRY = {"width": 14, "height": 2, "font": ("Segoe UI", 7), "bd": 2}
ARROW_GEOMETRY = {"width": 4, "height": 1, "font": ("Segoe UI Symbol", 9, "bold"), "bd": 2}
COMPACT_LABELS = {
    "STATPLT": "PLOT", "TBLSET": "TBL", "TABLE": "TBL", "FORMAT": "FMT",
    "SIN^-1": "ASIN", "COS^-1": "ACOS", "TAN^-1": "ATAN",
    "X,T,t,n": "X,T,N", "CATALOG": "CAT", "SPACE": "SP", "ENTRY": "ENT", "SOLVE": "SLV",
}


def compact_label(label):
    return COMPACT_LABELS.get(label, label)


def key_palette(key, held=False):
    number = CalcKey.Digit0 <= key <= CalcKey.Digit9 or key in (CalcKey.Dot, CalcKey.Negate)
    light = number or key in (CalcKey.Second, CalcKey.Alpha)
    face = "#e4eaf1" if number else "#344154"
    if CalcKey.Add <= key <= CalcKey.Divide:
        face = "#3d587e"
    face = {CalcKey.Enter: "#2a5ebf", CalcKey.Second: "#ebb83d", CalcKey.Alpha: "#76c1a6"}.get(key, face)
    if held:
        face = "#a3d5ea" if light else "#2472a6"
    return {
        "face": face, "text": "#172435" if light else "#f2f6fc",
        "second": "#744d07" if light else "#f7c75c",
        "alpha": "#16643e" if light else "#91e1b4",
    }


def keypad_preview(path):
    """Dependency-free style preview, not a native Tk screenshot.

    Tk keeps its original font-driven grid geometry; this compact logical
    preview uses the emulator's scale to make its label palette easy to review.
    """
    parts = ['<svg xmlns="http://www.w3.org/2000/svg" width="360" height="393" viewBox="0 0 360 393">',
             '<desc>Keypad style preview. Native Tk button sizing and grid placement remain unchanged.</desc>',
             f'<rect width="360" height="393" fill="{KEYPAD_BACKGROUND}"/>',
             '<text x="20" y="17" fill="#a4b6cb" font-family="sans-serif" font-size="10">TETHER KEYPAD — STYLE PREVIEW</text>']

    def button(entry, x, y, width, height, shortcut=False):
        primary, second, alpha, key = entry
        palette = key_palette(key)
        parts.append(f'<g data-key="{key.name}"><rect x="{x}" y="{y}" width="{width}" height="{height}" rx="2" fill="{palette["face"]}" stroke="#09111d"/>')
        for label, tx, ty, anchor, color, size in (
            (second, x + 3, y + 9, "start", palette["second"], 8),
            (alpha, x + width - 3, y + 9, "end", "#b9c9dc" if shortcut else palette["alpha"], 8),
            (primary, x + width / 2, y + height - 5, "middle", palette["text"], 10),
        ):
            parts.append(f'<text x="{tx}" y="{ty}" text-anchor="{anchor}" font-family="sans-serif" font-size="{size}" fill="{color}">{escape(compact_label(label))}</text>')
        parts.append('</g>')

    for row, entries in enumerate(KEYPAD_ROWS):
        for column, entry in enumerate(entries):
            if entry is not None:
                button(entry, 20 + column * 65, 30 + row * 35, 58, 28, row == 0)
    arrows = ((194, 65), (157, 85), (231, 85), (194, 106))
    for (label, key, _row, _column), (x, y) in zip(ARROW_KEYS, arrows):
        button((label, "", "", key), x, y, 35, 22)
    parts.append('</svg>')
    Path(path).write_text("\n".join(parts), encoding="utf-8")


def find_default_port():
    ports = list(list_ports.comports())
    if len(ports) == 1:
        return ports[0].device
    for port in ports:
        text = f"{port.device} {port.description} {port.hwid}".lower()
        if "pico" in text or "rp2350" in text or "xiao" in text or "cdc" in text:
            return port.device
    return None


def read_exact(stream, size):
    data = bytearray()
    while len(data) < size:
        chunk = stream.read(size - len(data))
        if chunk:
            data.extend(chunk)
        else:
            time.sleep(0.001)
    return bytes(data)


def sync_to_magic(stream):
    window = bytearray()
    while True:
        byte = stream.read(1)
        if not byte:
            continue
        window += byte
        if len(window) > 4:
            del window[0]
        candidate = bytes(window)
        if candidate in PACKET_MAGICS:
            return candidate


def apply_rgb565_region(rgb, x, y, width, height, payload):
    validate_dirty_region(x, y, width, height)
    if len(payload) != width * height * 2:
        raise ValueError(f"Invalid dirty payload length {len(payload)}")

    payload_offset = 0
    for row in range(height):
        rgb_offset = ((y + row) * WIDTH + x) * 3
        for _ in range(width):
            value = payload[payload_offset] | (payload[payload_offset + 1] << 8)
            rgb[rgb_offset] = ((value >> 11) & 0x1F) * 255 // 31
            rgb[rgb_offset + 1] = ((value >> 5) & 0x3F) * 255 // 63
            rgb[rgb_offset + 2] = (value & 0x1F) * 255 // 31
            payload_offset += 2
            rgb_offset += 3


def validate_dirty_region(x, y, width, height):
    if (
        width <= 0
        or height <= 0
        or x < 0
        or y < 0
        or x + width > WIDTH
        or y + height > HEIGHT
    ):
        raise ValueError(f"Invalid dirty region {x},{y} {width}x{height}")


def rgb565_frame_to_rgb(payload):
    rgb = bytearray(RGB888_BYTES)
    apply_rgb565_region(rgb, 0, 0, WIDTH, HEIGHT, payload)
    return rgb


def read_batch_regions(stream, rgb, region_count):
    payload_bytes = 0
    wire_bytes = 0
    for _ in range(region_count):
        header = read_exact(stream, 8)
        x, y, width, height = struct.unpack("<HHHH", header)
        validate_dirty_region(x, y, width, height)
        if width > 16 or height > 16:
            raise ValueError(f"Dirty tile exceeds 16x16: {width}x{height}")
        payload = read_exact(stream, width * height * 2)
        apply_rgb565_region(rgb, x, y, width, height, payload)
        payload_bytes += len(payload)
        wire_bytes += len(header) + len(payload)
    return payload_bytes, wire_bytes


def run_protocol_self_test():
    rgb = bytearray(RGB888_BYTES)
    payload = struct.pack("<HHHH", 0xF800, 0x07E0, 0x001F, 0xFFFF)
    apply_rgb565_region(rgb, 3, 4, 2, 2, payload)

    def pixel(x, y):
        offset = (y * WIDTH + x) * 3
        return tuple(rgb[offset : offset + 3])

    assert pixel(3, 4) == (255, 0, 0)
    assert pixel(4, 4) == (0, 255, 0)
    assert pixel(3, 5) == (0, 0, 255)
    assert pixel(4, 5) == (255, 255, 255)

    class MemoryStream:
        def __init__(self, data):
            self.data = bytearray(data)

        def read(self, size):
            result = bytes(self.data[:size])
            del self.data[:size]
            return result

    assert sync_to_magic(MemoryStream(b"noise" + DIRTY_MAGIC)) == DIRTY_MAGIC
    batch_rgb = bytearray(RGB888_BYTES)
    batch_data = struct.pack("<HHHHH", 7, 8, 1, 1, 0xF800)
    batch_payload, batch_wire = read_batch_regions(MemoryStream(batch_data), batch_rgb, 1)
    assert batch_payload == 2 and batch_wire == 10
    assert tuple(batch_rgb[((8 * WIDTH + 7) * 3) : ((8 * WIDTH + 7) * 3 + 3)]) == (255, 0, 0)
    layout_keys = [entry[3] for row in KEYPAD_ROWS for entry in row if entry is not None]
    layout_keys.extend(key for _, key, _, _ in ARROW_KEYS)
    assert len(layout_keys) == 50
    assert SPECIAL["Left"] == CalcKey.Left
    assert SPECIAL["BackSpace"] == CalcKey.Back
    assert SPECIAL["F1"] == CalcKey.YEquals
    assert SPECIAL["F3"] == CalcKey.Zoom
    assert keypad_button_text("SIN", "SIN^-1", "E") == "SIN^-1  E\nSIN"
    try:
        apply_rgb565_region(rgb, WIDTH, 0, 1, 1, b"\0\0")
        raise AssertionError("out-of-bounds dirty region accepted")
    except ValueError:
        pass
    print("tether protocol self-test passed")


def run_input_self_test():
    for index in range(26):
        lower = chr(ord("a") + index)
        expected = CalcKey(CalcKey.LetterA + index)
        assert host_key(lower, lower) == expected
        assert host_key(lower.upper(), lower.upper(), 1) == expected
    for character in "0123456789.,+-*/^()=_":
        assert host_key("unshifted", character, 1) == KEYS[character]
    assert host_key("eacute", "2", 1) == CalcKey.Digit2
    assert host_key("exclam", "!", 1) is None
    assert host_key("c", "c") == CalcKey.LetterC
    assert host_key("s", "\\x13", 4) is None
    assert host_key("space", "", 4) == CalcKey.Second
    assert host_key("grave", "`") == CalcKey.Alpha
    for system, alt in (("x11", 8), ("win32", 0x20000), ("aqua", 16)):
        for letter, (plain, inverse) in ALT_KEYS.items():
            assert host_key(letter, "", alt, system) == plain
            assert host_key(letter.upper(), "", alt | 1, system) == inverse
        assert host_key("space", " ", alt, system) == CalcKey.Alpha
    assert host_key("s", "s", 8, "aqua") is None  # Command is not Option.
    assert host_key("s", "s", 8, "win32") == CalcKey.LetterS  # NumLock is not Alt.
    for digit in range(10):
        assert host_key(f"KP_{digit}") == CalcKey(CalcKey.Digit0 + digit)
    expected_functions = (CalcKey.YEquals, CalcKey.Window, CalcKey.Zoom, CalcKey.Trace, CalcKey.Graph,
                          CalcKey.Home, CalcKey.Mode, CalcKey.Math, CalcKey.Vars, CalcKey.Stat, CalcKey.Table)
    for number, key in enumerate(expected_functions, 1):
        assert host_key(f"F{number}") == key
    sent = []
    state = KeyInput(sent.append)
    state.press("tab", CalcKey.Second)
    state.press("tab", CalcKey.Second)
    assert sent == [CalcKey.Second] and state.second
    state.release("tab")
    state.press("square", CalcKey.Square)
    state.press("square", CalcKey.Square)
    assert sent == [CalcKey.Second, CalcKey.Square] and not state.second
    state.release("square")
    state.press("alpha", CalcKey.Alpha)
    state.release("alpha")
    state.press("digit", CalcKey.Digit1)
    state.press("digit", CalcKey.Digit1)
    assert sent[-2:] == [CalcKey.Alpha, CalcKey.Digit1] and len(sent) == 4
    state.release("digit")
    state.press("digit", CalcKey.Digit1)
    state.press("digit", CalcKey.Digit1)
    assert len(sent) == 6
    state.press("arrow", CalcKey.Left)
    state.release("digit")
    assert state.pressed(CalcKey.Left) and not state.pressed(CalcKey.Digit1)
    state.press("alpha", CalcKey.Alpha)
    state.focus_lost()
    assert not state.held and state.alpha  # Match the layer that remains on-device.
    before = len(sent)
    state.press("digit", CalcKey.Digit1)
    state.press("digit", CalcKey.Digit1)
    assert len(sent) == before + 1 and not state.alpha
    failing = KeyInput(lambda _key: False)
    failing.press("tab", CalcKey.Second)
    assert not failing.second
    print("tether input self-test passed")


class Viewer:
    def __init__(self, port, baud):
        self.ser = serial.Serial(port, baudrate=baud, timeout=0.05, write_timeout=0.2)
        self.root = tk.Tk()
        self.root.title(f"Calculator Tether - {port}")
        self.root.configure(bg=KEYPAD_BACKGROUND)
        self.windowing_system = self.root.tk.call("tk", "windowingsystem")
        self.packed_aqua_keys = packed_aqua_keycodes(self.windowing_system, self.root.tk.call("set", "tk_patchLevel"))
        self.pending_releases = {}
        self.screenshot_held = set()
        self.keycaps = {}
        self.hover_hint = None
        self.hover_key = None
        self.last_ppm = PPM_HEADER + bytes(RGB888_BYTES)
        self.input = KeyInput(self.send_key, self.refresh_keycaps)
        self.photo = tk.PhotoImage(width=WIDTH, height=HEIGHT)
        self.label = tk.Label(self.root, image=self.photo, bd=0)
        self.label.pack()
        self.frame_details = "Waiting for dirty-region keyframe..."
        self.status = tk.StringVar(value=self.frame_details)
        self.status_label = tk.Label(self.root, textvariable=self.status, anchor="w", width=1,
                                     bg=KEYPAD_BACKGROUND, fg="#a4b6cb")
        self.status_label.pack(fill="x")
        self.build_keypad()
        self.root.bind("<KeyPress>", self.on_key)
        self.root.bind("<KeyRelease>", self.on_key_release)
        self.root.bind("<FocusOut>", self.on_focus_out)
        self.root.protocol("WM_DELETE_WINDOW", self.close)

        # Once the controls have established their natural size, give the
        # toplevel an explicit geometry. Later status text can then be clipped
        # to the available width without changing the window's dimensions;
        # normal user drag-resizing remains enabled.
        self.root.update_idletasks()
        self.root.geometry(f"{self.root.winfo_reqwidth()}x{self.root.winfo_reqheight()}")

        self.rgb = bytearray(RGB888_BYTES)
        self.running = True
        self.frames = 0
        self.pending_wire_bytes = 0
        self.pending_tiles = 0
        self.pending_payload_bytes = 0
        self.pending_sequence = None
        self.pending_key_at = None
        self.frame_times = deque()
        self.wire_samples = deque()
        self.reader = threading.Thread(target=self.read_loop, daemon=True)
        self.reader.start()
        self.ser.write(b"R")

    def on_key(self, event):
        token = host_token(event.keycode, self.packed_aqua_keys)
        pending = self.pending_releases.pop(token, None)
        if pending is not None:
            self.root.after_cancel(pending)
        if event.keysym == "F12":
            if token not in self.screenshot_held:
                self.screenshot_held.add(token)
                try:
                    Path("lcd_screenshot.ppm").write_bytes(self.last_ppm)
                    self.status.set("Saved lcd_screenshot.ppm (320 x 240 LCD)")
                except OSError as exc:
                    self.status.set(f"Screenshot error: {exc}")
            return "break"
        key = host_key(event.keysym, event.char, event.state, self.windowing_system)
        if key is not None:
            if token is None:
                self.invoke_key(key)
            else:
                self.input.press(token, key)
            return "break"
        return None

    def on_key_release(self, event):
        token = host_token(event.keycode, self.packed_aqua_keys)
        if token is None:
            return None
        pending = self.pending_releases.pop(token, None)
        if pending is not None:
            self.root.after_cancel(pending)
        # X11 auto-repeat can deliver release/press pairs. A press queued
        # before idle cancels the apparent release without toggling a layer.
        self.pending_releases[token] = self.root.after_idle(lambda: self.release_host_key(token))
        return "break" if token in self.input.held or token in self.screenshot_held else None

    def release_host_key(self, token):
        self.pending_releases.pop(token, None)
        self.screenshot_held.discard(token)
        self.input.release(token)

    def on_focus_out(self, _event):
        self.root.after_idle(self.check_focus)

    def check_focus(self):
        focus = self.root.focus_get()
        if focus is not None and focus.winfo_toplevel() == self.root:
            return
        for pending in self.pending_releases.values():
            self.root.after_cancel(pending)
        self.pending_releases.clear()
        self.screenshot_held.clear()
        self.input.focus_lost()
        self.hover_hint = None
        self.hover_key = None
        self.status.set(self.frame_details)
        self.refresh_keycaps()

    def send_key(self, key):
        try:
            self.pending_key_at = time.monotonic()
            self.ser.write(bytes((ord("K"), int(key) & 0xFF)))
            return True
        except Exception as exc:
            self.status.set(f"Key send error: {exc}")
            return False

    def mouse_press(self, key):
        self.root.focus_set()
        self.input.press(("mouse", 1), key)
        return "break"

    def invoke_key(self, key):
        # Preserve Button.invoke/accessibility activation. Mouse bindings stop
        # the native class handler, so a physical click still sends only once.
        token = ("invoke", key)
        self.input.press(token, key)
        self.input.release(token)

    def mouse_release(self, _event):
        self.input.release(("mouse", 1))
        return "break"

    def hover(self, entry):
        primary, second, alpha, key = entry
        pieces = [primary]
        if second:
            pieces.append(f"2ND {second}")
        if alpha:
            pieces.append(alpha if key in (CalcKey.YEquals, CalcKey.Window, CalcKey.Zoom, CalcKey.Trace, CalcKey.Graph)
                          else f"ALPHA {alpha}")
        self.hover_hint = "  |  ".join(pieces)
        self.hover_key = key
        self.status.set(self.hover_hint)
        self.refresh_keycaps()

    def leave_key(self, _event):
        self.hover_hint = None
        self.hover_key = None
        self.status.set(self.frame_details)
        self.refresh_keycaps()

    def refresh_keycaps(self):
        for key in self.keycaps:
            self.draw_keycap(key)

    def draw_keycap(self, key):
        button, canvas, entry, arrow = self.keycaps[key]
        width, height = canvas.winfo_width(), canvas.winfo_height()
        if width <= 1 or height <= 1:
            return
        held = self.input.pressed(key)
        latched = key == CalcKey.Second and self.input.second or key == CalcKey.Alpha and self.input.alpha
        palette = key_palette(key, held)
        button.configure(bg=palette["face"], activebackground=palette["face"], relief="sunken" if held else "raised")
        canvas.configure(bg=palette["face"])
        canvas.delete("all")
        primary, second, alpha, _key = entry
        if arrow:
            canvas.create_text(width / 2, height / 2 + int(held), text=primary,
                               font=ARROW_GEOMETRY["font"], fill=palette["text"])
        else:
            canvas.create_text(2, 0, text=compact_label(second), anchor="nw", font=BUTTON_GEOMETRY["font"], fill=palette["second"])
            canvas.create_text(width - 2, 0, text=compact_label(alpha), anchor="ne", font=BUTTON_GEOMETRY["font"],
                               fill="#b9c9dc" if key in (CalcKey.YEquals, CalcKey.Window, CalcKey.Zoom, CalcKey.Trace, CalcKey.Graph)
                               else palette["alpha"])
            canvas.create_text(width / 2, height - 2 + int(held), text=compact_label(primary), anchor="s",
                               font=("Segoe UI", 7, "bold"), fill=palette["text"])
        if held or latched or key == self.hover_key:
            canvas.create_line(2, height - 1, width - 2, height - 1,
                               fill="#90ddff" if held or latched else "#6586a7", width=2)

    def decorate_key(self, button, entry, arrow=False):
        key = entry[3]
        # Place the face inside the existing Button. Placed children do not
        # contribute to its requested size, preserving the original grid.
        canvas = tk.Canvas(button, width=1, height=1, bd=0, highlightthickness=0, takefocus=False)
        canvas.place(x=2, y=2, relwidth=1, width=-4, relheight=1, height=-4)
        self.keycaps[key] = (button, canvas, entry, arrow)
        canvas.bind("<Configure>", lambda _event, selected=key: self.draw_keycap(selected))
        for widget in (button, canvas):
            widget.bind("<ButtonPress-1>", lambda _event, selected=key: self.mouse_press(selected))
            widget.bind("<ButtonRelease-1>", self.mouse_release)
            widget.bind("<Enter>", lambda _event, selected=entry: self.hover(selected))
            widget.bind("<Leave>", self.leave_key)

    def create_keypad_button(self, parent, entry, row, column, **grid_options):
        primary, second, alpha, key = entry
        palette = key_palette(key)
        button = tk.Button(parent, text=keypad_button_text(primary, second, alpha),
                           command=lambda selected=key: self.invoke_key(selected),
                           bg=palette["face"], fg=palette["text"], activebackground=palette["face"],
                           activeforeground=palette["text"], relief="raised", takefocus=False, **BUTTON_GEOMETRY)
        button.grid(row=row, column=column, padx=3, pady=3, sticky="nsew", **grid_options)
        self.decorate_key(button, entry)

    def build_keypad(self):
        keypad = tk.Frame(self.root, bg=KEYPAD_BACKGROUND, padx=8, pady=8)
        keypad.pack(fill="both", expand=True)
        for column in range(5):
            keypad.grid_columnconfigure(column, weight=1, uniform="calculator-key")

        for row_index, row in enumerate(KEYPAD_ROWS):
            for column_index, entry in enumerate(row):
                if entry is not None:
                    self.create_keypad_button(keypad, entry, row_index, column_index)

        arrow_pad = tk.Frame(keypad, bg=KEYPAD_BACKGROUND)
        arrow_pad.grid(row=1, column=2, rowspan=2, columnspan=2, padx=3, pady=3, sticky="nsew")
        for index in range(3):
            arrow_pad.grid_rowconfigure(index, weight=1)
            arrow_pad.grid_columnconfigure(index, weight=1)
        for label, key, row, column in ARROW_KEYS:
            palette = key_palette(key)
            button = tk.Button(arrow_pad, text=label, bg=palette["face"], fg=palette["text"],
                               command=lambda selected=key: self.invoke_key(selected),
                               activebackground=palette["face"], relief="raised", takefocus=False, **ARROW_GEOMETRY)
            button.grid(row=row, column=column, padx=2, pady=1, sticky="nsew")
            self.decorate_key(button, (label, "", "", key), arrow=True)

    def request_keyframe(self):
        self.ser.write(b"R")

    def record_frame_metrics(self, now, wire_bytes):
        self.frame_times.append(now)
        self.wire_samples.append((now, wire_bytes))
        cutoff = now - 1.0
        while self.frame_times and self.frame_times[0] < cutoff:
            self.frame_times.popleft()
        while self.wire_samples and self.wire_samples[0][0] < cutoff:
            self.wire_samples.popleft()

        if len(self.frame_times) >= 2:
            elapsed = self.frame_times[-1] - self.frame_times[0]
            display_fps = (len(self.frame_times) - 1) / elapsed if elapsed > 0 else 0.0
        else:
            display_fps = 0.0
        wire_kib = sum(sample[1] for sample in self.wire_samples) / 1024.0
        return display_fps, wire_kib

    def finish_frame(self, seq, tiles, flags, payload_bytes, render_us, stack_used=0, end_packet_bytes=24):
        now = time.monotonic()
        self.frames += 1
        wire_bytes = self.pending_wire_bytes + end_packet_bytes
        self.pending_wire_bytes = 0
        self.pending_tiles = 0
        self.pending_payload_bytes = 0
        self.pending_sequence = None
        display_fps, wire_kib = self.record_frame_metrics(now, wire_bytes)

        key_latency_ms = None
        if self.pending_key_at is not None:
            latency = now - self.pending_key_at
            if 0.0 <= latency <= 2.0:
                key_latency_ms = latency * 1000.0
            self.pending_key_at = None

        ppm = PPM_HEADER + bytes(self.rgb)
        details = (
            f"Frame {seq}  {display_fps:4.1f} display FPS  {wire_kib:6.1f} KiB/s  "
            f"{tiles} tiles/{payload_bytes / 1024.0:.1f} KiB  render {render_us / 1000.0:.2f} ms  "
            f"stack {stack_used / 1024.0:.1f} KiB"
        )
        if flags & 1:
            details += "  keyframe"
        if key_latency_ms is not None:
            details += f"  key->frame {key_latency_ms:.1f} ms"
        self.root.after(0, self.update_image, ppm, details)

    def read_loop(self):
        while self.running:
            try:
                magic = sync_to_magic(self.ser)
                if magic == FRAME_MAGIC:
                    header = read_exact(self.ser, 8)
                    seq, width, height = struct.unpack("<IHH", header)
                    if width != WIDTH or height != HEIGHT:
                        raise ValueError(f"Unexpected frame size {width}x{height}")
                    payload = read_exact(self.ser, RGB565_BYTES)
                    self.rgb = rgb565_frame_to_rgb(payload)
                    self.pending_wire_bytes = 4 + len(header) + len(payload)
                    self.finish_frame(seq, 1, 1, len(payload), 0, end_packet_bytes=0)
                elif magic == DIRTY_MAGIC:
                    header = read_exact(self.ser, 12)
                    seq, x, y, width, height = struct.unpack("<IHHHH", header)
                    validate_dirty_region(x, y, width, height)
                    if width > 16 or height > 16:
                        raise ValueError(f"Dirty tile exceeds 16x16: {width}x{height}")
                    payload = read_exact(self.ser, width * height * 2)
                    if self.pending_sequence is None:
                        self.pending_sequence = seq
                    elif self.pending_sequence != seq:
                        raise ValueError(f"Dirty sequence changed from {self.pending_sequence} to {seq}")
                    apply_rgb565_region(self.rgb, x, y, width, height, payload)
                    self.pending_wire_bytes += 4 + len(header) + len(payload)
                    self.pending_tiles += 1
                    self.pending_payload_bytes += len(payload)
                elif magic == BATCH_MAGIC:
                    header = read_exact(self.ser, 8)
                    seq, regions, _reserved = struct.unpack("<IHH", header)
                    if self.pending_sequence is None:
                        self.pending_sequence = seq
                    elif self.pending_sequence != seq:
                        raise ValueError(f"Dirty sequence changed from {self.pending_sequence} to {seq}")
                    payload_bytes, region_wire_bytes = read_batch_regions(self.ser, self.rgb, regions)
                    self.pending_wire_bytes += 4 + len(header) + region_wire_bytes
                    self.pending_tiles += regions
                    self.pending_payload_bytes += payload_bytes
                elif magic == END_MAGIC:
                    header = read_exact(self.ser, 20)
                    seq, tiles, flags, payload_bytes, render_us, stack_used = struct.unpack("<IHHIII", header)
                    if self.pending_sequence is None and tiles == 0 and payload_bytes == 0:
                        self.pending_sequence = seq
                    if self.pending_sequence != seq:
                        raise ValueError(f"Frame end sequence {seq} does not match {self.pending_sequence}")
                    if tiles != self.pending_tiles or payload_bytes != self.pending_payload_bytes:
                        raise ValueError(
                            f"Frame {seq} summary mismatch: {tiles}/{payload_bytes} received "
                            f"{self.pending_tiles}/{self.pending_payload_bytes}"
                        )
                    self.finish_frame(seq, tiles, flags, payload_bytes, render_us, stack_used)
            except Exception as exc:
                if self.running:
                    self.pending_wire_bytes = 0
                    self.pending_tiles = 0
                    self.pending_payload_bytes = 0
                    self.pending_sequence = None
                    self.root.after(0, self.status.set, f"Serial/protocol error: {exc}; requesting keyframe")
                    try:
                        self.request_keyframe()
                    except Exception:
                        pass
                    time.sleep(0.25)

    def update_image(self, ppm, details):
        self.photo.configure(data=ppm, format="PPM")
        self.last_ppm = ppm
        self.frame_details = details
        self.status.set(self.hover_hint or details)

    def close(self):
        self.running = False
        for pending in self.pending_releases.values():
            self.root.after_cancel(pending)
        self.pending_releases.clear()
        try:
            self.ser.close()
        finally:
            self.root.destroy()

    def run(self):
        self.root.mainloop()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", default=None)
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--keypad-preview", metavar="PATH.svg", help="Save a headless SVG style preview without connecting")
    args = parser.parse_args()

    if args.self_test:
        run_protocol_self_test()
        run_input_self_test()
        return
    if args.keypad_preview:
        keypad_preview(args.keypad_preview)
        return

    if serial is None:
        print("pyserial is required. Install it with: py -m pip install pyserial")
        raise SystemExit(2)

    port = args.port or find_default_port()
    if not port:
        print("No serial port found. Use --port COMx.")
        for item in list_ports.comports():
            print(f"{item.device}: {item.description}")
        raise SystemExit(2)

    Viewer(port, args.baud).run()


if __name__ == "__main__":
    main()
