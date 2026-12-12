# RP2350 Calculator

Portable C++17 calculator core plus a desktop emulator and RP2350 tether build
for a TI-84 Plus CE-style scientific and graphing calculator.

Development is ongoing toward TI-84 Evo feature coverage. The
[capability audit](docs/CAPABILITY_AUDIT.md) distinguishes working features,
partial workflows, and missing capabilities; this is not a claim of full
feature parity. [Download the current development build](artifacts/development/2026-10-01/calculator-builds.zip)
for the macOS emulator and RP2350 firmware, or build from source. The
[artifact notes](artifacts/README.md) give verification details and identify
the historical Windows and hardware-tested firmware packages.

The portable core renders a fixed 320x240 RGB565 LCD framebuffer and receives
semantic calculator key events. It contains no SDL, Pico SDK, USB, battery,
filesystem, or TFT-driver dependencies. Hardware ports should implement the
small platform boundary in `include/calc/calculator.hpp`.

## Repository Layout

```text
include/calc/              Public portable calculator API and platform boundary
src/core/                  Hardware-independent calculator runtime
src/emulator/              SDL2 desktop emulator
firmware/                  RP2350 USB-tether firmware target
tests/                     Host-side core and rendering tests
tools/                     Glyph generation, UF2 conversion, serial viewer
docs/                      Architecture, keymap, and hardware-port notes
artifacts/emulator/        Historical verified Windows emulator
artifacts/firmware/        Historical hardware-tested RP2350 tether firmware
hardware/                  KiCad schematic/PCB source and hardware references
glyphs.txt                 Editable bitmap glyph source
calculator_keys.xlsx       Physical keypad layout reference
```

Core responsibilities include expression editing, `Ans`, variables, evaluator
state, math-print layout, cursor/navigation behavior, graph state, menus,
history, and primitive framebuffer rendering.

Platform responsibilities are intentionally thin:

- SDL2 emulator: host window, clickable keypad, host keyboard mapping, scaled
  framebuffer display.
- RP2350 tether firmware: USB serial frame streaming and key packet handling.
- Future hardware firmware: TFT, keyboard matrix, storage, USB-C, charging, and
  battery-specific code behind the same platform boundary.

## Build: SDL Emulator and Tests

Run commands from the project root:

```powershell
cd C:\Documents\calculator
```

On Windows, this one-line command is safe to paste into regular PowerShell. It
uses the Visual Studio build environment and vcpkg SDL2 toolchain:

```powershell
cmd /c '"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x64 && cmake -S . -B out\emulator-build -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=C:\tmp\vcpkg\scripts\buildsystems\vcpkg.cmake -DVCPKG_TARGET_TRIPLET=x64-windows -DCALC_BUILD_EMULATOR=ON && cmake --build out\emulator-build && ctest --test-dir out\emulator-build --output-on-failure'
```

Generic CMake commands also work when the shell already has a configured C++
compiler, build tool, Windows resource compiler, and SDL2 discovery path:

```powershell
cmake -S . -B out/core-build
cmake --build out/core-build
ctest --test-dir out/core-build --output-on-failure
```

If SDL2 is installed, CMake builds `calc_emulator`. If SDL2 is not found, the
core library and tests still build.

On macOS with Homebrew:

```sh
brew install cmake ninja sdl2
cmake -S . -B out/host -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/opt/homebrew
cmake --build out/host
ctest --test-dir out/host --output-on-failure
./out/host/calc_emulator
```

The emulator retains all 50 original key rectangles. It supports resizable
windows, mouse input, full A–Z variable typing, numeric keypad input, and
layout-aware shifted symbols. F1–F5 match the top row, F6 returns home, Tab
selects 2ND, and backquote selects ALPHA. See [the keymap](docs/keymap.md) for
scientific shortcuts and deterministic screenshot/interaction scripts.

