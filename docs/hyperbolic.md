# Hyperbolic functions

Open [Catalog](catalog.md) with `2ND`, then `0`, and search for a command.
Searching `SINH`, `COSH`, or `TANH` shows its inverse first; press Down to
select the forward function. Enter inserts a template with the cursor inside
the argument. Search `ASINH`, `ACOSH`, or `ATANH` to select an inverse directly.
The same templates work in Home, Y=, a Statistics cell, or the Solver equation.

| Command | Meaning | Real input domain | Example |
| --- | --- | --- | --- |
| `sinh(x)` | Hyperbolic sine | Any finite real number | `sinh(1)` = 1.175201194 |
| `cosh(x)` | Hyperbolic cosine | Any finite real number | `cosh(0)` = 1 |
| `tanh(x)` | Hyperbolic tangent | Any finite real number | `tanh(1)` = 0.761594156 |
| `asinh(x)` | Inverse hyperbolic sine | Any finite real number | `asinh(1)` = 0.881373587 |
| `acosh(x)` | Inverse hyperbolic cosine | `x >= 1` | `acosh(2)` = 1.316957897 |
| `atanh(x)` | Inverse hyperbolic tangent | `-1 < x < 1` | `atanh(.5)` = 0.549306144 |

All six take exactly one scalar argument and give the same result in RAD and
DEG modes. These are hyperbolic functions, so ordinary angle conversion does
not apply. TI documents the same angle-mode convention in its
[function-scaling reference](https://education.ti.com/en/customer-support/knowledge-base/ti-83-84-plus-family/general-information/11782).
Function spelling is case-insensitive. This project's `asinh`, `acosh`, and
`atanh` correspond to the inverse functions written with a superscript minus
one in [TI's hyperbolic Catalog guide](https://education.ti.com/html/webhelp/EG_TI84PlusCE/UK/Subsystems/eg_ti84plusce_ref/content/m_cshfunctions/m_hyperbolicfunc.HTML).

Inputs with any nonzero imaginary component report `DOMAIN`, even when that
component is very small. `acosh` below one and `atanh` at or outside either
endpoint also report `DOMAIN`. An argument expression's own error propagates.
A valid finite input whose result exceeds the selected precision reports
`OVERFLOW`; large positive or negative `sinh`/`cosh` inputs can do this.
`tanh` approaches plus or minus one without overflowing, and may round to
those endpoints. Representable tiny results are retained.

These are pure scalar functions and can be used inside `fnInt`, `nDeriv`,
`fMin`, `fMax`, `sum`, and `piecewise`. The enclosing command retains its own
domain, work, and convergence limits. As with other expressions, a failed
calculation preserves variables, `Ans`, and random state. Drafts and history
use the existing session format.

The shared evaluator uses standard real math-library functions with explicit
domain and result checks. Generic, cached, and compiled evaluation share the
same operation; it adds no numerical scratch arena or runtime allocation.
Lists as expression arguments and complex continuations are not implemented.
Host verification and RP2350 cross-builds do not establish device accuracy or
latency; those still require hardware measurements.
