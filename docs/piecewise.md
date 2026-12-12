# Piecewise expressions and tests

Press `2ND`, then `MATH` to open **TEST**. On the desktop, use `Tab`, then
`F8`. The TEST tab inserts `==`, `!=`, `>`, `>=`, `<`, or `<=`. Right opens
LOGIC for `and`, `or`, `xor`, and `not(`. Selection-specific help explains
each command. Templates insert into Home, Y=, statistics cells, and the Solver
equation using the existing keys. Clear returns to the pending editor.

Use `==` for equality. A single `=` retains the calculator's assignment form,
such as `A=3`; `3->A` also stores a value. The Numeric Solver still accepts
`X^2=2` as an equation. Its equation separator ignores comparison operators.

## Piecewise selection

Open `MATH` and select `B:piecewise(`. The initial template has two value/test
pairs. Fill each slot, using Right to move across an existing comma:

```
piecewise(1/X,X!=0,0,1)
```

At `X=0`, this returns zero without evaluating `1/X`. At other values of `X`,
it returns the reciprocal. This works in ordinary calculations and graphs.

The general form is `piecewise(value,test,...[,default])`. It accepts one to
five value/test pairs and an optional final default value. Tests run in source
order. The first nonzero real test selects its value, even if later tests
would also be true. If no test is true, the default runs; omitting a default
in that case produces `DOMAIN`. For example, `piecewise(-X,X<0,X)` selects
`-X` for a negative `X` and otherwise uses `X`.

Only the selected value is evaluated, and later tests are skipped. An error in
the selected value is reported rather than trying another branch. A selected
value may be complex. Tests must be finite real values: zero, including
negative zero, is false; any nonzero value, including a subnormal, is true.
Even a very small nonzero imaginary component is rejected.

Every branch must have valid syntax and satisfy special-function policy rules,
including inactive branches. In particular, nested `fnInt`, `nDeriv`, `fMin`
and `fMax` calls
must have pure sampled expressions as described in
[numerical integration](calculus.md), [numerical derivatives](derivatives.md)
and [local extrema](extrema.md). Validation
does not resolve variables or evaluate numbers and functions in inactive
branches, so an unused undefined variable, overflowing literal, or domain
error does not prevent the selected branch from producing a value.
Syntax validation shares the work and recursion limits, so those limits can
still reject a deeply nested expression before branch selection.

Assignments are not allowed anywhere inside piecewise arguments. Use `==` to
compare, and store the returned value with an outer assignment such as
`A=piecewise(-X,X<0,X)` or `piecewise(-X,X<0,X)->A`. Variables, `Ans`, and
random-generator state are committed only if the complete calculation succeeds.

Like the existing numerical functions, piecewise calls run before surrounding
arithmetic. Consequently, a random draw inside `piecewise` happens before a
draw elsewhere in that arithmetic expression. Store a random value in a
variable first when a calculation depends on draw order.

## Comparison and Boolean rules

Equality and inequality compare real and imaginary components exactly, with
no tolerance. Ordered comparisons require real values. `and`, `or`, `xor`,
and `not` require real operands and return exactly `1` or `0`.

Arithmetic binds before comparisons. All comparisons share one precedence
level and associate from left to right. `and` follows comparisons; `or` and
`xor` share the lowest level and associate from left to right. Parentheses
make a different grouping explicit. Write `0<X and X<1` for an interval;
`0<X<1` is a sequence of ordinary comparisons.

Both operands of `and`, `or`, and `xor` are evaluated. Use `piecewise` when a
condition must prevent a domain error, such as division by zero. Word operators
need boundaries between identifiers; menu insertion supplies spaces.

## Scope and limits

Expressions retain the 95-character input limit and the shared evaluation
work and recursion limits. Expansion of selected values must also fit the fixed
expression buffer; a dense expression can report `TOO LONG` and need a stored
intermediate value. Piecewise graphs use the ordinary evaluation path
when the compiled arithmetic path cannot represent their conditional branches.
Host tests do not establish RP2350 graph timing.

`tests/piecewise_tests.cpp` passed 466 checks per precision. The independent
`tests/piecewise_review_tests.cpp` passed 14,635 per precision, covering branch
selection, complex values, subnormals, errors, random state, cached evaluation,
and nested variable scopes. `tests/piecewise_ui_review_tests.cpp` passed 2,509
behavioral checks per precision plus 30 screenshot checks in double. All used
address, undefined-behavior, and float-cast-overflow sanitizers. Reviewed frames
include menu help, long editors, graphs, Solver use, and error recovery.

The existing TI-style Math route and first-matching-piece behavior are informed
by the [TI piecewise guide](https://education.ti.com/html/webhelp/EG_TI84PlusCEOLC/EN/Content/EG_GSGuide/M_Graphs/GPH_UsePieceFunc.HTML).
The flat argument syntax, optional default, `==` spelling, and explicit lazy
evaluation rules above are this calculator's contract. They are not a claim
of complete Evo syntax or feature compatibility.