`2ND` then `VARS` opens [DISTR](docs/distributions.md), with 17 scalar
probability commands, argument templates, and help. `2ND` then `MATH` opens
comparison and Boolean tests for [piecewise expressions](docs/piecewise.md).
`2ND` then `0` opens the [searchable Catalog](docs/catalog.md), with 75 current
commands and constants, argument help, and insertion into the active editor.
It includes the six real [hyperbolic functions](docs/hyperbolic.md), whose
results are independent of RAD/DEG mode.
`MATH`, `9:fnInt(` provides [adaptive numerical integration](docs/calculus.md)
with an optional tolerance and bounded work.
`MATH`, `8:nDeriv(` provides [numerical derivatives](docs/derivatives.md),
with automatic refinement or an optional fixed sampling step.
`MATH`, `6:fMin(` and `7:fMax(` find [local extremum locations](docs/extrema.md),
with an optional tolerance and finite-bound checks.
Stored variables include uppercase `E`; lowercase `e` remains Euler's number.
See [variables and scientific notation](docs/variables.md) for the distinction
in expressions, numerical commands and saved work.
The [bitmap font](docs/font.md) has consistent strokes, full uppercase and
lowercase, and dedicated mathematical symbols. The LCD and SDL keypad share
it; π, 𝑖 and 𝑒 remain distinct from letters in words.
`STAT` opens the six-list
editor, one-variable summaries, and linear regression. Pending work and
calculator state are saved automatically by the desktop emulator; see
[session persistence](docs/persistence.md).

Launch the desktop emulator:

```powershell
.\artifacts\emulator\calc_emulator.exe
```

To compare a firmware-style `float` numeric build, configure with:

```powershell
-DCALC_USE_FLOAT=ON
```

## Build: RP2350 Tether Firmware

The current RP2350 target is a USB-tether test firmware for the Seeed XIAO
RP2350. Core 0 owns USB transport and host key reception. Core 1 runs the
portable calculator and renders changed or cursor-blinking screens at up to
60 Hz. New builds default to `double`. Scientific functions use compiler math;
guarded coprocessor arithmetic accelerates normal values while software
fallbacks preserve tiny values and special cases. See the
[firmware math notes](docs/firmware-math.md) for the tested dispatch rules and
the all-software reference option. `CALC_USE_FLOAT=ON` remains available for
comparison.
The calculator has an explicit 16 KiB stack in main SRAM. Stack canaries report
its high-water use; the earlier July workload reached about 7.2 KiB, but the
expanded implementation requires fresh on-device stack/latency measurements. The
transport hashes 16x16 RGB565 tiles, sends only changed tiles, and batches up to
about 8 KiB of dirty regions per USB write. A full dirty-tile keyframe is sent
when the viewer connects or requests recovery. Tile hashes replace a second
full framebuffer, saving about 149 KiB of RAM, while on-demand rendering avoids
re-evaluating static graphs. Graph expressions compile once into fixed RPN,
common real-valued expressions use a scalar evaluator, and adaptive sampling
plus cached curve samples reduce smooth-curve work and trace redraws. This keeps
key handling responsive while large screen updates are in flight and allows
small cursor/menu changes to update much faster than full-frame USB streaming.
A mailbox and framebuffer lease keep every transmitted frame internally
consistent while input continues on the calculator core. Semaphore wakeups
replace the application's 1 ms polling loops. New configurations default to
`MinSizeRel` and LTO on portable core sources; SDK linker wrappers remain
outside LTO. These are compile-verified improvements, pending current-draw
and responsiveness measurements on connected hardware.

Configure once, if the build directory does not already exist:

```powershell
$env:PICO_SDK_PATH = 'C:\tmp\pico-sdk'
cmake -S firmware -B out/firmware-build -G "NMake Makefiles" -DPICO_BOARD=seeed_xiao_rp2350
```

Build from current source. The `PATH` addition lets the local `picotool.exe`
find `libusb-1.0.dll`:

```powershell
$env:PICO_SDK_PATH = 'C:\tmp\pico-sdk'
$env:PATH = 'C:\tmp\vcpkg\installed\x64-windows\bin;' + $env:PATH
cmake --build out/firmware-build --clean-first
```

If Pico SDK's `picotool uf2 convert` step fails after a successful link, convert
the fresh `.bin` manually:

```powershell
py tools\bin_to_uf2.py out\firmware-build\calc_tether.bin out\firmware-build\calc_tether.uf2 --family rp2350-arm-s --base 0x10000000 --abs-block 0x10FFFF00
```

Flash the historical hardware-tested build through BOOTSEL by copying
`artifacts\firmware\calc_tether.uf2` to the RP2350 bootloader drive. A newly
built `out\firmware-build\calc_tether.uf2` can be used directly before it is
promoted into `artifacts`.

Launch the computer-side tether screen after flashing:

```powershell
py tools\tether_viewer.py
```

The viewer automatically selects the connected RP2350 when it is the only
serial device or its USB description identifies it. To select a port manually,
use `py tools\tether_viewer.py --port COM3` and replace `COM3` with the port
shown by Windows Device Manager.

