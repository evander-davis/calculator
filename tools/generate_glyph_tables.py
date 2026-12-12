#!/usr/bin/env python3
"""Generate packed C++ glyph tables from a text pixel-art source.

Expected block format:

    [A large 10x14]
    ..#####...
    ...

    [A small 6x10]
    .####.
    ...

Rows use '#' for enabled pixels and '.' for disabled pixels. Lines beginning
with ';' are comments. Labels may be one Unicode scalar, a U+ code point, or
a named symbol; size names are case-insensitive. The complete font contains
printable ASCII and the mathematical symbols listed in REQUIRED_SYMBOLS.
The generated char32_t table replaces constexpr Glyph kGlyphs[] in the chosen
renderer. Use --check to verify it without writing any files.
"""

from __future__ import annotations

import argparse
import re
from pathlib import Path


BLOCK_RE = re.compile(r"^\[(\S+)\s+(large|small)\s+(\d+)x(\d+)\]$", re.IGNORECASE)
TABLE_RE = re.compile(r"constexpr Glyph kGlyphs\[\] = \{.*?\n\};", re.DOTALL)
CODE_POINT_RE = re.compile(r"U\+([0-9a-f]{4,8})", re.IGNORECASE)
REQUIRED_SYMBOLS = "\u03c0\U0001d456\U0001d452\u00b7\u00d7\u00f7\u00b0\u2264\u2265\u2260\u00b1\u221a\u2190\u2192\u2191\u2193"


def decode_label(label: str) -> str:
    names = {
        "space": " ",
        "apostrophe": "'",
        "quote": '"',
        "backslash": "\\",
        "lbracket": "[",
        "rbracket": "]",
        "pi": "\u03c0",
        "math_i": "\U0001d456",
        "math_e": "\U0001d452",
    }
    code_point = CODE_POINT_RE.fullmatch(label)
    if code_point:
        value = int(code_point.group(1), 16)
        if value > 0x10FFFF or 0xD800 <= value <= 0xDFFF:
            raise SystemExit(f"invalid Unicode scalar: {label}")
        return chr(value)
    return names.get(label.lower(), label)


def parse_glyphs(path: Path) -> dict[str, dict[str, list[str]]]:
    glyphs: dict[str, dict[str, list[str]]] = {}
    current: tuple[str, str, int, int] | None = None
    rows: list[str] = []

    def flush() -> None:
        nonlocal current, rows
        if current is None:
            return
        ch, size_name, width, height = current
        if len(rows) != height:
            raise SystemExit(f"{path}: [{ch} {size_name}] has {len(rows)} rows, expected {height}")
        for idx, row in enumerate(rows, start=1):
            if len(row) != width:
                raise SystemExit(f"{path}: [{ch} {size_name}] row {idx} has width {len(row)}, expected {width}")
            invalid = set(row) - {".", "#"}
            if invalid:
                raise SystemExit(f"{path}: [{ch} {size_name}] row {idx} has invalid characters: {sorted(invalid)}")
        sizes = glyphs.setdefault(ch, {})
        if size_name in sizes:
            raise SystemExit(f"{path}: duplicate [{ch} {size_name}] block")
        sizes[size_name] = rows
        current = None
        rows = []

    for line_no, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), start=1):
        line = raw.strip()
        if not line or line.startswith(";"):
            continue
        match = BLOCK_RE.match(line)
        if match:
            flush()
            ch = decode_label(match.group(1))
            if len(ch) != 1:
                raise SystemExit(f"{path}:{line_no}: glyph label must resolve to one character: {match.group(1)}")
            if ord(ch) < 0x20 or ord(ch) == 0x7F or 0xD800 <= ord(ch) <= 0xDFFF:
                raise SystemExit(f"{path}:{line_no}: glyph label must be a printable Unicode scalar")
            size_name = match.group(2).lower()
            width = int(match.group(3))
            height = int(match.group(4))
            if size_name == "large" and (width, height) != (10, 14):
                raise SystemExit(f"{path}:{line_no}: large glyph must be 10x14")
            if size_name == "small" and (width, height) != (6, 10):
                raise SystemExit(f"{path}:{line_no}: small glyph must be 6x10")
            current = (ch, size_name, width, height)
            continue
        if current is None:
            raise SystemExit(f"{path}:{line_no}: pixel row appears before any block header")
        rows.append(line)

    flush()

    for ch, sizes in glyphs.items():
        missing = {"large", "small"} - set(sizes)
        if missing:
            raise SystemExit(f"{path}: glyph {ch!r} missing {', '.join(sorted(missing))} block")
    return glyphs


def validate_coverage(glyphs: dict[str, dict[str, list[str]]], path: Path) -> None:
    required = {chr(value) for value in range(0x20, 0x7F)} | set(REQUIRED_SYMBOLS)
    missing = sorted(required - glyphs.keys())
    if missing:
        labels = ", ".join(f"U+{ord(ch):04X}" for ch in missing)
        raise SystemExit(f"{path}: missing required glyphs: {labels}")
    for ch, sizes in glyphs.items():
        for size_name, rows in sizes.items():
            has_ink = any("#" in row for row in rows)
            if has_ink == (ch == " "):
                expectation = "blank" if ch == " " else "visible"
                raise SystemExit(f"{path}: [{ch} {size_name}] must be {expectation}")


def pack_rows(rows: list[str]) -> list[int]:
    width = len(rows[0])
    packed: list[int] = []
    for row in rows:
        value = 0
        for col, pixel in enumerate(row):
            if pixel == "#":
                value |= 1 << (width - 1 - col)
        packed.append(value)
    return packed


def char_literal(ch: str) -> str:
    if ord(ch) > 0x7E:
        escape = f"\\u{ord(ch):04x}" if ord(ch) <= 0xFFFF else f"\\U{ord(ch):08x}"
        return f"U'{escape}'"
    if ch == "'":
        return "'\\''"
    if ch == "\\":
        return "'\\\\'"
    return repr(ch)


def render_table(glyphs: dict[str, dict[str, list[str]]]) -> str:
    lines = ["constexpr Glyph kGlyphs[] = {"]
    for ch in sorted(glyphs):
        large = ", ".join(f"0x{value:03x}" for value in pack_rows(glyphs[ch]["large"]))
        small = ", ".join(f"0x{value:02x}" for value in pack_rows(glyphs[ch]["small"]))
        lines.append(f"    {{{char_literal(ch)}, {{{large}}}, {{{small}}}}},")
    lines.append("};")
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("glyphs", type=Path, help="Input glyph text file")
    parser.add_argument("--renderer", type=Path, default=Path("src/core/renderer.cpp"))
    parser.add_argument("--check", action="store_true", help="Fail if the renderer table is stale; do not write")
    args = parser.parse_args()

    glyphs = parse_glyphs(args.glyphs)
    validate_coverage(glyphs, args.glyphs)
    table = render_table(glyphs)
    renderer = args.renderer.read_text(encoding="utf-8")
    if len(TABLE_RE.findall(renderer)) != 1:
        raise SystemExit(f"{args.renderer}: could not find exactly one kGlyphs table")
    # A callable replacement keeps C++ backslash/universal-character escapes
    # literal instead of having the regex engine interpret them a second time.
    updated = TABLE_RE.sub(lambda _: table, renderer, count=1)
    if args.check:
        if updated != renderer:
            raise SystemExit(f"{args.renderer}: glyph table is stale; regenerate from {args.glyphs}")
        print(f"Verified {len(glyphs)} glyphs in {args.renderer}")
        return 0
    args.renderer.write_text(updated, encoding="utf-8")
    print(f"Generated {len(glyphs)} glyphs into {args.renderer}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
