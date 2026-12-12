# Variables, Euler's constant and scientific notation

Use uppercase `A` through `Z` for stored variables. For example, enter
`5`, Store, Alpha, Sin, Enter to store `5` in `E`; Alpha+Sin is the physical
letter `E`. A desktop `E` key also enters that variable. Evaluating `E` now
returns the stored value, including its imaginary part if it is complex.

Standalone lowercase `e` is Euler's number, and lowercase `i` is the imaginary
unit. The constant key (`2ND`, Divide, or desktop `Alt+E`) and the Catalog's
`e` entry insert lowercase `e`. Mathematical rendering uses dedicated italic
𝑒 and 𝑖 glyphs at both sizes; `pi` displays as π. Ordinary words keep upright
letters and their actual case. `E+e`, fractions and exponents show the
distinction without changing saved expression text. See the [font](font.md).

```
5->E
E+e              approximately 7.718281828
2*E+1            11
2*e*3            approximately 16.30969097
```

As before, a complete numeric literal can use either `e` or `E` before its
scientific exponent: `1e3` and `1E3` are both `1000`. This numeric grammar
takes precedence over implicit multiplication. For example, `2E+1` is `20`,
regardless of the stored value of `E`. Use explicit `*` when multiplying
numbers and either `E` or `e`. This change does not rewrite typed expressions
or introduce a new exponent key. In Window, Solver bound/guess and other
short numeric fields, the existing constant/exponent key still inserts the
uppercase `E` exponent marker.

## Local variables and saved work

The same distinction applies to compiled graph expressions and local
variables used by numerical commands:

```
nDeriv(E,E,2)          1
nDeriv(E*E,E,2,.01)    approximately 4
fnInt(E,E,0,1)         approximately 0.5
sum(E,E,1,3)           6
fMin((E-2)^2,E,-5,5)   approximately 2
```

Local sampling temporarily overrides stored `E`; it does not overwrite the
stored value. A lowercase `e` in the sampled body remains the constant.
Successful calculations update `Ans` in the usual way. Failed calculations
retain the existing transactional variable, answer and random-state behavior.

Assignment targets and numerical variable-name arguments retain their existing
case normalization: `5->e` or `e=5` writes the uppercase `E` slot, and a
numerical variable-name argument `e` selects that slot. Neither changes the
meaning of lowercase `e` in the expression body. Prefer uppercase variable
names throughout to make intent clear; lowercase `i` targets behave the same
way with the `I` variable.

Session version 1 already stores all 26 variables, so the record format is
unchanged. Existing stored `E` values are usable after restart. A previously
saved expression containing standalone uppercase `E` now reads that variable
or reports the usual unset-variable error. Older code incorrectly treated it
as Euler's constant. Saved lowercase `e` and complete scientific literals keep
their meaning.