The viewer status line reports displayed update rate, recent USB throughput,
dirty tile/payload counts, on-device render time, and approximate key-to-frame
latency, plus the core-1 stack high-water mark. Its laptop-rendered TI-style
keypad sends semantic key packets to the RP2350; the keypad is not part of the
device framebuffer. Status updates do not change the viewer's window size,
while normal window-border resizing remains available. Run the viewer's
protocol, key-map, keypad-layout, and RGB565 conversion self-test without
hardware:

```powershell
py tools\tether_viewer.py --self-test
```

If Python cannot import `serial`, install pyserial:

```powershell
py -m pip install pyserial
```

## Tests and Visual Verification

Run all host tests:

```powershell
ctest --test-dir out/emulator-build --output-on-failure
```

`ctest` runs numerical, formatting, statistics and runtime regressions, a
4,000-key interaction stress test, transport tests against the actual firmware
source with host substitutes, and the guarded math dispatch model. With SDL2
available it also checks host input and scripted calculator workflows. These
host tests complement, rather than replace, device testing.

For Clang/GCC sanitizer checks on either numeric build:

```sh
cmake -S . -B out/sanitize -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer"
cmake --build out/sanitize
ctest --test-dir out/sanitize --output-on-failure
```

Add `-DCALC_USE_FLOAT=ON` in a separate build directory for the lower-precision
comparison. The visual verifier writes deterministic 320x240 LCD screenshots to:

```powershell
C:\Documents\calculator\out\emulator-build\visual_screenshots
```

Those `.ppm` and `.bmp` files cover exponent cursor movement, fraction cursor
movement, long-expression scrolling in both directions, tall history rows,
history row selection, deep nested equation layout, square roots inside
exponents, and exponents/square roots inside fractions.

Generated build trees, test executables, screenshots, and local tool installs
belong under ignored `out/` paths and are not versioned. Historical
verified runnable packages are retained in `artifacts/`; see
`artifacts/README.md` for their contents and checksums.

## Current Behavior

- Home screen expression entry, editing, history, `Ans`, clear/delete, and
  errors.
- Scientific evaluator with real and complex arithmetic, powers, factorial,
  variables, assignment, `Ans`, trig/inverse trig, roots, logs, combinatorics,
  calculus/summation helpers, random functions, and exact-looking fraction or
  radical formatting where practical.
- Math-print style display for fractions, square roots, exponents, store arrow,
  cursor anchors, and nested equation layout. The n/d key wraps a preceding
  operand into the numerator and starts the denominator; blank templates still
  work, including correctly grouped fractions entered after division.
- Ten `Y=` equations, adaptive graph sampling, axes/grid, pan/zoom, trace,
  points of interest, intersections, extrema, and a value table.
- Screen state machine for Home, Graph, Y=, Window, Settings, About, Table,
  Math menus, Solver, and Statistics.
- STAT list editor with six 128-value lists, expression-valued entry,
  replacement/deletion, and safe full-list handling. STAT cycles LISTS,
  1-VAR, and LINREG. Optional integer frequency lists support up to one million
  observations without expanding them in memory.
- One-variable count, mean, sums, sample/population standard deviation and
  quartiles; paired linear regression, correlation, covariance and summaries.
  ENTER on regression results explicitly stores the model in Y1. List data is
  included in saved desktop sessions; named lists, device flash storage, additional regressions,
  statistical plots, distributions, and inference remain in the audit.
- Consistent real/complex evaluator paths, scientific precedence, exact
  nearest-even decimal conversion, and fixed-memory number formatting on both
  host and firmware. Tests cover numeric boundaries and subnormal statistics.
- Shared evaluation-work limits stop explosive nested numerical functions
  with a visible `WORK LIMIT` error. A separate nesting limit protects the
  embedded stack and reports `STACK`. Failed calculations preserve variables,
  `Ans`, and random state, and their input remains available for editing.
- Fixed-size buffers in the calculator runtime.
- Versioned session save/restore through portable storage hooks. The emulator
  automatically saves variables, lists, equations, settings, history and pending
  edits, with atomic file replacement and recovery copies for corrupt files.
  Automated runs stay isolated unless `--state-dir PATH` opts them in;
  `--no-state` starts fresh. The RP2350 flash backend is still required.
  See [session persistence](docs/persistence.md).

## Design Constraints

- No dynamic allocation in the calculator runtime after initialization.
- No exceptions or RTTI in the portable core.
- Prefer fixed-capacity arrays and explicit error handling.
- Keep `CalcReal` centralized so emulator and firmware precision can be traded
  off deliberately.
- Keep rendering deterministic and primitive-based.
- Keep calculator behavior in the core; emulator and firmware should not
  duplicate expression, graph, or UI logic.

See `AGENTS.md` for coding guidance for future agents working in this repo.
