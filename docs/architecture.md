# Architecture

The project has one portable calculator implementation and two thin platform
hosts: an SDL2 desktop emulator and a Seeed XIAO RP2350 USB tether firmware.

## Portable core

`src/core` builds as `calc_core` and depends only on standard C/C++ headers. It
owns expression editing and layout, history, evaluation, variables, graph and
trace state, menus, tables, solver behavior, editable statistical lists and
summaries, and rendering into a caller-owned 320x240 RGB565 framebuffer.

The main runtime boundary in `include/calc/calculator.hpp` is:

- `calc_init(Platform&)`
- `calc_tick()`
- `calc_key_down(Key)` / `calc_key_up(Key)`
- `calc_needs_render()`
- `calc_millis_until_tick()`
- `calc_render()`
- `calc_save_state()` / `calc_persistence_status()`

`Platform` supplies a framebuffer, optional fixed-size storage hooks, a
monotonic millisecond clock, and an optional logger. The core receives semantic
calculator keys rather than host scancodes or physical matrix coordinates.
The core restores a validated session through the optional storage hook at
initialization and provides explicit saves. One static 12 KiB record buffer
holds versioned, checksummed state; validation precedes any restore. The
desktop host saves with a debounce and atomic file replacement. The tether
still lacks a flash backend. See [persistence.md](persistence.md) for the data,
format, recovery behavior and platform responsibilities.

The evaluator also exposes a narrow compiled-expression API. Graph expressions
compile to fixed RPN storage, common real-valued expressions use a scalar fast
path, and complex expressions retain the full complex evaluator. Adaptive graph
sampling and fixed curve-sample caches avoid unnecessary per-pixel evaluation
and repeated work during trace redraws.

Shared graph-axis helpers validate finite ordered bounds and normalize before
pixel scaling, avoiding overflowing intermediates. Grid rendering is bounded
and stops if a floating-point step cannot advance. Pan, zoom, and trace-window
expansion validate proposed bounds before applying them. Trace navigation
skips grid positions that round to the same representable coordinate.

Numeric text parsing and formatting use fixed-storage integer arithmetic for
decimal/binary conversion. Output does not depend on a platform's floating
`printf` support. The statistics module uses scaled, centered moments and
compensated sums; six lists each hold at most 128 real values. Those capacities
are deliberate current limits, not TI-84 Evo capacity parity.

The distribution module supplies 17 scalar probability commands to both
generic and compiled evaluators. It uses bounded iterations, scalar binary64
workspace, and the same shared evaluation work budget. The DISTR menu reuses
the expression-editor insertion path and existing `2ND`/`VARS` keys. See
[distributions.md](distributions.md) for signatures and remaining gaps.

Comparisons and Boolean operators share the ordinary RPN evaluator. Piecewise
selection runs before RPN so inactive branches are never evaluated and recursive
selection cannot overwrite a running parse program. Conditional graph expressions
use the ordinary evaluation fallback. TEST/LOGIC uses the existing `2ND`/`MATH`
keys and the shared menu/editor insertion path. See [piecewise.md](piecewise.md).

The [Catalog](catalog.md) is a transient kind of the same math-menu screen.
A constant command table references existing insertion templates; a bounded
query filters into byte-sized indices. It handles automatic physical alpha
letters in the core before global screen shortcuts, while desktop semantic
letters remain unchanged. Search never evaluates expressions, does not alter
the session format, and has no idle redraw deadline.

The six real [hyperbolic functions](hyperbolic.md) share one scalar dispatcher
between generic and compiled evaluation. They enforce exact real-input and
inverse-domain checks, preserve RAD/DEG independence, and add no shared
numerical scratch storage. Catalog insertion and mathematical cursor movement
use the existing unary-function behavior.

The integration module accepts a scalar sample callback and keeps adaptive
Gauss–Kronrod panels in a fixed shared arena. Owner tags isolate nested calls,
and every exit releases the caller's slots. Scaled panel arithmetic avoids
overflowing interval and area intermediates. The evaluator supplies the shared
work allowance and enforces pure integrands before sampling; other stored
variables remain parameters. See [calculus.md](calculus.md) for the tolerance
contract and unresolved numerical limits.

The differentiation module uses the same scalar-callback boundary, with
bounded sampling and fixed scratch storage. The evaluator validates pure
sampled expressions, preserves nested variable scopes and supplies the shared
work limit. Automatic refinement and a requested fixed secant share sampling
and consistency checks; see [derivatives.md](derivatives.md) for their different
result contracts and the narrow off-center domain retry policy.

