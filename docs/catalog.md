# Searchable command Catalog

Press `2ND`, then `0` to open Catalog. On the desktop keyboard, use `Tab`,
then `0`. The list contains 68 named scalar commands and constants in
case-insensitive alphabetical order, followed by factorial and six comparison
operators. The selected command shows its syntax and a short explanation.

The alphabetical list, automatic alpha letters and insertion into the current
screen follow the [TI Catalog convention](https://education.ti.com/html/webhelp/eg_ti84plusce/en/Subsystems/e-guide_ref84plus_en/content/m_cshfunctions/m_browsecathelp84plusce.HTML).
This implementation adds a name filter: each letter extends the search rather
than jumping to a single initial letter. It lists the commands currently
supported by this core, not the full TI-84 command set.

## Find and insert a command

- Type a name or part of a name. Matching ignores case. Physical keys use
  their alpha letters automatically while Catalog is open; desktop `A`–`Z`
  keys also type the query. For example, `NORMAL` shows `normalcdf(` and
  `normalpdf(`; `NORM` also finds `invNorm(` and `randNorm(`.
- Use `2ND` before a digit to bypass a physical key's alpha letter. Search
  `CHI`, `2ND`, `2`, `CDF` to find `chi2cdf(`. `2ND`, `0` always resets the
  Catalog to its full list. The query holds at most 16 letters or digits.
- Up/Down move through matches and wrap at either end. Left/Right move nine
  matches at a time, stopping at the first or last match.
- Delete or Backspace removes the last query character. Clear cancels and
  returns to the previous screen, preserving its expression and cursor.
- Enter inserts the selected template. With no matches, Enter changes
  nothing. If the complete template will not fit, Catalog remains open and
  displays `Expression full; CLEAR to edit`.

For example, search `NORMAL`, press Down, then Enter. The template
`normalpdf(,0,1)` has the cursor in its first argument. Type `0` and press
Enter to evaluate the standard normal density at zero. The inserted mean and
standard deviation are editable defaults.

Catalog inserts into the active Home expression, Y= equation, Statistics list
cell draft, or Solver equation. Other screens use the Home editor, as the
existing math menus do. A full Statistics list's insertion row reports that a
cell must be selected before opening a menu. `2ND MATH` and `2ND VARS` switch
to TEST or DISTR while retaining the original editor. Global screen keys such
as Home, Y=, Graph, Mode and Stat still navigate; the unshifted MATH key instead
types its alpha letter `A` in Catalog.

## Coverage and state

Entries include ordinary and inverse trigonometry, six real
[hyperbolic functions](hyperbolic.md), logarithms, roots, scalar
integer and complex helpers, combinations/permutations, random scalars,
[distributions](distributions.md), [piecewise and Boolean operations](piecewise.md),
[integration](calculus.md), [derivatives](derivatives.md), [local extrema](extrema.md),
finite sums, and `Ans`, `pi`, `e`, and imaginary `i`. Comparisons can also be
found by words such as `equal`, `greater`, or `less`; factorial by `factorial`.
The list uses canonical spellings rather than duplicating parser aliases.

List/matrix commands, unsupported conversion placeholders, and the legacy
scalar `randIntNoRep` implementation are excluded. Catalog does not add a
nonrepeating list generator or change existing numerical behavior. Signatures
and limits remain those of the underlying commands. Lowercase `i` inserts the
imaginary unit; uppercase `I` entered in an expression is a stored variable.
Likewise, the constant `e` has a lowercase mathematical glyph; uppercase `E`
is a stored or local variable. Complete scientific literals still use either
case. See [variables and scientific notation](variables.md).

Browsing, searching and inserting a template do not evaluate it or change
variables, `Ans`, or random state. Search and selection are transient. Saving
while Catalog is open preserves the original editor and draft; restart returns
there with the same session format. The existing shared insertion path places
and scrolls the expression cursor after a successful paste.

The core uses a constant command table, a 17-byte query buffer and one byte
per matching entry, with bounded scans and no heap allocation. The search
insertion mark is steady, so an idle Catalog has no periodic redraw deadline.
All input remains on the existing semantic-key API and fixed 320x240 display;
no platform key or physical key rectangle was added.
