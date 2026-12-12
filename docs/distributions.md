# Probability distributions

Press `2ND`, then `VARS` to open **DISTR**. On the desktop keyboard, use `Tab`,
then `F9`. Left and Right select the Continuous and Discrete tabs. Up and Down
select a command and show its argument order and meaning. Enter or the displayed
digit inserts a template at the current cursor. Clear returns to the editor.
The physical and emulated key positions are unchanged.

Templates work in Home, Y=, a statistics list entry, and the Solver equation.
Normal templates include editable mean `0` and standard deviation `1`.
Fill the first argument, then use Right to move past each existing comma.
For example, `invBinom(.95,30,.5)` returns `19`: the smallest number of
successes whose cumulative probability is at least `.95`.
The argument order follows the [TI inverse-command reference](https://education.ti.com/html/eguides/graphing/84PlusCEPy/EN/content/eg_84ref/m_appxa/aa_appxa_i.HTML).

## Scalar commands

Function names are case-insensitive. Brackets below indicate optional trailing
arguments; do not type the brackets. `df` means degrees of freedom, and `p`
is the probability of success on one trial.

| Function | Meaning |
| --- | --- |
| `normalpdf(x[,mean[,sd]])` | Normal density at `x`; default mean 0 and sd 1 |
| `normalcdf(low,high[,mean[,sd]])` | Normal probability between the bounds |
| `invNorm(area[,mean[,sd]])` | Normal quantile with `area` to its left |
| `tpdf(x,df)` | Student t density |
| `tcdf(low,high,df)` | Student t probability between the bounds |
| `invT(area,df)` | Student t quantile with `area` to its left |
| `chi2pdf(x,df)` | Chi-square density |
| `chi2cdf(low,high,df)` | Chi-square probability between the bounds |
| `Fpdf(x,df1,df2)` | F density; numerator df followed by denominator df |
| `Fcdf(low,high,df1,df2)` | F probability between the bounds |
| `binompdf(trials,p,k)` | Probability of exactly `k` successes |
| `binomcdf(trials,p,k)` | Probability of at most `floor(k)` successes |
| `invBinom(area,trials,p)` | Smallest count whose binomial CDF reaches `area` |
| `poissonpdf(mean,k)` | Probability of exactly `k` events |
| `poissoncdf(mean,k)` | Probability of at most `floor(k)` events |
| `geometpdf(p,k)` | Probability that the first success occurs on trial `k` |
| `geometcdf(p,k)` | Probability of a first success by trial `floor(k)` |

Normal standard deviations, degrees of freedom, and Poisson means must be
positive. Binomial trial counts must be positive integers. Success
probabilities and inverse areas must be in `[0,1]`. Geometric trial numbering
starts at 1. Discrete PDF counts must be integers; continuous CDF bounds must
be ordered. All arguments must be finite and real. Probability outside a
distribution's support is zero, or one for a CDF above its support.

The calculator reports `OVERFLOW` for infinite normal/t quantiles at area 0
or 1 and for an infinite endpoint density. Probabilities too small for
`CalcReal` round to zero. Invalid parameters produce `DOMAIN`. Failed
calculations preserve variables, Ans, and random-generator state.

## Implementation and current limits

`src/core/distributions.cpp` is shared by ordinary expressions and compiled
graph expressions. Its working calculations use binary64 even in a float
build; inputs and final results retain the selected `CalcReal` precision.
It uses scalar storage, fixed iteration limits, and the evaluator's shared
work allowance. Exhausting that allowance produces `WORK LIMIT`; failing to
converge within a numerical loop's bound produces `NO CONVERGE`.
Extremely small mixed F degrees of freedom can also report `NO CONVERGE`
when the reduced shape parameters cannot be represented safely. This preserves
an explicit failure instead of returning an incorrect probability.

Incomplete beta and gamma calculations retain both probability tails in
logarithmic form. Interval quadrature uses appropriate transformed coordinates
for small shape parameters as well as narrow intervals, avoiding subtraction
of nearly equal CDFs. Formula references include the
[NIST incomplete beta identities and continued fraction](https://dlmf.nist.gov/8.17)
and [incomplete gamma series](https://dlmf.nist.gov/8.7).
Bounded adaptive refinement checks interval estimates. A small-shape beta
power series and stable log-gamma increments preserve F probabilities at the
lower support and t quantiles adjacent to the median.
Small-shape formulas preserve representable t, chi-square, and F densities and
interval probabilities when dividing a degree of freedom by two would underflow.
Inverse binomial compares the same scalar CDF the calculator returns, including
exact fair-coin thresholds for trial counts up to 53, without a tolerance that
would merge adjacent probability inputs.

Binomial trials and Poisson event counts are limited to `2^53-1`, where adjacent
integer counts remain distinguishable in the working format. Inverse binomial
results must also be exactly representable in `CalcReal`; an unrepresentable
count reports `OVERFLOW` rather than silently rounding to another count.
Very difficult parameter combinations can reach the convergence or work limit.
Host checks do not establish response times on the RP2350.

These are the 17 scalar distribution commands. List-valued arguments/results,
the omitted-count binomial list forms, shading commands, and the `LEFT`,
`CENTER`, and `RIGHT` tail tokens of TI's extended `invNorm` are still missing.
There is no claim of complete distribution-menu or Evo feature parity.

Numerical regression and independent oracle tests live in
`tests/distribution_tests.cpp` and `tests/distribution_review_tests.cpp`.
The independent suite passed 8,266 double and 3,379 float sanitizer checks,
including 274 independently derived fixtures, inverse thresholds, work limits,
transactional errors, extreme parameters, and cancellation boundaries. This
bounded corpus does not establish accuracy over every finite parameter set.
Actual-key UI tests and deterministic screenshots cover menu selection,
argument entry, calculator evaluation, and editor recovery.
