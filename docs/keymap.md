# Emulator and Tether Key Maps

Both desktop interfaces send semantic `calc::Key` values into the portable
calculator core. The SDL emulator keeps the same 50 physical keys in the same
positions. `2ND` and `ALPHA` are one-shot layers: select the layer, then a key.
The LCD remains exactly 320 × 240 pixels at every desktop window size.
Catalog automatically uses the alpha letters while its search is open.
The shared [bitmap font](font.md) supplies both LCD and SDL keypad text.
The π, 𝑖, 𝑒, × and ÷ legends use dedicated symbols; all existing key positions
and input routes stay the same. Tether buttons use the same Unicode legends
with their existing native Tk font.

## SDL emulator

Run the built `calc_emulator` executable. Resize its window to enlarge the
calculator; the display and clickable hit targets scale together. The keypad
uses light numeric keys, blue operators, a blue Enter key, amber `2ND` labels,
and green `ALPHA` labels. Hover over a key to read its full legends in the
footer. Some TI-style legends remain placeholders for core features that are
not implemented yet; a legend alone is not a claim of feature support.

### Typing and navigation

| Host input | Calculator action |
| --- | --- |
| `0`–`9`, `.`, `,`, `+`, `-`, `*`, `/`, `^`, `(`, `)`, `=` | Expression input |
| `A`–`Z`, in either case | Variables `A`–`Z` |
| Numeric keypad digits, decimal, operators, Enter | Same as main keyboard |
| `Enter` | Evaluate or accept |
| `Backspace` | Delete before the cursor |
| `Delete` | Delete at the cursor |
| `Esc` | Clear |
| Arrow keys | Cursor movement, graph navigation, or menu selection |
| `Home` or `F6` | Home screen |
| `Tab` or `Ctrl+Space` | Toggle `2ND` for the next calculator key |
| Backquote (`` ` ``) or `Alt+Space` | Toggle `ALPHA` for the next calculator key |
| `_` (US keyboard: `Shift+-`) | Unary negative `(-)` |

Live printable input follows the operating system's keyboard layout, including
shifted symbols. Letters no longer collide with single-letter navigation and
function shortcuts. Editing and arrow keys repeat when held; `Enter`, `2ND`,
and `ALPHA` do not. On macOS, use `Option` for `Alt`; system shortcuts may need
an alternative such as the clickable key. Some keyboards require `Fn` with
function keys.

### Screen shortcuts

`F1`–`F5` match the five keys across the top of the displayed keypad.

| Shortcut | Action |
| --- | --- |
| `F1` | Y= |
| `F2` | Window |
| `F3` | Zoom |
| `F4` | Trace |
| `F5` | Graph |
| `F6` | Home |
| `F7` | Mode/settings |
| `F8` | Math menu |
| `F9` | Vars |
| `F10` | Stat |
| `F11` | Table |
| `F12` | Save the full window to `emulator_screenshot.ppm` |
| `Shift+F12` | Save the LCD to `lcd_screenshot.ppm` |

### Function shortcuts

| Shortcut | Action | With Shift |
| --- | --- | --- |
| `Alt+S`, `Alt+C`, `Alt+T` | sin, cos, tan | Inverse trig |
| `Alt+L` | log | `10^x` |
| `Alt+N` | ln | `e^x` |
| `Alt+R` | Square root | Nth root |
| `Alt+Q` | Square | — |
| `Alt+F` | Fraction template | — |
| `Alt+D` | Fraction/decimal conversion | — |
| `Alt+P`, `Alt+E`, `Alt+I` | pi, e, imaginary i | — |
| `Alt+A` | Ans | — |
| `Alt+O` | Store `->` | — |
| `Alt+B`, `Alt+J` | Apps, Program keys | — |

All calculator keys are also clickable. For example, `Tab`, then click `SIN`
for inverse sine; backquote, then click `MATH` for variable `A`.
Alpha+Sin enters variable `E`; `2ND`+Divide or `Alt+E` enters Euler's constant
`e`. The two have distinct mathematical glyphs. Use explicit multiplication
around `E` or `e` when a neighboring number could form scientific notation;
see [variables and scientific notation](variables.md).

`2ND` then `0` (`Tab`, then `0`) opens the [Catalog](catalog.md). Type letters
to filter command names; the physical alpha legends work without ALPHA.
Use `2ND` before digits, except `2ND 0` which resets the search. Up/Down wrap
through matches, Left/Right move nine entries, Enter pastes, Delete erases a
query character, and Clear returns without changing the editor. Search is
case-insensitive and limited to 16 characters. For example, `NORMAL` finds
the normal PDF and CDF templates. Search `SINH`, `COSH`, or `TANH` for the
real [hyperbolic functions](hyperbolic.md) and their inverses; the inverse
sorts first, with the forward function one Down press away.

`2ND` then `VARS` (`Tab`, then `F9`) opens the DISTR menu. Left/Right switch
Continuous and Discrete tabs; Up/Down show each function's signature and help.
Enter or the displayed digit inserts its argument template, and Clear returns.
See [probability distributions](distributions.md) for the 17 scalar commands
and their current limits.

`2ND` then `MATH` (`Tab`, then `F8`) opens TEST and LOGIC. These tabs insert
comparisons and Boolean operators into the current expression. Equality is
`==`; a single `=` remains assignment. `MATH`, `B:piecewise(` supplies a
conditional template with value/test pairs. See [piecewise expressions and
tests](piecewise.md) for lazy branch selection, operator rules and limits.

`MATH`, `9:fnInt(` inserts expression, variable, lower-bound and upper-bound
slots. An optional fifth argument sets tolerance; selection help shows the
signature and default. See [numerical integration](calculus.md) for examples,
integrand rules, accuracy estimates and bounded-work errors.

`MATH`, `8:nDeriv(` inserts expression, variable and point slots. With three
arguments the derivative is refined automatically; an optional fourth argument
requests a fixed sampling step. Selection help shows the signature. See
[numerical derivatives](derivatives.md) for the distinction and error behavior.

`MATH`, `6:fMin(` and `7:fMax(` insert expression, variable, lower-bound and
upper-bound slots. An optional fifth argument controls the search tolerance.
The result is the variable's value at the extremum. See [local extrema](extrema.md)
for examples and the limits of a sampled search.

### Reproducible screenshots and usage scripts

These commands run without creating a desktop window. Automated runs use a
manual clock and fresh in-memory settings. An explicit `--state-dir PATH`
opts a script into loading and saving that profile; otherwise they do not
read or overwrite the interactive user's saved settings. `--no-state` also
disables persistence during interactive use. Parent directories for screenshot
output files must already exist. See [persistence](persistence.md).

```sh
calc_emulator --self-test
calc_emulator --screenshot out/emulator.ppm
calc_emulator --lcd-screenshot out/lcd.ppm
calc_emulator --script out/usage.txt --screenshot out/usage.ppm
```

`--self-test` checks the immutable 50-key layout, input mappings, real SDL text
and key-release event handling, layer toggles, and representative usage flows.
`--help` lists command-line options.

A script has one command per line; blank lines and lines beginning with `#`
are ignored. A failed command or assertion produces a nonzero exit status.
Paths containing spaces can be written directly, without quotes.

```text
# Type through semantic input, inspect it, then evaluate.
text 12+3
expect expression 12+3
key Enter
expect expression
host F1
expect screen YEquals
key Clear X Square
host F5
expect screen Graph
screenshot out/graph.ppm
key Home Clear
host KP7
host Shift+=
host KP8
expect expression 7+8
# The original physical 2ND rectangle is x=20,y=313,w=58,h=28.
click 49 327
expect layer second
key Square
expect layer none
```

| Script command | Meaning |
| --- | --- |
| `key Name [Name ...]` | Tap semantic enum names such as `Second`, `Sin`, `Stat`, `LetterC`, `Digit7` |
| `text expression` | Type supported ASCII expression characters; spaces are ignored |
| `host Shift+8` | Tap a host binding using a US-layout fallback (`KP0`–`KP9` name numpad digits) |
| `click x y` | Tap a keypad hit target in the original logical coordinates |
| `down Name`, `up` | Hold/release a semantic key for pressed-state screenshots |
| `tick milliseconds` | Advance the manual clock by 0–60000 ms and tick the core |
| `screenshot path`, `lcd path` | Save the complete emulator or only the LCD as PPM |
| `expect expression text` | Assert the exact home expression; omit text to assert empty |
| `expect screen Name` | Assert `Home`, `YEquals`, `Graph`, `Window`, `Settings`, `About`, `Table`, `MathMenu`, `Solver`, or `Statistics` |
| `expect layer second/alpha/none` | Assert the keypad's selected one-shot layer |

## RP2350 tether viewer

Run `py tools/tether_viewer.py`. The viewer auto-detects the RP2350 when
possible; use `--port COMx` to override it. Its keypad is rendered on the laptop
and is not part of the RP2350 framebuffer.

The tether now shares the emulator's variable typing, `F1`–`F11` screen
shortcuts, `Alt` functions, `Tab`/`Ctrl+Space` second layer and
backquote/`Alt+Space` alpha layer. Printable input follows Tk's keyboard-layout
events. Held one-shot layers do not repeatedly toggle, and focus loss releases
held inputs. The original 50 Tk key placements and geometry options remain.
Its light digits, blue operators and colored legends match the emulator's
hierarchy.

On macOS, Option shortcuts work only when Tk reports the unmodified letter
keysym; translated Option characters are not guessed. Use the clickable
keypad for these functions when needed. Tk 8.6.18 and newer use normalized
physical key identities for modifier changes and treat synthetic text as
taps. Native keyboard behavior on older Tk versions remains unverified;
their keycodes are left unchanged. Ordinary text still follows `event.char`
and the selected keyboard layout.

Both `F12` and `Shift+F12` in the tether save the LCD to `lcd_screenshot.ppm`;
the tether does not capture the full window. `--keypad-preview PATH.svg`
generates a headless style preview, not a pixel-exact native Tk screenshot.
`--self-test` checks protocol and input behavior without a board.

Its status line reports display rate, USB throughput, dirty-tile payload,
on-device render time, key-to-frame latency, and core-1 stack high-water use.
