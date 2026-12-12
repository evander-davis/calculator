# Local minimum and maximum locations

Open `MATH`, `6:fMin(` or `7:fMax(` and fill the expression, variable, lower
bound and upper bound. Right moves across the template's commas. Add a fifth
comma-separated argument before the closing parenthesis to choose a tolerance.

```
fMin((X-2)^2+7,X,0,4)
fMax(7-(X-2)^2,X,0,4,.001)
```

Both examples return a location near `2`; the objective's value there is `7`.
The command returns the location. The optional tolerance and default `1e-5`
follow the [TI argument convention](https://education.ti.com/en/customer-support/knowledge-base/ti-83-84-plus-family/product-usage/34847)
and [TI guidebook default](https://education.ti.com/html/eguides/discontinued/graphing/EN/TI-84Plus-C-Guidebook_EN.pdf).
The detailed convergence policy below is specific to this calculator.

## Accuracy and bounded search

Tolerance is an absolute uncertainty in the returned variable, not an error
allowance for the function value. An interior search must contract its local
bracket to a span no greater than that tolerance. The requested tolerance is
not automatically increased by a relative or machine-precision floor. An
interior bracket that runs out of distinct representable coordinates before
meeting the request produces `NO CONVERGE`.

The original endpoints are also candidates. A sampled original endpoint can
be returned exactly after a finite one-sided local check, even when the full
interval is too wide to meet the interior-bracket target. If the original
bounds are adjacent representable values, the better sampled endpoint is
selected. This is a constrained endpoint estimate over the representable
interval, not a claim of finer continuous localization between those bounds.

The result is always a coordinate at which the function was evaluated. The
search combines safeguarded parabolic proposals with golden-section steps and
uses overflow-safe coordinate and objective comparisons. A small final local
check looks for unresolved improvement toward pole-like behavior; it cannot
prove continuity. Rounding allowances in these function-value diagnostics do
not enlarge the requested position tolerance. Constant and flat-bottom
objectives have no unique location; a result can be any qualifying point in
the flat region. The method is informed by the [Netlib minimization
description](https://netlib.org/fmm/fmin.f), with local bounds and diagnostics
specific to this fixed-storage implementation.

Each call permits at most 257 samples and shares the evaluator's 100,000-unit
work allowance and twelve-frame depth limit. There is no recursive search or
heap allocation. Unresolved local convergence or sampling capacity produces
`NO CONVERGE`; shared work and depth failures retain `WORK LIMIT` and `STACK`.

## Inputs and state

Bounds must be finite and exactly real, with the lower bound strictly below
the upper bound. Tolerance must be finite, exactly real and positive. Bounds
and tolerance are evaluated once; other stored variables remain parameters.

The sampled expression must be pure. Assignments and random generators are
rejected before sampling, including in inactive branches and nested numerical
arguments. A successful outer assignment or store of the returned location
is allowed. Failed complete calculations preserve variables, `Ans` and random
state, and the editable draft remains available for correction.

Sampled values, including the original endpoints, must be finite and exactly
real. A callback error propagates immediately; the search does not skip an
invalid point and continue with a partial domain.

## Local-search limitations

A bracketed search is intended for a finite, continuous function with one
relevant minimum or maximum in the chosen interval. Narrow the bounds to the
feature of interest. A successful local search is not a certificate of the
global optimum of a multimodal expression. Finite samples also cannot exclude
every hidden discontinuity, singularity or narrow feature.

Rounding, quantized flat regions and ill-conditioned objectives can obscure
the extremum's location. A nested numerical command samples the values returned
by its inner command; uncertainty is not propagated symbolically. Device
latency and maximum stack use still require RP2350 measurements.
