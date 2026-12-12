# RP2350 Hardware Status and Porting Notes

The repository currently contains a working Seeed XIAO RP2350 USB tether target
in `firmware/`. It executes the real portable calculator core on the RP2350,
accepts semantic key packets from a laptop, and sends the 320x240 RGB565 display
back to `tools/tether_viewer.py`.

## Current tether target

- Core 0: USB CDC reception and batched dirty-tile transmission.
- Core 1: calculator input, evaluation, graphing, ticking, and framebuffer
  rendering.
- Framebuffer: one 320x240 RGB565 buffer (153,600 bytes).
- Change detection: 300 hashes for 16x16 tiles rather than a duplicate
  framebuffer.
- Transport: changed tiles batched into roughly 8 KiB writes; zero-pixel state
  changes still receive a frame-end acknowledgement.
- Numeric mode: `double` by default; `CALC_USE_FLOAT=ON` is an optional
  lower-precision comparison build.
- Compiler scientific math and guarded DCP arithmetic preserve full-range
  results in the tested dispatch model. `CALC_USE_GUARDED_DCP=OFF` selects an
  all-compiler reference. See [firmware-math.md](firmware-math.md).
- Core-1 stack: 16 KiB reserved. The July build reached 7,336 bytes under its
  stress workload; the expanded evaluator and statistics code need a fresh
  on-device measurement.
- New builds default to `MinSizeRel` with LTO on portable core sources. SDK
  wrappers remain ordinary object files.
- The 141,224-byte image under `artifacts/firmware/` is the historical July
  hardware-tested package, not the latest source build.

The September transport uses a latest-frame mailbox and a framebuffer lease
across each complete USB transfer. It accepts input while rendering is deferred,
then wakes the calculator when the transfer finishes. Both application cores
use semaphore waits instead of 1 ms polling. Static calculator screens have no
timer deadline; visible cursors wake at their next blink. USB connection checks
still run every 20 ms, and the SDK's USB worker has separate periodic work.
Current draw and input latency have not yet been measured for these changes.

The tether does not yet drive a physical LCD or scan a physical keypad. Its
TI-style keypad is rendered by the laptop and sends semantic inputs to the
board.

## Development build measurements

The October 1 development build uses Pico SDK 2.3.1 and Arm GNU Toolchain
15.3.1. Compare the same source and math selection when evaluating optimization
flags; the older float package has different features and precision.

| Configuration | Flash | Main SRAM | Scratch Y |
| --- | ---: | ---: | ---: |
| Double, `MinSizeRel`, core LTO, guarded DCP | 195,440 B | 280,328 B | 2,048 B |
| Double, `Release`, no LTO, guarded DCP | 323,244 B | 281,620 B | 2,048 B |
| Float, `MinSizeRel`, core LTO, guarded DCP | 182,648 B | 270,836 B | 2,048 B |

The default configuration uses 39.5% less flash than the same-source Release
comparison. These are linker-region totals, including the framebuffer,
reserved Core-1 stack and compiler math routines placed in SRAM. They do not
measure peak stack, runtime heap, responsiveness or power consumption. The
separate 2 KiB Scratch Y allocation is additional to main SRAM.

These builds include the graph range fixes, 17 scalar distributions, conservative
Numeric Solver, lazy piecewise/TEST operations, adaptive finite integration and
derivatives, bounded local extrema, six real hyperbolic functions, the searchable Catalog, the E-variable fix
and the 111-character bitmap font, and the portable session codec with its 12 KiB record buffer,
although the tether still has no flash-storage backend. Session serialization
uses small local frames: the isolated ARM `MinSizeRel` compile reports 256 B
for field traversal and 40 B for saving, excluding their callees. No second
large snapshot or calculator-state copy is placed on the stack.

The Catalog keeps a 17-byte query buffer and 75 byte-sized match indices. Browsing and
searching do not call the evaluator, and the steady search caret does not
schedule idle redraws. The isolated ARM key-dispatch frames remain 520 B at
`-Os` and 928 B at `-O3`; these are individual frames, not peak stack use.
The subsequent E-variable and glyph correction adds 144 B of flash and no
SRAM to the default build.
The six hyperbolic functions and their Catalog/editor integration add 2,256 B
of flash and 744 B of main SRAM. The latter includes newly linked math-library
code placed in SRAM; no numerical scratch arena was added. The shared scalar
helper's isolated ARM frame is 24 B at either optimization level.
The subsequent [font refresh](font.md), Unicode presentation and π editing
add 3,480 B of flash to the default build and no main SRAM. The complete glyph
table occupies 4,884 B of read-only storage; runtime rendering has no glyph
cache or dynamic allocation.

