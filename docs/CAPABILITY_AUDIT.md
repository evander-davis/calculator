# Calculator capability audit

Audit date: 2026-09-30. Baseline inspected: commit `250a38b`, before the
parallel implementation work in this session. Current-status tables below
include the verified changes from this session. This is an implementation
backlog and evidence inventory, not a claim of TI-84 Evo compatibility or
completion.

The user requires every Evo capability, additional useful calculator tools,
an intuitive and attractive interface, and an efficient RP2350 build. The
existing physical and emulated key count and key positions are invariants;
new features must use current keys, layers, menus, and on-screen navigation.
The portable 320x240 RGB565 contract and bounded runtime memory also remain
invariants. An emulator-only feature does not fulfill the handheld goal.

## Current scope and hold

On October 1, the user asked to finish only the font refresh and a mobile
progress visualization. The remaining implementation plan below is retained
and **on hold until the user asks to proceed**. The font slice does not begin
coordinate conversions, additional modes, data types or other feature work.

The requested font now covers 111 characters in both fixed bitmap sizes,
including all printable ASCII, distinct letter cases and dedicated π/𝑖/𝑒
symbols. Plain words preserve upright letters, equations retain their ASCII
source, and π is one display/cursor/deletion unit. LCD and SDL keypad use the
new font; Unicode legends also appear in the tether viewer. All 50 key
positions are preserved. See [font.md](font.md) for the contract and evidence.

## Reference baseline

