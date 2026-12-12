# Calculator bitmap font

The shared LCD renderer and SDL keypad use a 111-character bitmap font drawn
independently at both calculator sizes. All 95 printable ASCII characters
are present, including distinct uppercase and lowercase alphabets. Ordinary
words keep upright `i` and `e`; mathematical constants use separate italic
`𝑖` and `𝑒`, and `pi` displays as `π`.

Large glyphs have consistent two-pixel main strokes in a 10×14 box. Small
glyphs have one-pixel main strokes in a 6×10 box. Existing character advances
remain 12 and 8 pixels. Shared baselines, lowercase heights, open counters
and descenders make words more consistent. Slashed zero and distinct
`1`, `I`, `l` and `i` reduce ambiguity. No external font library is required.

The added symbol repertoire is `π 𝑖 𝑒 · × ÷ ° ≤ ≥ ≠ ± √ ← → ↑ ↓`.
ASCII `*` and `~` now have their ordinary shapes. Expression multiplication
uses the centered dot; the keypad uses × and ÷. Its existing secondary π
legend and i/e legends use the dedicated symbols. All 50 key rectangles,
positions and semantic inputs are preserved. The tether viewer uses the same
Unicode legends in its existing native Tk controls; the board's framebuffer
uses the shared bitmap renderer.

## Expression and cursor behavior

Expression buffers, evaluation and session records remain ASCII. Complete
`pi` tokens display as one glyph at normal and fraction/exponent sizes.
Left/Right cross the whole token and Delete removes both source bytes in one
step. Insertion still needs two free source bytes. Letters inside command
names and help text are not replaced with mathematical symbols.

Lowercase `e` inside a complete scientific literal remains an ordinary numeric
marker: `1e3` is 1000. A later separate constant is still mathematical, as in
`1e2e3`, which means `100 * e * 3`. Uppercase `E` remains a stored variable
except inside a scientific literal. Explicit uppercase expression-function
labels retain their existing convention; ordinary UI text preserves its actual
case. See [variables and scientific notation](variables.md).

## Source and verification

Edit `glyphs.txt`, then regenerate the checked-in C++ table:

```sh
python3 tools/generate_glyph_tables.py glyphs.txt
python3 tools/generate_glyph_tables.py glyphs.txt --check
```

The generator checks both sizes, required coverage, duplicate labels, Unicode
scalars and pixel dimensions. `--check` detects stale tables without writing.
The renderer decodes UTF-8 at the drawing boundary and measures character
cells rather than bytes. Unsupported characters and malformed bytes use a
visible question-mark fallback. Glyph lookup uses a sorted fixed table;
decoding, lookup and rendering allocate no runtime storage.

The ARM glyph table occupies 4,884 bytes of read-only storage, up 2,764 bytes
from the old 53-character table. Whole-firmware measurements are recorded in
[hardware-port.md](hardware-port.md).

Independent tests cover all characters at both sizes, case and symbol
distinctions, truncated/malformed UTF-8 at allocation boundaries, clipping and
framebuffer canaries, scientific notation, π layout/navigation/deletion,
four editors, exact capacity and session restart. Generator rejection and
staleness checks are part of CTest. The visual verifier adds complete font,
nested-constant and history specimens; the SDL workflow includes symbol entry
and evaluation. Native and magnified font sheets and generated calculator
screens are inspected separately from numerical test results.

The October 1 font checkpoint passes all 50 CTest suites in Release double,
sanitized double and sanitized float builds. Independent renderer checks pass
21,679 assertions in each precision; the separate UI review passes 1,268
behavioral checks in each precision plus screenshot checks. All 19 generator
tests and 92 keypad-label fit checks pass. Four clean RP2350 builds succeed;
the default adds 3,480 flash bytes with unchanged static RAM. This is host and
cross-build evidence, not physical LCD/keypad or native Tk validation.
