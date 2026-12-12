# Numerical derivatives

Open `MATH`, `8:nDeriv(` and fill the expression, variable and point. Right
moves across the template's commas. Add a fourth comma-separated argument
before the closing parenthesis to choose a fixed sampling step.

```
nDeriv(X^3,X,5)
nDeriv(X^3,X,5,.01)
```

The first form refines an estimate toward `75`. The second retains the fixed
symmetric secant estimate, approximately `75.0001`. The optional step is a
sampling distance, not an error tolerance. This distinction follows the
[TI step convention](https://education.ti.com/html/t3_free_courses/calculus84_online/mod10/mod10_lesson1.html)
and [description of the symmetric difference](https://education.ti.com/en/customer-support/knowledge-base/ti-83-84-plus-family/product-usage/21911).
Automatic refinement in the three-argument form is this calculator's policy;
it is not a claim to reproduce TI's fixed default-step algorithm.

## Automatic and fixed-step estimates

Without a step argument, the initial absolute sampling radius is `0.001`.
The algorithm can increase it to obtain useful representable differences or
reduce roundoff, and decrease it to resolve curvature and domain boundaries.
The method compares successively refined estimates and one-sided estimates
around the requested point. A successful adaptive result meets an estimated
absolute error target of `max(tau, tau * abs(result))`, where `tau` is `1e-8`
for double builds and `1e-3` for float builds. Final result rounding counts
against that allowance. It is an estimate based on samples, not a proof for
an arbitrary expression.

With a fourth argument, the step must be finite, exactly real and positive.
The returned estimate uses the original samples on either side of the point,
with their actual representable separation. The method still checks the
center and refines additional samples for local consistency; it does not
replace the requested secant with the adaptive result. The adaptive accuracy
target therefore does not describe this fixed-step result. A coarse step can
produce a value that differs considerably from the limiting derivative.
An explicit step that cannot produce distinct finite endpoints gives
`NO CONVERGE`.

The angle setting applies to the expression. For example, `nDeriv(sin(X),X,0)`
approximates `1` in radians and `pi/180` in degrees. The command differentiates
with respect to the numerical units used by that expression.

## Domains and state

The point and optional step are evaluated once. The sampled expression must
be a fixed, finite real function: assignments and random generators anywhere
inside it are rejected before sampling, including in inactive nested branches.
Other stored variables remain parameters. Outer assignments and stores of a
successful result are supported.

The function is evaluated at the requested point first. A center error, such
as `1/X` at zero, propagates immediately. Every nonzero imaginary component is
rejected. Numerical differentiation here requires a real neighborhood on both
sides; one-sided endpoint derivatives are not provided.

Automatic probes may initially cross a nearby domain boundary. The algorithm
can shrink and retry an off-center `DOMAIN`, `DIV ZERO` or `OVERFLOW` result;
each failed probe still consumes the sample allowance. This lets a valid
interior derivative, such as `sqrt(X)` at a small positive point, find a local
stencil. If no valid stencil is found, the last such error is returned. The
original endpoints of an explicit fixed step never receive this retry policy.
Work, recursion, syntax, unknown-variable and assignment errors are never
suppressed. Failed complete calculations preserve variables, `Ans` and random
state, and editable drafts remain available for correction.

## Bounded work and limitations

Each derivative permits at most 65 samples, including center and failed
probes. Nested calls share fixed scratch storage, the evaluator's 100,000-unit
work allowance and its twelve-frame depth limit. No heap or recursive step
refinement is used. Unresolved accuracy, incompatible one-sided estimates,
exhausted sample/storage capacity or collapsed coordinates produce
`NO CONVERGE`; the shared limits retain `WORK LIMIT` and `STACK`.

Scaled differences and actual sample coordinates avoid avoidable overflow
and cancellation. Refinement and an additional sample spacing help expose
simple aliasing, but finite samples cannot establish differentiability or
exclude every hidden oscillation or discontinuity. The reviewed cusp checks
are not a general symbolic differentiability test. Large offsets that erase
changes in the function, severe conditioning and nonsmooth expressions can
remain unresolved. On-device latency and stack use still require RP2350
measurements.

A surrounding numerical command samples the returned derivative estimate;
error estimates are not propagated symbolically through the expression.
For example, integrating an adaptive float derivative with a tolerance much
tighter than its derivative accuracy can produce `NO CONVERGE`. Choose an
outer tolerance consistent with the precision of the sampled calculation.

The finite-difference and error-estimation approach is informed by
[NIST's numerical differentiation formulas](https://dlmf.nist.gov/3.4) and
[GSL's numerical differentiation documentation](https://www.gnu.org/software/gsl/doc/html/diff.html).
The portable implementation does not depend on GSL.
