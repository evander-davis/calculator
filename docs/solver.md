# Numeric Solver

Open `MATH` and select `C:Numeric Solver`. Enter either an expression that
should equal zero, such as `X^2-2`, or an equation such as `X^2=2`.
Up/Down select the equation, variable, lower bound, upper bound, and guess.
Enter solves. Clear returns to Home. Math and DISTR templates insert into
the selected equation field.

The selected variable can be any letter; other stored variables remain
parameters. A successful calculation stores the result in that variable and
`Ans`. Bounds and guess must be finite and real. Reversed bounds are ordered
automatically; equal bounds are rejected. An exact evaluated zero at the
supplied in-range guess takes precedence over the scan.

The solver scans 64 intervals and refines sign changes with at most 96
bisections. Interpolation normalizes before multiplying large spans and
handles finite endpoints whose difference would overflow. Undefined samples
break the current bracket instead of joining values across a domain gap.
For a nonzero evaluated residual, a bracket must reach adjacent representable
coordinates with a substantially reduced residual and continuing local residual
reduction. Interval width or iteration count alone never establishes success.
This rejects the reviewed
poles and observable sign jumps. Residual comparisons use ratios so multiplying
an equation by a small or large constant does not impose an absolute tolerance.

A bounded secant fallback accepts an evaluated zero. It does not declare a
nonzero constant or the best sampled near-zero value to be a root. Any nonzero
imaginary residual is rejected. Failure leaves `Ans`, variables, and editable
inputs unchanged and reports `NO CONVERGENCE`, `BAD BOUND`, or `NO EQUATION`.
Editing an equation, bound, guess, or selected variable clears its old result;
cursor movement and canceled menus preserve a still-valid result.

## Current limits and evidence

This is a numerical search, not a proof of existence, uniqueness, or continuity.
A finite scan can miss narrow or repeated roots. A repeated root without a
representable evaluated zero, an ill-conditioned root, or a discontinuity
smaller than the selected precision can require different bounds/guess or
remain unresolved. The solver does not yet show the final residual, provide
an iteration trace, or guarantee the root nearest a non-exact guess.

Each expression evaluation retains its own work limit; an aggregate solver
work deadline and cancellation remain future work. Host tests do not establish
RP2350 execution time or peak stack usage.

`tests/solver_review_tests.cpp` independently covers constant/nonreal false
roots, poles and sign jumps, ordinary/scaled nonlinear roots, tiny and huge
linear roots, exact repeated roots, parameters, persisted bounds, rollback,
and result invalidation. `tests/visual_verifier.cpp` captures solved, edited,
and recomputed screens using the public key API.