Distribution quadrature uses a fixed 26-panel work stack and does not recurse
into the evaluator. Isolated ARM compiles report a 1,240 B interval frame at
`MinSizeRel`, or a 1,528 B adaptive-integrator frame at `Release`, before their
callees. Piecewise syntax validation shares the same twelve-frame evaluator
limit. Finite integration adds a shared 128-panel arena and twelve sample
frames, totaling 7,680 B in double builds; interval subdivision is iterative.
The isolated integration driver uses 128/128 B and its panel sampler 184/224 B
at `MinSizeRel`/`Release`, after moving post-sample arithmetic into separate
non-inlined helpers. Derivatives add 6,720 B of fixed scratch storage in double
builds. Their driver, stencil sampler and individual sample frames use
240/248 B, 144/144 B and 72/64 B respectively. Arithmetic-only helpers are not
retained during evaluator callbacks. Local extrema add 1,728 B of fixed scratch
storage; their driver and sample wrapper use 216/200 B and 72/80 B respectively.

Each nested call also retains its evaluator frame (512/576 B), a 32 B shared
sample adapter and, for derivatives, an additional 24/40 B adapter. These are
isolated compiler frame estimates without LTO, not measured peaks or a complete
call-chain bound. The final LTO image retains the arithmetic helper boundaries.
The editor's 95-character capacity and shared twelve-frame limit constrain
nesting, but the public evaluator API also accepts longer top-level assignment
chains. Mixed nested calculus and distribution paths still need an on-device
high-water check against the reserved 16 KiB calculator stack.

The expression-layout change reduced compiler-reported ARM Release stack
frames from 6,648 to 2,048 bytes for cursor scrolling and from 6,664 to 2,064
bytes for drawing an expression with a cursor. Pure dimension measurement no
longer creates a layout context. All 35 captured UI frames were byte-identical,
and an independent 5,597-case corpus preserved dimensions, diagnostic counts,
cursor anchors and overflow behavior. These are individual compiler frame
sizes, not measured peak stack usage for an entire call chain or interrupt.

## Standalone calculator drivers still required

- TFT driver that consumes the core's fixed RGB565 framebuffer or flushes its
  changed regions.
- Keyboard-matrix scanner with debouncing and semantic `calc::Key` mapping.
- Flash-backed implementations of the optional storage hooks.
- Battery charging, fuel-gauge, power-state, and brightness handling outside
  the portable core.
- Any file/program-transfer protocol beyond the current test tether.

## Recommended standalone main loop

1. Scan and debounce hardware buttons.
2. Emit semantic `calc_key_down` and `calc_key_up` events.
3. Call `calc_tick()`.
4. When `calc_needs_render()` is true, call `calc_render()`.
5. Flush the framebuffer or changed display regions to the TFT.
6. Sleep until keypad input, a driver event, or `calc_millis_until_tick()`.

The deadline is in milliseconds: `0` means immediate work, and `UINT32_MAX`
means no core timer is needed. Drivers must include their own deadlines and
wake sources. Framebuffer consumers that run concurrently with rendering need
an explicit ownership or copy scheme, like the tether's lease.

Keep Pico SDK, USB, TFT, filesystem, and battery headers in the platform target.
Do not introduce them into `src/core` or `include/calc`.

## Building and flashing the tether

Configure and build under ignored `out/firmware-build` as documented in the
root README. If Pico SDK's `picotool uf2 convert` crashes after a successful
link, use `tools/bin_to_uf2.py` on the generated BIN. The promoted
`artifacts/firmware/calc_tether.uf2` is the last hardware-tested image.

## Verification still requiring a board

Rebuild and flash the current sources, then record cold/warm graph timings,
input-to-frame latency, maximum stack use, idle and active current, and USB
disconnect/reconnect behavior. Exercise tiny and large scientific values on
the device as well as the host: optimized SDK math and the double coprocessor
have different subnormal behavior from desktop arithmetic. The datasheet
describes this in [section 3.6.2.9, IEEE754 compliance](https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf#page=113).

The automated transport harness checks the real firmware state machine using
host substitutes. Passing it is useful evidence for frame consistency and
lossless input queues; it does not replace on-device scheduling, stack, power,
USB or numerical verification. Fresh binaries remain in ignored `out/` until
the appropriate hardware checks pass.
