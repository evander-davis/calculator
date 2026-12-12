# Numerical integration

Open `MATH` and select `9:fnInt(`. The template has four fields: expression,
variable, lower bound, and upper bound. Fill a field, then use Right to cross
the existing comma. A fifth comma-separated argument can request a tolerance.

```
fnInt(X^2,X,0,1)
fnInt(1/X,X,1,2,1e-9)
```

These approximate `1/3` and `ln(2)`, respectively. The result can be recalled
through `Ans`, stored, used in a list cell, or included in a graph or Solver
expression. Other stored variables act as parameters.

## Bounds, tolerance and domains

The command accepts `fnInt(expr,var,low,high[,tol])`. Bounds must be finite and
exactly real. Reversing the bounds reverses the sign of the result. Equal
bounds return zero after syntax, policy, bound and tolerance validation,
without evaluating the integrand's domains or reading its variable values.

The default tolerance is `1e-5`, following the
[TI fnInt reference](https://education.ti.com/en/customer-support/knowledge-base/ti-83-84-plus-family/product-usage/13341).
An explicit tolerance must be finite, exactly real and positive. This
implementation accepts a result when its estimated absolute error is at most
`max(tol, tol * abs(result))`. That absolute/relative formula is our stated
policy; TI's public reference does not specify it. A tiny integral requiring
relative accuracy needs a correspondingly small tolerance. Results are still
computed with scaled arithmetic; small magnitude alone never substitutes zero.

Interior sample points allow some endpoint-integrable functions, such as
`1/sqrt(X)` on `[0,1]`, to converge without evaluating the undefined endpoint.
When adjacent bounds leave no representable interior point, endpoint samples
can resolve a constant panel; differing values produce `NO CONVERGE`.
The command does not support infinite limits or Cauchy principal values.
Errors at sampled points propagate to the caller. A nonzero imaginary
component is rejected even if it is extremely small.

## Integrands and state

An integrand must describe a fixed function of its variable and stored
parameters. Assignments and random-generating functions are rejected anywhere
inside it, including nested calls. These rules are checked without executing
the integrand; an inactive branch cannot hide an invalid integrand policy.
Stores produce `ASSIGN`; random generators produce `DOMAIN`. To integrate a
function with a randomly chosen parameter, draw and store that parameter first.

Bounds and tolerance are evaluated once. Existing `sum` assignment and random
behavior is unchanged. A failed complete calculation preserves variables,
`Ans`, and random-generator state. Nested integrations retain outer sampling
variables and return their workspace on every success or failure.

## Algorithm and limits

The portable integrator uses an embedded 15/7-point Gauss–Kronrod rule and
refines the panel with the largest estimated error. Normalized binary scaling
preserves finite results when an ordinary interval difference, weighted sum,
or width-times-height intermediate would overflow or underflow. The error
estimate accounts for sample magnitudes and variation.

All nested integrations share 128 fixed panel slots. Each integral permits at
most 4,095 new sample evaluations and also consumes the evaluator's shared
100,000-unit work allowance and twelve-frame recursion limit. No heap or
recursive interval subdivision is used. Panel/sample exhaustion, stalled
refinement or inadequate representable coordinates produce `NO CONVERGE`;
the shared limits produce `WORK LIMIT` or `STACK`. An accepted result outside
`CalcReal` range produces `OVERFLOW`. Final rounding to `CalcReal` also counts
against the error allowance; an unachievable tolerance is not silently relaxed.

An embedded error estimate is not a proof for arbitrary expressions. A
sufficiently narrow unsampled feature can defeat any finite sampling rule.
Split an integral at known breakpoints to give each smooth interval its own
sampling and error estimate.
Difficult oscillations, singularities, cancellation and conditioning can
require different bounds/tolerance or remain unresolved. Host verification
does not establish RP2350 response times or peak stack use.

The numerical method follows the
[QUADPACK 15-point rule](https://www.netlib.org/quadpack/dqk15.f),
[adaptive driver principles](https://www.netlib.org/quadpack/dqage.f), and
[NIST quadrature background](https://dlmf.nist.gov/3.5).

## Other numerical commands

The shared real-value adapters preserve underlying errors and reject all
nonzero imaginary components. This also applies to `sum`, `fMin` and `fMax`.
The separate [derivative implementation](derivatives.md) adds automatic
refinement, a fixed-step option and center/one-sided checks. The
[extremum search](extrema.md) adds optional position tolerance, endpoint
sampling and local convergence checks. Summation retains its existing algorithm.
