#!/usr/bin/env python3
"""Independent adversarial tests for the checked-in bitmap font generator.

All mutations use temporary files under ignored out/font-audit. No generated
production table is changed. Can run directly with the standard Python library.
"""
from __future__ import annotations

import importlib.util
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "tools" / "generate_glyph_tables.py"
spec = importlib.util.spec_from_file_location("font_generator_under_test", SCRIPT)
assert spec and spec.loader
GEN = importlib.util.module_from_spec(spec)
spec.loader.exec_module(GEN)
SYMBOLS = "π𝑖𝑒·×÷°≤≥≠±√←→↑↓"
EXPECTED = {chr(i) for i in range(32, 127)} | set(SYMBOLS)


def block(label: str, size: str = "large", *, width: int | None = None,
          height: int | None = None, rows: list[str] | None = None) -> str:
    w, h = (10, 14) if size.lower() == "large" else (6, 10)
    if width is not None:
        w = width
    if height is not None:
        h = height
    if rows is None:
        rows = ["#" + "." * (w - 1)] + ["." * w] * (h - 1)
    return f"[{label} {size} {w}x{h}]\n" + "\n".join(rows) + "\n"


class FontGeneratorReview(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        output = ROOT / "out" / "font-audit"
        output.mkdir(parents=True, exist_ok=True)
        cls.temp = tempfile.TemporaryDirectory(prefix="generator-", dir=output)
        cls.directory = Path(cls.temp.name)
        cls.source = (ROOT / "glyphs.txt").read_text(encoding="utf-8")

    @classmethod
    def tearDownClass(cls) -> None:
        cls.temp.cleanup()

    def parse(self, text: str):
        path = self.directory / "input.txt"
        path.write_text(text, encoding="utf-8")
        return GEN.parse_glyphs(path)

    def invalid(self, text: str, fragment: str | None = None) -> None:
        with self.assertRaises(SystemExit) as error:
            self.parse(text)
        if fragment:
            self.assertIn(fragment, str(error.exception))

    def run_cli(self, source: Path, renderer: Path, check: bool = False):
        args = [sys.executable, str(SCRIPT), str(source), "--renderer", str(renderer)]
        if check:
            args.append("--check")
        return subprocess.run(args, cwd=ROOT, text=True, capture_output=True, check=False)

    def test_current_font_covers_exact_repertoire_and_two_sizes(self):
        glyphs = self.parse(self.source)
        self.assertEqual(set(glyphs), EXPECTED)
        self.assertEqual(len(glyphs), 111)
        GEN.validate_coverage(glyphs, ROOT / "glyphs.txt")
        for ch, sizes in glyphs.items():
            with self.subTest(character=ch):
                self.assertEqual(set(sizes), {"large", "small"})
                for size, width, height in (("large", 10, 14), ("small", 6, 10)):
                    rows = sizes[size]
                    self.assertEqual(len(rows), height)
                    self.assertTrue(all(len(row) == width for row in rows))
                    self.assertTrue(all(set(row) <= {".", "#"} for row in rows))
                    self.assertEqual(any("#" in row for row in rows), ch != " ")

    def test_actual_letter_and_symbol_designs_stay_distinct(self):
        glyphs = self.parse(self.source)
        for size in ("small", "large"):
            for upper in "ABCDEFGHIJKLMNOPQRSTUVWXYZ":
                with self.subTest(size=size, upper=upper):
                    self.assertNotEqual(glyphs[upper][size], glyphs[upper.lower()][size])
            for a, b in (("i", "𝑖"), ("e", "𝑒"), ("I", "𝑖"), ("E", "𝑒"),
                         ("p", "π"), ("0", "O"), ("1", "l"), ("1", "I"), ("~", "π")):
                with self.subTest(size=size, a=a, b=b):
                    self.assertNotEqual(glyphs[a][size], glyphs[b][size])

    def test_named_and_unicode_labels(self):
        examples = (("space", " "), ("apostrophe", "'"), ("quote", '"'),
                    ("backslash", "\\"), ("lbracket", "["), ("rbracket", "]"),
                    ("pi", "π"), ("math_i", "𝑖"), ("math_e", "𝑒"),
                    ("U+03C0", "π"), ("u+0001d456", "𝑖"), ("π", "π"))
        for label, expected in examples:
            with self.subTest(label=label):
                glyphs = self.parse(block(label, "LaRgE") + block(label, "sMaLl"))
                self.assertEqual(set(glyphs), {expected})

    def test_invalid_unicode_labels(self):
        for label in ("U+110000", "U+FFFFFFFF", "U+D800", "U+DFFF", "U+0000", "U+001F", "U+007F"):
            with self.subTest(label=label):
                self.invalid(block(label) + block(label, "small"))
        for label in ("ab", "unknown_name", "U+XYZW", "U+030", "U+123456789"):
            with self.subTest(label=label):
                self.invalid(block(label) + block(label, "small"))

    def test_duplicate_blocks_and_alias_collisions(self):
        self.invalid(block("A") + block("A"), "duplicate")
        self.invalid(block("pi") + block("U+03C0"), "duplicate")
        self.invalid(block("math_i", "small") + block("𝑖", "small"), "duplicate")
        self.invalid(block("A", "SMALL") + block("A", "small"), "duplicate")

    def test_missing_size(self):
        self.invalid(block("A"), "missing small")
        self.invalid(block("A", "small"), "missing large")

    def test_dimensions_are_fixed(self):
        for size, width, height in (("large", 11, 14), ("large", 10, 15),
                                    ("small", 7, 10), ("small", 6, 9), ("small", 0, 10)):
            with self.subTest(size=size, width=width, height=height):
                self.invalid(block("A", size, width=width, height=height), "must be")

    def test_row_count_width_and_character_validation(self):
        for count in (0, 13, 15):
            self.invalid(block("A", rows=[".........."] * count), "rows")
        for width in (9, 11):
            self.invalid(block("A", rows=["." * width] * 14), "width")
        for row in ("....x.....", "....0.....", "....# ....", "....π....."):
            self.invalid(block("A", rows=[row] + [".........."] * 13))

    def test_rows_before_headers_and_bad_headers(self):
        self.invalid("..........\n" + block("A"), "before")
        for header in ("[A medium 10x14]", "[A large 10X14]", "[A 10x14]", "[A large -1x14]"):
            with self.subTest(header=header):
                self.invalid(header + "\n..........\n")

    def test_comments_and_blank_lines_do_not_become_pixels(self):
        text = "; intro\n\n" + block("A") + "; paired size\n\n" + block("A", "small")
        self.assertEqual(self.parse(text), self.parse(block("A") + block("A", "small")))

    def test_missing_coverage_is_rejected(self):
        glyphs = self.parse(self.source)
        for missing in (" ", "?", "i", "z", "π", "𝑖", "𝑒"):
            reduced = dict(glyphs)
            del reduced[missing]
            with self.subTest(missing=missing), self.assertRaises(SystemExit) as error:
                GEN.validate_coverage(reduced, self.directory / "missing.txt")
            self.assertIn("missing required", str(error.exception))

    def test_blank_visibility_policy(self):
        glyphs = self.parse(self.source)
        for ch, size in (("A", "large"), ("z", "small"), ("𝑖", "small"), (" ", "large")):
            modified = {key: dict(sizes) for key, sizes in glyphs.items()}
            width, height = (10, 14) if size == "large" else (6, 10)
            modified[ch][size] = [("#" if ch == " " else ".") * width] * height
            with self.subTest(character=ch, size=size), self.assertRaises(SystemExit):
                GEN.validate_coverage(modified, self.directory / "blank.txt")

    def test_pixel_packing_direction_and_bit_boundaries(self):
        self.assertEqual(GEN.pack_rows(["#.........", ".........#", "##########", ".........."]), [512, 1, 1023, 0])
        self.assertEqual(GEN.pack_rows(["#.....", ".....#", "######", "......"]), [32, 1, 63, 0])

    def test_generated_table_sorting_and_literal_escaping(self):
        glyphs = self.parse(self.source)
        table = GEN.render_table(glyphs)
        self.assertEqual(table.count("    {"), 111)
        self.assertIn("U'\\u03c0'", table)
        self.assertIn("U'\\U0001d456'", table)
        self.assertIn("U'\\U0001d452'", table)
        self.assertEqual(GEN.char_literal("'"), "'\\''")
        self.assertEqual(GEN.char_literal("\\"), "'\\\\'")
        positions = [table.index("    {" + GEN.char_literal(ch) + ",") for ch in sorted(EXPECTED)]
        self.assertEqual(positions, sorted(positions))
        self.assertEqual(len(set(positions)), 111)

    def test_check_succeeds_for_current_checked_in_table_without_writing(self):
        renderer = ROOT / "src" / "core" / "renderer.cpp"
        before = renderer.read_bytes()
        result = self.run_cli(ROOT / "glyphs.txt", renderer, check=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual(renderer.read_bytes(), before)

    def test_generated_update_preserves_surrounding_source(self):
        renderer = self.directory / "renderer.cpp"
        renderer.write_text("// sentinel before\nconstexpr Glyph kGlyphs[] = {\n};\n// sentinel after\n", encoding="utf-8")
        result = self.run_cli(ROOT / "glyphs.txt", renderer)
        self.assertEqual(result.returncode, 0, result.stderr)
        generated = renderer.read_text(encoding="utf-8")
        self.assertTrue(generated.startswith("// sentinel before\n"))
        self.assertTrue(generated.endswith("\n// sentinel after\n"))
        self.assertEqual(self.run_cli(ROOT / "glyphs.txt", renderer, check=True).returncode, 0)
        before = renderer.read_bytes()
        self.assertEqual(self.run_cli(ROOT / "glyphs.txt", renderer).returncode, 0)
        self.assertEqual(renderer.read_bytes(), before)

    def test_stale_check_fails_without_mutation(self):
        renderer = self.directory / "stale.cpp"
        renderer.write_text("constexpr Glyph kGlyphs[] = {\n};\n", encoding="utf-8")
        before = renderer.read_bytes()
        result = self.run_cli(ROOT / "glyphs.txt", renderer, check=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("stale", result.stderr)
        self.assertEqual(renderer.read_bytes(), before)

    def test_zero_or_multiple_tables_fail_without_mutation(self):
        for count in (0, 2):
            renderer = self.directory / f"tables-{count}.cpp"
            renderer.write_text("// untouched\n" + "constexpr Glyph kGlyphs[] = {\n};\n" * count, encoding="utf-8")
            before = renderer.read_bytes()
            result = self.run_cli(ROOT / "glyphs.txt", renderer)
            self.assertNotEqual(result.returncode, 0)
            self.assertIn("exactly one", result.stderr)
            self.assertEqual(renderer.read_bytes(), before)

    def test_invalid_source_fails_before_touching_renderer(self):
        renderer = self.directory / "protected.cpp"
        renderer.write_text("constexpr Glyph kGlyphs[] = {\n};\n", encoding="utf-8")
        malformed = self.directory / "malformed.txt"
        malformed.write_text(block("A"), encoding="utf-8")
        before = renderer.read_bytes()
        result = self.run_cli(malformed, renderer)
        self.assertNotEqual(result.returncode, 0)
        self.assertEqual(renderer.read_bytes(), before)


if __name__ == "__main__":
    unittest.main(verbosity=2)