TI's current advertised capacity is: 10 Cartesian functions, 6 parametric
pairs, 6 polar functions, 3 sequences, 6 conics, 16 inequalities, 999 elements
per list, and 10 matrix names with dimensions up to 99x99. The advertised
statistics include 3 plot definitions, 11 tests, 7 intervals, ANOVA, and 17
distribution functions. There are 17 zoom tools, 8 graph styles, and 15 curve
colors. Real/complex computation is advertised at 14 digits with 10-digit
display. The physical display is 320x240, 16-bit color.
[TI Evo specifications](https://education.ti.com/en/products/calculators/graphing-calculators/ti-84-evo).

These capacities are requirements to investigate and verify, not permission
to allocate every maximum-sized object in SRAM at once. A bounded object
store and platform-backed persistence need a memory budget before large
lists, matrices, images, or programs are added. Reduced capacities must be
reported as remaining gaps, not silently treated as parity.

## What exists at the baseline

`include/calc/calculator.hpp` defines the public boundary, a 96-byte expression
buffer, eight history entries, scalar complex values, and nine screens.
`src/core/evaluator.cpp` implements arithmetic, powers, factorial, scalar
variables, assignment, `Ans`, trig/inverse trig, roots, logarithms, integer
helpers, complex helpers, combinatorics, random values, and bounded numerical
calculus/summation. `src/core/calculator.cpp` implements mathematical layouts,
history, ten Cartesian expressions, pan/zoom, tracing and points of interest,
an automatic/manual value table, and a single-unknown numeric solver.

The existing tests cover a useful subset of arithmetic, mathematical cursor
navigation, fraction conversion, graph cache performance, and asymptote
rendering. They do not establish broad numerical accuracy, screen
discoverability, all-key behavior, persistence, statistical correctness, or
TI feature parity. In particular, a baseline test enshrined incorrect unary
minus precedence; passing the test suite alone was not sufficient evidence.

### Work verified after the baseline audit

The session corrected negation/power precedence, complex arithmetic and
inverse-trigonometric branches, exact integer powers, shared degree reduction,
decimal parsing, and reviewed integer/domain boundaries. Independent tests
passed 814 generic/compiled-path comparisons per precision and 3,888 complex
inverse-trigonometric comparisons per precision against Python `cmath`.
The final fixed-storage decimal converter passed another 22,000 independent
standard-library comparisons per precision, including 2,000 compiled-path
cases and literals with up to 82 digits. The persistent evaluator regression
suite passed 1,643 double and 1,616 float assertions under address,
undefined-behavior, and floating-to-integer-overflow sanitizers. The previously
observed maximum-finite-float parsing error is resolved; max finite, minimum
normal, minimum subnormal, midpoint rounding and overflow boundaries now have
explicit regressions. These checks substantiate the reviewed expressions and
ranges, not the complete scientific library.

Uppercase `E` now resolves as a stored or locally sampled variable, matching
the other uppercase letters; only standalone lowercase `e` is Euler's
constant. This fixes the previous constant lookup that made a stored E value
unreadable and prevented E from working as a numerical sampling variable.
The shared parser supplies the same distinction to generic, cached and
compiled real/complex paths. `tests/e_variable_review_tests.cpp` independently
passed 2,882 double and 2,805 float checks under address, undefined-behavior
and floating-to-integer-overflow sanitizers. Checks include all 26 stored and
sampled variables, late-bound compiled E, extreme/subnormal and complex
values, nested sampling scopes, 160 independent scientific-literal references,
error and work/depth rollback, and every physical alpha-variable store across
a session restart.

Scientific notation is unchanged: `2E3` and `2e3` both mean 2000. Products
that could form such a literal require explicit multiplication, for example
`2*E+1` or `2*e*3`; a dedicated exponent-token/input distinction remains a
future editor improvement. Existing assignment and sampling *targets* still
normalize lowercase letters to uppercase, so `e=7` stores E while standalone
`e` remains constant. Session-v1 already contains the E variable slot and
needs no format migration. Saved expressions containing standalone uppercase
E now use that variable, or report `UNKNOWN` if unset, instead of silently
using Euler's constant.

Six scalar hyperbolic functions now work: `sinh`, `cosh`, `tanh`, `asinh`,
`acosh` and `atanh`. They accept exactly real finite arguments and do not
apply RAD/DEG conversion. `acosh` requires an input at least one; `atanh`
requires an input strictly between minus one and one. Invalid domains,
including every nonzero imaginary component, report `DOMAIN`; finite-input
result overflow reports `OVERFLOW`. The inverse names correspond to TI's
superscript-minus-one forms. TI documents real expression/list inputs in its
[hyperbolic Catalog guide](https://education.ti.com/html/webhelp/EG_TI84PlusCE/UK/Subsystems/eg_ti84plusce_ref/content/m_cshfunctions/m_hyperbolicfunc.HTML)
and explicitly excludes hyperbolics from
[angle-mode scaling](https://education.ti.com/en/customer-support/knowledge-base/ti-83-84-plus-family/general-information/11782).

`tests/hyperbolic_review_tests.cpp` independently passed 9,511 double and
9,376 float checks under address, undefined-behavior and floating-to-integer-
overflow sanitizers. Its 364 double and 355 float reference fixtures use
500-digit Decimal exponential/logarithmic/square-root identities evaluated
from each precision's exact binary input. Finite results are checked within
eight output ULPs, with separate exact preservation checks for tiny odd
functions. Coverage includes subnormals, one-ULP inverse-domain boundaries,
maximum finite inverse inputs and both sides of forward overflow transitions.
Generic, cached, compiled-real and complex-outer-expression paths agree;
inactive branch syntax, strict domains, numerical-body purity, nested variable
scopes, error propagation and transactional work/depth failures also pass.
The shared scalar dispatcher adds no numerical scratch arena. This supplies
bounded host accuracy evidence, not measured RP2350 accuracy or latency.
Complex continuations and list-valued arguments remain absent. See
[hyperbolic functions](hyperbolic.md) for the scalar contract.

`tests/formatting_tests.cpp` verifies significant-digit rounding, tiny and
large real/complex values, canonical radicals, repeated fraction/decimal
conversion, safe integer bounds, and reusable long history output in both
numeric builds. Its first sanitizer run also passed. Generated 320x240
history/radical screenshots were visually inspected under `out/audit/`.
The new fixed-storage `format_number` implementation removes dependence on
Pico's limited-precision floating-point printf conversion. An independent
binary-power/neighbor and random-bit oracle passed 392,040 double and 71,950
float checks against host `%G` and exact maximum-precision round trips under
the same sanitizers. Its runtime uses bounded integer arrays and no heap.

The new portable Statistics module and `STAT` screen provide six editable
lists, one-variable summaries and quartiles, optional integer frequencies,
paired summaries, covariance, and linear regression with correlation and
explicit storage to Y1. List values accept scientific expressions and the
existing Math menu. Invalid replacement expressions preserve the prior cell;
pending edits survive screen changes. Weighted results were independently
compared with an 80-digit Python `Decimal` reference: 480 double datasets
(8,160 checks) and 383 float datasets (5,903 checks) passed, including expected
overflow outcomes. The independent extreme suite passed 252 double and 189
float checks under sanitizers. Scaling preserves representable spread and
regression coefficients when squared intermediate quantities underflow.

These additions are partial list/statistics coverage. Each list currently
holds 128 real numbers, compared with TI's advertised 999. Total frequency is
capped at 1,000,000 without expanding observations. Lists now survive desktop
restart through the session format described below. They do not yet persist
on the board, participate as typed expression values, support arbitrary
names/formulas or provide the remaining regression families, plots,
list-valued distributions and inference.
Summary results have no general recall/export path. Undefined sample spread
and linear fits are identified in the interface. Overflow in a requested
summary, such as sum of squares, produces a visible error.

`tests/statistics_review_tests.cpp` independently exercises physical-key
sequences, rendered weighted results, six-list bounds, invalid edit recovery,
pending data preservation, regression storage, and small table increments.
The five review findings are resolved: full-list continuation now preserves
the last observation; long entries and Math insertion keep the cursor
visible; scrolling preserves the cell label; regression export keeps full
coefficient precision. All 50 double and 49 float independent review checks
pass with address, undefined-behavior and floating-to-integer-overflow
sanitizers. List and summary screenshots were visually inspected at 320x240
in `out/audit/`.

Table evaluation now retains the entered independent variable rather than
rounding it to its displayed value; legitimate tiny automatic increments are
preserved. Window, solver, manual-table and trace entry now enforce their
actual field capacity, expanded to 32 bytes so a full-precision negative tiny
value fits with its terminator. Independent key tests verified small
automatic/manual table values and recovery after overlong input with
sanitizers enabled.

The graph review corrected finite-range interpolation overflow and rejected
nonfinite or invalid coordinate conversions before integer casts. Public
mapping failures preserve both output coordinates. Window entry now honors
valid spans smaller than 0.1, including adjacent representable values, and
grid drawing has both an iteration bound and an advancement check. Ordinary
pan arrows now preserve their changes through redraw. Pan, zoom and trace
expansion publish a complete valid window or retain the previous one; trace
arrows skip grid positions that round to the same real value.
`tests/graph_review_tests.cpp` independently passed 330,822 double and 75,006
float sanitizer checks. Cases include all pixel positions across exponent
ranges, subnormals, maximum finite bounds, inset and offscreen mappings,
invalid output preservation, tiny Window entry, framebuffer guards, rejected
navigation, visible trace movement and persistence. Tiny-range graph and
trace frames were visually inspected at 320x240. This addresses the specific
mapping and navigation defects; it does not establish full graph feature
coverage, guaranteed curve-analysis accuracy or a device frame-time bound.

The existing `2ND` + `VARS` route now opens a two-tab `DISTR` menu with 17
scalar distribution commands: normal, Student t, chi-square, F, binomial,
Poisson and geometric density/mass and cumulative functions, plus inverse
normal, t and binomial functions. Templates expose argument positions and
selection-specific signatures/help; normal parameters have editable defaults.
Insertion works in Home, Y=, statistics cells and the Solver equation.
`tests/distribution_ui_review_tests.cpp` independently passed 406 sanitizer
checks per precision using the physical semantic keys. Every menu command
was filled and evaluated against a known analytic result. The suite also
checks visible cursors, cancellation, menu switching, full-capacity insertion
rollback, saved incomplete drafts and post-restart graph/list/Solver use.
Four review frames were visually inspected. These workflow cases do not
constitute exhaustive numerical tail validation. List-valued results,
probability shading and `invNorm` center/right-tail choices remain absent.

The distribution numerical review is now complete for its tested cases.
`tests/distribution_review_tests.cpp` passed 8,266 double and 3,379 float
checks, including 274 independently generated reference fixtures. Its
high-precision Decimal references use finite sums, recurrence identities,
independent quadrature and inverse bisection with each build's rounded inputs.
The fixture comparison uses relative tolerances of 3e-10 for double and 4e-5
for float, plus four minimum-subnormal units; a tiny probability cannot pass
merely by being below a fixed absolute tolerance. Generic, cached, compiled,
complex-fallback and degree-mode paths were checked alongside domains,
inverse thresholds, narrow intervals, small/large shape parameters, shared
work limits and failure rollback. The first-party suite passed another 1,995
double and 1,942 float checks. Both suites used address, undefined-behavior
and floating-to-integer-overflow sanitizers. This is bounded independent
accuracy evidence, not a guarantee across every parameter combination.
Unrepresentable quantiles/counts report overflow; difficult algorithms and
unsafe mixed-underflow F shapes can explicitly report `NO CONVERGE`.
List-valued forms/results, shading, and TI's extended `invNorm` tail tokens
remain missing, and RP2350 numerical behavior and latency remain unmeasured.

The existing `2ND` + `MATH` route now opens TEST and LOGIC menus, with
selection-specific help for six scalar comparisons and four Boolean
operations. Equality uses `==` so the existing single-`=` assignment form
remains unambiguous; complex equality compares both components exactly,
while ordering and truth tests require finite real values. Comparisons bind
after arithmetic, followed by `and`, then `or`/`xor`. Boolean operators
evaluate both operands. The Math menu's `piecewise` entry now selects lazily
from one to five value/test pairs with an optional default. The first true
test selects a value, including a complex value; no matching test without a
default reports `DOMAIN`. All arguments receive syntax-only validation,
including inactive branches, and assignment inside them is rejected. Outer
assignment remains supported. Syntax validation shares the work/depth limits,
and special-function random calls retain the documented preprocessing order.

`tests/piecewise_review_tests.cpp` independently passed 14,635 checks in each
precision under address, undefined-behavior and floating-to-integer-overflow
sanitizers. Cases cover all comparison-operator pairs, generated branch
choices, 512 random finite complex pairs and extreme/subnormal components,
inactive malformed syntax and runtime errors, exact truth semantics, state
rollback, RNG continuation, cache recovery and nested sampling-variable
scopes. The first-party suite passed 466 checks per precision. The public-key
UI suite passed 2,509 behavioral checks per precision plus 30 screenshot
checks, covering Home, Y=, lists, Solver, help, cursor visibility, rejected
insertion at capacity and persisted drafts. The 50 key positions remain
unchanged. This closes the advertised-but-unimplemented scalar piecewise
entry; it does not provide TI's full textbook piece editor, implicit interval
notation, list-valued conditions/results or measured conditional-graph timing.
See [piecewise expressions and tests](piecewise.md) for syntax and limits.

`fnInt` now uses bounded adaptive 15/7-point Gauss–Kronrod integration in
place of the fixed 128-step trapezoid rule. Its optional fifth argument sets
the estimated absolute/relative target `max(tol, tol * abs(result))`, with a
default of `1e-5`. Final `CalcReal` rounding counts against that target.
Normalized binary arithmetic preserves reviewed huge-width/tiny-height and
tiny-width/huge-height products. Reversed bounds negate the result; equal
bounds validate syntax, purity, bounds and tolerance without evaluating body
domains. Integrands reject stores and random generators, including nested
inactive calls, while bound/tolerance expressions execute once. Shared real
adapters now reject every nonzero imaginary component and retain underlying
error codes.

`tests/calculus_review_tests.cpp` independently passed 1,258 double and 1,261
float checks under address, undefined-behavior and floating-to-integer-overflow
sanitizers. Evidence includes 211 parameter cases with analytic sinh, atan,
cos and erf references, polynomial antiderivatives, the old oscillatory-grid
alias case, strict domains/errors, final-rounding limits, finite extremes,
scoped nested variables, transactional state and direct callback failures.
Repeated owner exhaustion and subsequent success verify shared-workspace
cleanup; invoked callback errors remain intact on adjacent and subnormal
intervals. The integrator shares 128 panel slots, allows at most 4,095 samples
per integral, and consumes the existing evaluator work/depth allowances.
Unresolved refinement reports `NO CONVERGE`, while global limits retain
`WORK LIMIT` or `STACK`. These are bounded sampled estimates: narrow unsampled
features, difficult singularities and conditioning can remain unresolved or
defeat an error estimate. Extracting callback-free arithmetic into separate
helpers subsequently passed the same independent suites without changing
sample order, work charges or panel ownership. There is no claim of arbitrary-
function accuracy or measured device latency/peak stack. See
[numerical integration](calculus.md) for the contract.

`nDeriv` now distinguishes an adaptive three-argument estimate from a fixed
fourth-argument sampling step. Adaptive refinement starts at radius `0.001`,
can grow to reduce roundoff or obtain useful coordinates, and targets estimated
error `max(tau, tau * abs(result))`, with `tau = 1e-8` for double and `1e-3`
for float. Final result rounding counts against the allowance. An explicit
positive step retains the original symmetric secant using the actual
representable endpoints: `nDeriv(X^3,X,5,.01)` remains approximately `75.0001`.
That fixed-step estimate does not inherit the adaptive accuracy target.
Both modes sample the center first, require exactly real finite samples and
reject stores/RNG in the body, including inactive nested calls. Adaptive
off-center domain, division-by-zero and overflow failures may prompt smaller
probes; center errors, fixed-step initial endpoint errors and hard evaluator
errors propagate. Point and step expressions execute once, and a failed
complete calculation preserves variables, `Ans` and random state.

`tests/derivative_review_tests.cpp` independently passed 1,221 checks in each
precision under address, undefined-behavior and floating-to-integer-overflow
sanitizers. This includes 308 analytic parameter cases across exponential,
rational, logarithmic, root, trigonometric and affine functions, plus polynomial
families, explicit secants, finite extremes, strict domains, callback identity,
scoped parameters, repeated workspace exhaustion and recovery. Reviewed visible
cusps and jumps, including tiny scaled cusps, are rejected; smooth zero
derivatives remain usable. Large-offset quantization plateaus must give an
accurate estimate or an explicit failure, rather than an unsupported zero.
Each call permits at most 65 samples and shares fixed scratch storage, the
100,000-unit work limit and twelve-frame evaluator depth limit. Nested numeric
error estimates are not propagated symbolically: noisy float compositions may
decline, while reviewed fixed-step nesting and compatible outer integration
tolerances succeed. Finite samples cannot prove differentiability, exclude
hidden oscillations or guarantee convergence for arbitrary expressions.
Measured device latency/stack remain open. See
[numerical derivatives](derivatives.md) for the distinct mode contracts.

`fMin`/`fMax` now use a bounded parabolic/golden local search instead of
unconditionally returning a midpoint after 64 iterations. Four or five
arguments are supported, with default tolerance `1e-5`. An interior result
requires a local bracket whose absolute span meets the requested tolerance;
there is no automatic relative or machine-precision increase. Bounds remain
strictly ordered, finite and exactly real; tolerance must be finite, exactly
real and positive. Original endpoints are sampled, and a qualifying endpoint
can be returned after finite one-sided checks. Initially adjacent bounds
compare their two sampled endpoints. This boundary exception is a local
estimate over representable coordinates, not finer continuous localization.
Every returned coordinate was sampled. Pure objective validation includes
inactive branches and nested arguments; bounds/tolerance execute once, and
failures preserve parameters, `Ans` and RNG state.

`tests/extrema_review_tests.cpp` independently passed 1,029 double and 1,031
float checks under address, undefined-behavior and floating-to-integer-overflow
sanitizers. Evidence includes 180 scaled quadratic cases, 36 near-boundary
cases, 20 asymmetric cubic cases, exponential/reciprocal/trigonometric
references, attained endpoint extrema, cusps, flat regions, finite extremes,
adjacent coordinates and absolute-tolerance collapse. The reviewed pole
chasing failures now decline; ordinary finite wells succeed and much sharper
finite wells must either locate the extremum accurately or refuse explicitly.
Direct callbacks verify sampled-return and coordinate bounds, complete error
identity, the 257-sample limit, shared work failure and repeated owner cleanup.
Nested bindings, cache recovery, graph fallback and transactional behavior are
also covered. Final finite local checks look for unresolved objective changes;
they do not prove continuity, global optimality or absence of hidden poles.
Quantization, severe conditioning and nested numerical uncertainty remain
limitations, as do aggregate graph/solver deadlines and device measurements.
See [local minimum and maximum locations](extrema.md) for the contract.

The existing `2ND` + `0` route now opens a searchable Catalog with 68 named
scalar commands/constants in alphabetical order, followed by factorial and
six comparisons (75 entries including the six hyperbolic additions). A
bounded 16-character, case-insensitive name filter uses
the physical alpha legends automatically; a one-shot `2ND` permits digits.
Up/Down wrap through matches, Left/Right page nine entries, and the selected
entry shows its syntax and a short explanation. Templates use the existing
Home, Y=, Statistics and Solver insertion paths. Clear preserves the original
draft and cursor. A full expression keeps Catalog open with a recovery
message, without partially inserting a template or changing list edit state.

At the initial 69-entry Catalog checkpoint,
`tests/catalog_review_tests.cpp` independently passed 3,615 checks in each
precision under address, undefined-behavior and floating-to-integer-overflow
sanitizers. All 69 entries were selected, filled through semantic calculator
keys and evaluated against an analytic result or the documented random range.
Other checks cover search matches/exclusions, physical letter and digit
routes, wrap/page behavior, every template at exact capacity and one byte
beyond it, unchanged variables/Ans/RNG during insertion, incomplete-template
restart, non-Home insertion and list/graph use, cancellation and recovery.
The separate UI review passed 1,750 behavioral checks per precision and
produced 13 inspected screens. Full-query caret, selected help and capacity
warning frames were also independently inspected at 320x240. The Catalog
uses a fixed table and match array; its steady search caret requires no
periodic idle redraw. The 50 physical key positions remain unchanged.

Catalog exposes the supported scalar subset rather than adding numerical
capabilities. Unsupported conversions, list/matrix commands, duplicate
parser aliases and the legacy scalar `randIntNoRep` are omitted. General
error-position recovery, undo-clear, broader editor capacity feedback and
full TI command/help coverage remain open. See [Catalog](catalog.md) for
the insertion and search behavior.

The Numeric Solver no longer treats any small nonzero sample, narrow interval,
or exhausted iteration count as sufficient evidence of a root. It rejects
nonzero imaginary residuals and bounds, honors exact evaluated zeros at valid
guesses/endpoints, and requires both numerical bracket convergence and residual
reduction for an approximate bracketed result. A bounded secant fallback
accepts only an evaluated zero. Stable interpolation and secant anchoring retain
tiny corrections inside very large finite search intervals. Failed solves
preserve Ans, variables and input drafts; actual input changes clear the prior
result, while cursor movement and canceled menus retain it.
`tests/solver_review_tests.cpp` independently passed 563 sanitizer checks in
each precision. Regressions include the previously false roots for a nonzero
constant, positive quadratic, complex residual and pole; observable nonzero
sign jumps; scaled equations; 79 ordinary quadratic roots; exact repeated
roots; stored parameters; full-range and subnormal linear roots; persisted
complex bounds; recovery and result invalidation. Three updated 320x240 frames
were visually inspected. This finite numerical search cannot certify arbitrary
continuity, uniqueness or features hidden by rounding. Narrow/repeated and
ill-conditioned roots may remain unresolved; final residual display, nearest-
guess guarantees, aggregate work deadlines and cancellation are still open.
See [Numeric Solver](solver.md) for its conservative contract and limits.

Settings now show labeled choices with visible active states. Unavailable Math
actions remain in their menu, show `N/A` and an explanation, and preserve the
pending Home, Y equation or list entry. Seven independent key-sequence checks
passed under sanitizers, and both screens were inspected at 320x240. These
changes make limitations visible; they do not implement the missing actions.
Fraction entry now captures a preceding operand or completed quotient as its
numerator and selects the denominator. Blank fractions used as divisors are
grouped so displayed and evaluated precedence agree. Independent checks cover
all expression lengths and cursor offsets, unchanged buffers at capacity,
scientific signs, powers, roots and grouping: 18,672 checks passed in each
numeric build under sanitizers. The physical `2 / n/d 3 Down 4` sequence
evaluates to 8/3, and its 320x240 rendering was inspected alongside quotient,
list-entry and Y-equation workflows.
The tables below distinguish resolved baseline findings, current partial
implementations and remaining work.

Nested numerical evaluation now shares a 100,000-unit work allowance and a
12-frame recursion limit, with explicit `WORK LIMIT` or `STACK` errors.
Failed calculations preserve variables, Ans and random-generator state.
Independent sanitizer tests passed 760 checks per precision across mixed
numerical nesting, every assignment-depth boundary up to the 95-character
input capacity, rollback, sibling recursion and subsequent recovery. These
limits bound the specified evaluator work and recursion; they are not device
time guarantees, full graph-frame budgets or proofs of numerical convergence.

Runtime expression layout no longer reserves diagnostic node storage, and
dimension-only measurements allocate no layout context. An independent
5,597-case before/after comparison produced identical dimensions, diagnostic
counts, overflow flags, anchors and cursor lookups under sanitizers. The
runtime context is 1,956 bytes on Arm, down from 6,560 bytes; diagnostic node
storage remains local to the debug API. This is a per-context size reduction,
not a measurement of worst-case stack depth on the board.
The deterministic interaction stress test also passed its float sanitizer run:
4,000 mixed semantic key presses preserved expression bounds, finite list
contents, framebuffer canaries, timer invariants and recovery to editable input.

Portable session persistence now restores scalar variables and Ans, RNG state,
modes, history, pending editors, graph/table configuration, six lists and
solver inputs. The explicit versioned little-endian format occupies one static
12 KiB buffer, validates CRC and every field before applying any state, rejects
incompatible versions/precision without overwriting them, and skips unchanged
writes. The desktop backend separates precision profiles, locks out concurrent
writers, preserves rejected files, and flushes a temporary file before atomic
replacement. Saving is debounced for one second, retried after failure, and
flushed on exit after calculator input. Scripts opt in explicitly.
`tests/persistence_review_tests.cpp` independently passed 2,720 double and 2,538
float sanitizer checks, including CRC-valid malformed records, every list
slot, maximum editors/history, exact RNG continuation, unevaluated drafts and
restored long solver cursor visibility. Long Window, solver and manual-table
numeric fields retain visible cursors at every tested position while preserving
labels and neighboring cells; the manual-X editor also has an idle blink
deadline. Four 320x240 review frames were visually inspected. The desktop
backend's 47 checks also passed an independent sanitizer run. Separate-process restart and a dummy SDL
event-loop autosave test are registered in the suite. There is still no RP2350
storage backend, named-object archive or import/export format; interrupted
flash writes and Windows filesystem behavior need platform verification.
See [session persistence](persistence.md) for the supported state and limits.

The tether now publishes a replaceable latest-frame record and grants USB
transport temporary read ownership of the single framebuffer. Calculator
input continues during a transfer; rendering waits until the transfer ends,
so one protocol frame cannot mix tiles from separate renders. Binary
semaphores replace the application's 1 ms polling loops: input, completed
renders and transfer completion signal work, while the portable timer API
supplies cursor deadlines. Connection detection retains a bounded 20 ms
poll. Full key queues leave unread key bytes in USB rather than discarding
them. `tests/firmware_transport_tests.cpp` executes the actual tether source
against deterministic Pico substitutes; all 699 checks pass in both numeric
builds under sanitizers. This covers selected interleavings, exact transmitted
pixels, coalescing, reconnects, sequence wrap, render contention and queue
backpressure. It does not measure real USB latency, interrupt races, stack
peaks or power use.

The Python tether viewer now follows the desktop's plain-letter variables,
function-key routes, modifier shortcuts and one-shot repeat rules. Its original
50 button positions, grid spans, dimensions and padding are preserved; colored
faces are drawn inside those widgets. Independent source review and the fourteen
headless tests verify protocol key values, physical-key releases, focus
handling, repeated layer keys, screenshots, native button invocation and the
geometry contract. Modern macOS packed keycodes normalize physical identity
across changed modifiers/characters, including virtual key zero; synthetic
press-only text is handled as taps. The verified Tk 8.6.18 format drives the
runtime gate; older Tk handling and Option-translated letter shortcuts retain
explicit limitations. F12 saves the 320x240 LCD in the tether viewer; the desktop
also supports a complete-shell screenshot. Native Tk behavior across operating
systems and an attached-board input/display session remain verification gates.
[Tk macOS keycode representation](https://github.com/tcltk/tk/blob/core-8-6-branch/macosx/tkMacOSXPrivate.h),
[Tk macOS event generation](https://github.com/tcltk/tk/blob/core-8-6-branch/macosx/tkMacOSXKeyEvent.c).

Firmware selects compiler scientific math and guards the accelerated double
arithmetic path. Normal operands use the SDK's correctly rounded DCP routines;
subnormal or special operands and tiny results use compiler fallbacks. This
addresses the DCP's documented flushing of subnormals. The actual guard code
passed 667,950 persistent and 312,040 additional independent sanitizer checks
against a model of that contract. Linked Arm symbol/disassembly inspection
confirmed the intended software fallbacks and private DCP entry points.
This is source and host-model verification, not an on-board numerical test.
[RP2350 datasheet, sections 3.6.2.7 and 3.6.2.9](https://datasheets.raspberrypi.com/rp2350/rp2350-datasheet.pdf).

## Baseline findings and current status

Priorities describe the original findings. Resolved rows refer to the specific
defect, not completion of the surrounding TI capability.

| Priority | Current status | Baseline finding | Current result or remaining work |
| --- | --- | --- | --- |
| P0 | Resolved | Negation had stronger precedence than power; a test expected `-2^2` to be `4`. | Corrected to `-4`, with unary, negative-exponent, grouping and nested-power regressions across generic and compiled paths. [TI EOS rules](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/calculator/equation-operating-system). |
| P0 | Resolved | Uppercase E resolved as Euler's constant before variable lookup, hiding stored values and ignoring a sampled E binding. | Standalone lowercase e is the constant; uppercase E now follows ordinary stored/scoped variable lookup, including compiled and complex paths. All 26 physical variable stores survive reviewed restart workflows. Scientific e/E literals and legacy lowercase target normalization remain unchanged. |
| P0 | Resolved | Formatting erased small nonzero values and limited normal output to six decimals. | Significant-digit output, exact decimal conversion, exponent carry, complex parts and reusable full-precision values have independent boundary and round-trip evidence above. |
| P0 | Open; explained in UI | `>Rect`, `>Polar`, and mixed/improper fraction conversions were silent `NoOp` menu items. | They now show `N/A` and an explanation while preserving input. Implementing the conversions and validating their output remains open. |
| P0 | Resolved for the documented scalar contract | The Math menu inserted `piecewise(` without an evaluator implementation. | Lazy first-match evaluation, scalar comparisons/Boolean operations, TEST/LOGIC insertion and syntax help now have independent evaluator and public-key evidence. Inactive runtime errors are skipped; malformed inactive syntax is rejected. Full TI piece-editor and list-valued parity remain open. |
| P0 | Open | `randIntNoRep` shared scalar `randInt` evaluation. | It still needs a no-replacement collection through a list-capable value model; returning a scalar does not implement the advertised operation. |
| P0 | Partial | `fnInt` used fixed 128-step trapezoids, `nDeriv` one finite difference, and extrema searches returned after a fixed iteration count, without a shared bound on nested work. | `fnInt` now has bounded adaptive integration; `nDeriv` distinguishes adaptive estimates from explicit fixed-step secants; `fMin`/`fMax` require absolute local-position convergence or a documented original-endpoint check. All use strict real samples, pure bodies, preserved errors and transactional failure, with independent analytic/resource evidence above. Shared work/depth limits apply. Hidden features, conditioning, aggregate deadlines and device measurements remain limitations. |
| P0 | Resolved for reviewed cases | Numeric Solver accepted small nonzero residuals, narrow intervals and exhausted bisection as successful roots. | Removed unconditional near-zero success; added strict real inputs, bracket/residual convergence, stable arithmetic and state-preserving failure. Independent tests reject the reviewed constant, complex, pole and observable-jump false roots. General continuity and convergence certification remain outside the numerical search contract. |
| P1 | Partial | `Stat`, `Apps`, and `Program` lacked ordinary-key features; `On` selected Home. | `Stat` now opens editable lists and statistical calculations. Applications, programming and hardware power behavior remain open, with key geometry preserved. |
| P1 | Partial | `Platform::storage` was unused; initialization discarded user state. | Portable validated session records and desktop restart/autosave/recovery now work with independent corruption and retry tests. The RP2350 backend, flash interruption/wear handling, named objects and general import/export remain open. |
| P1 | Partial | Settings exposed only radians/degrees and decimal/fraction. | Those choices now have clear labels and active states. Required additional numeric, complex and graph modes remain open. [TI mode settings](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/mode-settings). |

The three graph defects identified during persistence review are resolved:
valid small Window spans are retained, interpolation avoids the overflowing
span-times-pixel intermediate, and invalid/nonfinite mappings fail before
integer conversion. Independent evidence is recorded above. The broader
graph tools, presentation controls and numerical-analysis guarantees below
remain open; finite session validation alone is not evidence of those features.

## Capability inventory and remaining work

These are current implementation statuses after the verified changes above.
“Partial” means a usable subset exists, with remaining work named below.
“Missing” means the audited public state, command tables and screen handlers
provide no working implementation. These are code-inspection findings, not
end-to-end certifications.

| Area | Current status | Implemented subset and remaining work |
| --- | --- | --- |
| Expression entry and history | Partial | History recall, result reuse, mathematical templates and preceding-operand fraction entry work, including reviewed nested insertion and capacity behavior. The physical Second+0 Catalog provides 75 supported scalar entries, bounded name search, selected-item syntax/help and atomic insertion with visible capacity recovery. Public-key tests cover templates and Home/Y=/list/Solver persistence. Remaining: broader error-position recovery, editor capacity feedback, undo-clear and full TI command/help coverage. [Catalog contract](catalog.md), [TI calculator guide](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/calculator), [navigation guide](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/getting-started). |
| Number and angle modes | Partial | Add normal/scientific/engineering notation, selectable displayed decimals, real-only/rectangular/polar complex output, mixed fractions, gradians and angle conversions. Mode changes must preserve the underlying value. [TI mode settings](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/mode-settings). |
| Scalar scientific library | Partial | Scalar comparisons, Boolean operations, bounded lazy piecewise and six real hyperbolic/inverse-hyperbolic functions work through existing menus and the searchable Catalog. Independent checks cover exact values, domains, precision boundaries, precedence, rollback and nested contexts. Remaining: hyperbolic complex continuations/list forms, coordinate conversions, full TI piecewise/editor forms and the broader TI command set. Verify domains, overflow and complex branches command by command rather than counting menu labels. |
| Numerical calculus | Partial | Adaptive finite-interval `fnInt`, adaptive or explicit fixed-step `nDeriv`, and bounded local `fMin`/`fMax` searches have documented precision, domain and convergence contracts. They support pure bodies, scoped parameters and explicit resource failures; independent analytic, scale, error and workspace tests pass in both precisions. Remaining: infinite limits, one-sided endpoint derivatives, aggregate graph/solver deadlines and device stack/latency evidence. Finite sampling does not certify arbitrary discontinuous, singular, multimodal or narrowly peaked functions. [Integration contract](calculus.md), [derivative contracts](derivatives.md), [local-extrema contract](extrema.md). |
| Cartesian graphing | Partial | Ten expressions, trace, POI, table and pan/zoom exist. Extreme finite mapping, small valid ranges, bounded grid drawing and atomic navigation have independent tests; distribution functions can be graphed. Add function enable/disable, reusable Y variables, graph format controls, zoom presets/fit/box/previous and analysis dialogs for value, zero, extrema, intersection, derivative and integral. Curve-analysis accuracy and full-frame work/latency remain separate verification gaps. [TI function editor](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/function-editor). |
| Parametric, polar and sequence graphs | Missing | Add mode-specific editors, independent-variable ranges/steps, tables and trace; sequences need recurrence state, initial values, time, cobweb and phase views. [TI graph modes](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/mode-settings). |
| Conics and implicit relations | Missing | Templates for lines, parabolas, circles, ellipses and hyperbolas; graph multiple relations together, with selection and trace. Check vertical lines and curves with multiple y values. [TI conics guide](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/lines-and-conics). |
| Inequalities | Missing | Strict/non-strict relations, shaded unions/intersections, boundary styles and coordinate intersections; include x-only restrictions. [TI inequality guide](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/inequality-graphing). |
| Transformation graphing | Missing | Editable coefficients on the graph, reusable equation templates, step/play/pause modes and bounded animation work. [TI transformation guide](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/transformation-graphing). |
| Graph presentation | Partial | Color choice, line styles, axes/grid options, background images, graph/table split and horizontal split views are absent or incomplete. Preserve readable labels and cursor visibility at every view size. [TI graph formatting](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/function-editor), [split views](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/mode-settings). |
| Lists and list editor | Partial | Six 128-element real lists support expression-valued cell entry, replacement, append, deletion, recoverable pending edits and desktop session persistence. Remaining: TI's 999-element capacity, on-board persistence, arbitrary names, insertion between rows, formulas, sorting, sequences, cumulative/difference operations and typed list arithmetic. [TI list editor](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/list-editor). |
| Descriptive statistics | Partial | One/two-variable summaries, optional integer frequencies, sample/population spread, quartiles and covariance are implemented, with checks for invalid frequency, mismatched lengths and undefined results. List data survives desktop restart. Remaining: reusable named results and list-valued outputs, on-board persistence and broader list capacity; total frequency is currently capped at 1,000,000. [TI statistics workflow](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/list-editor). |
| Regression | Partial | Weighted linear regression, correlation, R-squared and explicit full-precision storage to Y1 are implemented. Remaining: polynomial, logarithmic, exponential, power, logistic, sinusoidal, median-median and other models, residual lists, wider fit diagnostics and selectable graph destinations. TI's stated regression count and enumerated models do not agree; verify commands individually before claiming coverage. [TI regression specification](https://education.ti.com/en/products/calculators/graphing-calculators/ti-84-evo). |
| Statistical plots | Missing | Scatter, connected points, histogram, regular/modified box plots and normal probability plots; source-list selection, frequency handling and zoom-to-data. [TI plot specification](https://education.ti.com/en/products/calculators/graphing-calculators/ti-84-evo). |
| Probability distributions | Partial | Seventeen scalar commands cover normal, t, chi-square, F, binomial, Poisson and geometric density/mass and cumulative functions, with inverse normal, t and binomial. The physical Second+Vars menu supplies editable templates and argument help; draft persistence and all 17 ordinary evaluation routes have independent UI tests. Numerical review passed 8,266 double / 3,379 float sanitizer checks with 274 independent reference fixtures, including tails and extreme parameters within the documented tolerances. Remaining: list-valued forms/results, probability shading, extended invNorm tail tokens, parameter combinations beyond the tested evidence and on-board accuracy/latency verification. [TI distribution specification](https://education.ti.com/en/products/calculators/graphing-calculators/ti-84-evo). |
| Inferential statistics | Missing | All advertised tests/intervals and ANOVA; input modes for raw lists and summary data, alternative hypotheses, test statistics, degrees of freedom, p-values and confidence bounds. [TI inference workflow](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/list-editor). |
| Matrices | Missing | Typed matrix values/editor, dimensions, arithmetic, determinant, transpose, inverse, augmentation, echelon/reduced echelon, row operations and list conversions; singular and ill-conditioned input must have clear outcomes. [TI matrix specification](https://education.ti.com/en/products/calculators/graphing-calculators/ti-84-evo). |
| Numeric solver | Partial | A selected variable, stored parameters, finite bounds/guess and persisted drafts are supported. Independent tests cover ordinary/scaled nonlinear and extreme linear roots, exact repeated roots, reviewed false-success rejection and recoverable input/state. Remaining: residual/iteration diagnostics, stronger narrow/repeated/ill-conditioned-root handling, nearest-guess behavior, aggregate work limits and cancellation; this numerical search does not certify continuity or uniqueness. [TI numeric solver](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/numeric-solver). |
| Polynomial roots | Missing | Degrees 1–10, real/complex results, repeated roots, coefficient lists, solution lists and export to graphing. Verify residuals and scale-sensitive coefficients. [TI polynomial guide](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/poly-root-finder). |
| Linear system solver | Missing | Up to ten unknowns/equations, matrix import/export, unique/no/infinite solution classification and parameterized underdetermined results. [TI system solver](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/system-solver). |
| Finance | Missing | TVM variable editor with payment/compounding periods and begin/end timing; NPV, IRR, amortization, effective/nominal rates and date differences. Test cash-flow signs and zero interest. [TI finance guide](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/finance). |
| Programming | Missing | On-device Python and TI-BASIC editing/execution with file management, calculator access, interruptible execution and bounded resources. This requires a deliberate runtime and memory design; a handful of scripted commands does not fulfill either language. [TI Python](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/python), [TI-BASIC](https://education.ti.com/en/product-resources/eguides/eguide-84-evo/ti-basic). |
| Transfer, storage and accessories | Partial | Tether keys/framebuffer transport and versioned desktop session persistence exist. On-board storage, named objects, import/export, firmware update/recovery, data collection and supported accessory protocols need separate implementation and hardware evidence. [TI connectivity and accessories](https://education.ti.com/en/products/calculators/graphing-calculators/ti-84-evo). |

## Additional useful handheld functions

These are product proposals derived from the user's broader calculator goal,
not claims about the Evo: a searchable scientific-constant/unit-conversion
catalog; base 2/8/10/16 arithmetic with signed-width and bitwise tools; vectors;
dimensionally checked calculations; exact rational arithmetic where bounded;
reusable named formulas; a result detail view distinguishing approximation;
CSV exchange for list data; undo/redo; and accessible high-contrast settings.
Add these without making the primary calculation path harder to find.

## Implementation order and acceptance evidence

1. **Reliable foundation:** numerical correctness, honest menus, readable
   output, command help, clear errors, persistent state and key behavior.
   Run independent adversarial evaluator tests and visual key-sequence tests
   in both `double` and firmware-style `float` builds.
2. **Reusable data:** bounded typed lists/matrices and object storage, then
   descriptive statistics, regression, plots, distributions and inference.
   A first usable statistics screen is valuable progress; it does not close
   the wider statistics or capacity requirements.
3. **Graph and solver breadth:** additional graph modes, conics,
   inequalities, transformations, presentation modes and robust solvers.
   Include difficult curves, numerical residuals and rendered selection/
   trace evidence, not just nonempty framebuffer checks.
4. **Finance and programming:** usable editors and workflows backed by
   independently validated numeric/runtime behavior, persistence and
   interruption. Avoid separate emulator-only implementations.
5. **On-device completion:** rebuild from current core sources; record ELF
   flash/RAM sections, measured maximum stack, cold/warm graph timings,
   input-to-frame latency, idle/sleep behavior and current draw. Validate
   keypad, display, storage, USB and wake handling on connected hardware.

For every advertised feature, closure needs a callable operation, an obvious
key/menu route, correct reusable output, boundary/error handling, persistence
where appropriate, float/double evidence, rendered usage tests, and an
independent review. Efficiency must be evaluated against numerical fidelity:
a firmware build configured with `float` cannot substantiate a 14-digit
accuracy claim. Hardware-only gates may wait for the microcontroller; portable gaps
remain actionable in the meantime.