The extrema module searches for a local minimum or maximum through the same
scalar-callback boundary. It samples the original endpoints, safeguards
interpolation, checks local convergence and limits sampling. The evaluator
enforces pure objectives and shares work and variable scopes with the other
numerical commands. See [extrema.md](extrema.md) for absolute position tolerance,
endpoint handling and finite-sampling limitations.

The numeric Solver validates residual convergence as well as bracket width,
uses overflow-safe interpolation, and preserves variables and Ans on failure.
See [solver.md](solver.md) for its bounded search and remaining limitations.

Expression measurement computes dimensions without creating diagnostic nodes.
Cursor navigation stores only bounded anchors; the diagnostic layout API
supplies its own node storage. This avoids carrying unused node arrays through
ordinary rendering and editing calls.

The [111-character bitmap font](font.md) has independently drawn large and
small sizes, complete printable ASCII and dedicated mathematical symbols.
The exact-glyph API accepts Unicode scalars; text drawing and measurement
decode UTF-8 without allocation. Ordinary UI text preserves case and upright
word letters. Expression presentation maps complete ASCII `i`, `e` and `pi`
constants to dedicated symbols while retaining reusable ASCII source and
scientific `e`/`E` literals. Measurement, drawing and cursor anchors share
that mapping; π occupies one display cell and one navigation/deletion unit.
Bitmap data is generated from `glyphs.txt`, with a no-write staleness check.
See [variables.md](variables.md) for E-variable and scientific notation rules.

## Desktop emulator

`src/emulator/main.cpp` owns SDL window/event handling, host keyboard mapping,
clickable calculator buttons, framebuffer scaling, screenshots, and host file
storage. It calls the same calculator API used by firmware and does not contain
separate calculator behavior.

The 50 original clickable key rectangles are unchanged. The emulator translates
layout-aware SDL text input and shortcut keys into the shared semantic API.
It waits for an event or the next core deadline instead of drawing continuously.
Headless scripted workflows exercise the same input paths and produce
deterministic screenshots without changing interactive user files. An
explicit `--state-dir` opts a script into a separate persistent profile.

The historical July Windows build remains in `artifacts/emulator`; it does not
include the September source changes. New builds belong under ignored `out/`.

## RP2350 USB tether

`firmware/tether_main.cpp` runs the portable core on the RP2350:

- Core 0 handles USB CDC input and batched dirty-region transport.
- Core 1 handles semantic keys, calculator state, evaluation, and rendering.
- Core 1 uses an explicit 16 KiB stack in main SRAM with canary-based high-water
  telemetry. The July peak of 7,336 bytes must be remeasured for the new code.
- A single 153,600-byte RGB565 framebuffer uses a mutex-protected lease. Core 0
  holds a lease across each complete transfer. Core 1 still processes keys,
  but defers rendering until the lease is released.
- A latest-frame mailbox coalesces pending renders. Frame sequence, rendering
  time and stack telemetry describe the same immutable image; the transport
  does not read a changing Core-1 stack.
- Per-tile hashes replace a second framebuffer. Changed 16x16 tiles are grouped
  into roughly 8 KiB USB packets.
- Binary semaphores wake the calculator for input and lease release, and the
  transport for received bytes and completed frames. Visible cursors have a
  deadline; static screens need no calculator timer. The transport checks the
  USB connection every 20 ms when idle. Pico's USB worker still has its own
  periodic work, so this is not a claim of whole-device sleep or measured power
  savings.
- A bounded input queue applies backpressure rather than dropping key bytes;
  bounded work per pass prevents a receive flood from starving rendering.

Host tests compile the actual transport source against small Pico substitutes
to check protocol bytes, leases, mailbox replacement and queue backpressure.
They cannot validate IRQ timing, real multicore races or electrical behavior.

`tools/tether_viewer.py` displays the transmitted framebuffer and renders the
computer-side keypad. Keypad pixels never consume the RP2350 framebuffer.

## Repository and generated outputs

Source, tests, hardware design files, tools, and documentation remain in their
named top-level directories. Generated CMake trees, screenshots, objects, test
executables, and local tool installations belong under ignored `out/` paths.
Only verified runnable packages are promoted into `artifacts/`.

## Runtime constraints

The calculator runtime avoids dynamic allocation after initialization and uses
fixed-capacity expressions, token/RPN workspaces, history, variables, graph
caches, queues, and transport buffers. Exceptions and RTTI are disabled for the
embedded core build. Both hosts default to `double`; `CALC_USE_FLOAT=ON` remains
available to compare the precision and size tradeoff. New firmware builds use
`MinSizeRel` and LTO on portable sources. SDK wrapper objects remain outside LTO
because whole-target LTO can discard symbols required by the linker's `--wrap`
mechanism. Current firmware math choices and hardware verification gates are
documented in [hardware-port.md](hardware-port.md).
