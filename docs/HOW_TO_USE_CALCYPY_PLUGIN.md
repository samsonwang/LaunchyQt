# How to use the CalcyPy plugin

**CalcyPy** turns Launchy's input box into a calculator. Type an expression
(`2^10`, `sqrt(2)`, `log(100)`) and the answer appears in the result list, mixed in with
your programs, together with the same number written in other bases.

This guide is for people who just want to calculate something. It lists every function
the plugin accepts, exactly as the plugin accepts it.

---

## Before you start

CalcyPy is one of the Python plugins and ships with LaunchyQt — there is nothing extra
to download. The bundled Python runtime is part of the release; you do not need a
Python installation of your own.

If no result appears when you type arithmetic, check **Options → Plugins** and make sure
**CalcyPy** is ticked.

---

## Typing an expression

Just type into Launchy's input box. As soon as what you have typed is a complete
expression, the results show up:

| Type this | You get |
|-----------|---------|
| `1+2` | `3`, `0x0003`, `0000003`, `0000 0000 0000 0011`, `3 B` |
| `2^10` | `1024`, `0x0400`, `0002000`, `0000 0100 0000 0000`, `1 KB` |
| `10/4` | `2.5` |
| `sqrt(2)` | `1.414` |
| `sin(pi/2)` | `1` and the base/size rows |
| `255` | `255`, `0x00ff`, `0000377`, `0000 0000 1111 1111`, `255 B` |
| `65535` | `65535`, `0xffff`, `0177777`, `1111 1111 1111 1111`, `63 KB 1023 B` |
| `3-5` | `-2`, `0xfffe`, `0177776`, `1111 1111 1111 1110` (two's complement, no size row) |

Half-typed expressions (`3+`, `sqrt(`) simply show nothing while you keep typing — they
are not errors, they are just not finished yet.

Press **Enter** on a result to copy that number to the clipboard (see
*Use Enter key to copy* below). Each row copies its own text, so picking the `0x00ff` row
gives you `0x00ff`, not `255`.

---

## The expression language

### Numbers

| You can write | Example | Note |
|---------------|---------|------|
| Integers | `42` | |
| Decimals | `3.14`, `.5` | digits are required **after** the dot — `5.` is rejected |
| Locale formatting | `1,234` | the group separator and decimal point are converted according to your settings/locale *before* parsing, so thousands separators are fine |

These are **not** accepted, because they are not in the plugin's allowed character set:

| Not accepted | Why / what to do instead |
|--------------|--------------------------|
| `1e3`, `2.5e-4` | scientific notation is not supported — write the digits out (`1000`, `0.00025`), and raise *Decimal output precision* for small values |
| `0x10`, `0b1010`, `010` | source-code style literals are not supported; type decimal and read the hex/oct/bin rows |
| `5!` | no factorial operator — use `factorial(5)` |
| `2(3)` | no implicit multiplication — write `2*(3)` |

### Operators

| Operator | Meaning | Example | Result |
|----------|---------|---------|--------|
| `+` `-` `*` `/` | usual arithmetic | `10/4` | `2.5` |
| `//` | integer (floor) division | `7//2` | `3` |
| `%` | remainder | `7%3` | `1` |
| `^` | power | `2^10` | `1024` |
| `**` | power (same thing) | `2**0.5` | `1.414` |
| `+x` `-x` | unary sign | `--3` | `3` |
| `( )` | grouping | `(1+2)*3` | `9` |

`^` is converted to Python's `**` before evaluation, so precedence is Python's: power
binds tighter than the unary minus (`-2^2` is `-4`, not `4`) and chains to the right
(`2^3^2` is `512`).

Spaces are allowed between tokens (`7 % 3` works), with one exception: a **leading**
space at the very start of the input stops evaluation (` 1+2` gives nothing). Start with
a digit, a dot, a bracket or a function name.

A **Tab** in the input turns the calculator off — the text after a Tab is treated as an
argument to the text before it, so CalcyPy only looks at plain, single-part input.

---

## Supported math functions — the complete list

The plugin evaluates expressions with a fixed allow-list taken from Python 3.6's `math`
module: every public name, except `e` (which would clash with scientific notation). That
is **48 names in total**: 44 functions and 4 constants.

Because a comma is not an allowed character, **only one-argument functions can actually
be called**. Eleven of the 44 functions cannot be used from Launchy at all — eight of
them need two arguments, two return a pair of numbers, and one needs a sequence. They are
listed at the end of this section, so you know the name exists but the call will not work.

Examples below use the default settings (3 decimals, 16-bit padding), so the decimal row
is shown where the result is an integer.

### Trigonometry (argument in radians)

| Function | Returns | Example | Shows |
|----------|---------|---------|-------|
| `sin(x)` | sine | `sin(pi/2)` | `1` |
| `cos(x)` | cosine | `cos(0)` | `1` |
| `tan(x)` | tangent | `tan(1)` | `1.557` |
| `asin(x)` | arc sine, x in −1…1 | `asin(0.5)` | `0.524` |
| `acos(x)` | arc cosine, x in −1…1 | `acos(0.5)` | `1.047` |
| `atan(x)` | arc tangent | `atan(2)` | `1.107` |

### Hyperbolic functions

| Function | Returns | Example | Shows |
|----------|---------|---------|-------|
| `sinh(x)` | hyperbolic sine | `sinh(1)` | `1.175` |
| `cosh(x)` | hyperbolic cosine | `cosh(2)` | `3.762` |
| `tanh(x)` | hyperbolic tangent | `tanh(1)` | `0.762` |
| `asinh(x)` | inverse hyperbolic sine | `asinh(2)` | `1.444` |
| `acosh(x)` | inverse hyperbolic cosine, x ≥ 1 | `acosh(2)` | `1.317` |
| `atanh(x)` | inverse hyperbolic tangent, −1 < x < 1 | `atanh(0.5)` | `0.549` |

### Angle conversion

| Function | Returns | Example | Shows |
|----------|---------|---------|-------|
| `degrees(x)` | radians → degrees | `degrees(pi)` | `180` |
| `radians(x)` | degrees → radians | `radians(180)` | `3.142` |

### Roots, powers and logarithms

| Function | Returns | Example | Shows |
|----------|---------|---------|-------|
| `sqrt(x)` | square root, x ≥ 0 | `sqrt(2)` | `1.414` |
| `exp(x)` | e raised to x | `exp(1)` | `2.718` |
| `expm1(x)` | `exp(x)-1`, accurate for tiny x | `expm1(1)` | `1.718` |
| `log(x)` | **natural** logarithm | `log(100)` | `4.605` |
| `log10(x)` | base-10 logarithm | `log10(1000)` | `3` |
| `log2(x)` | base-2 logarithm | `log2(8)` | `3` |
| `log1p(x)` | `log(1+x)`, accurate for tiny x | `log1p(1)` | `0.693` |

There is no general `log(x, base)` here: the base selector needs a second argument, and
commas are not allowed. Use `log(x)/log(base)` instead.

### Rounding and absolute value

| Function | Returns | Example | Shows |
|----------|---------|---------|-------|
| `ceil(x)` | smallest integer ≥ x | `ceil(1.2)` | `2` |
| `floor(x)` | largest integer ≤ x | `floor(1.8)` | `1` |
| `trunc(x)` | drops the fractional part | `trunc(3.7)` | `3` |
| `fabs(x)` | absolute value as a float | `fabs(-3)` | `3` |

### Factorial

| Function | Returns | Example | Shows |
|----------|---------|---------|-------|
| `factorial(n)` | n! for a non-negative integer | `factorial(10)` | `3628800` |

### Special functions

| Function | Returns | Example | Shows |
|----------|---------|---------|-------|
| `erf(x)` | error function | `erf(1)` | `0.843` |
| `erfc(x)` | complementary error function | `erfc(1)` | `0.157` |
| `gamma(x)` | gamma function | `gamma(5)` | `24` |
| `lgamma(x)` | log of the absolute gamma | `lgamma(5)` | `3.178` |

### Float inspection

These answer with `1` (true) or `0` (false), so they are handy for checking what a
computation produced:

| Function | Returns | Example | Shows |
|----------|---------|---------|-------|
| `isnan(x)` | is it NaN? | `isnan(nan)` | `1` |
| `isinf(x)` | is it ±infinity? | `isinf(2)` | `0` |
| `isfinite(x)` | is it a finite number? | `isfinite(2)` | `1` |

### Constants

| Name | Value | Example | Shows |
|------|-------|---------|-------|
| `pi` | π | `pi` | `3.142` |
| `tau` | 2π | `tau` | `6.283` |
| `inf` | positive infinity | `inf` | *nothing* (see below) |
| `nan` | not-a-number | `nan` | *nothing* |

`inf` and `nan` are recognised but produce no result row, because the output formatter
cannot turn them into text. Use them inside other functions (`isnan(nan)`,
`isfinite(inf)`) rather than alone.

`e` is deliberately **not** available — type `exp(1)` instead.

### Functions that cannot be called

These eleven names exist in the allow-list but every call fails silently, because they
need two arguments and a comma can never appear in an expression:

| Name | Why it cannot work | Workaround |
|------|--------------------|------------|
| `atan2(y, x)` | two arguments | `atan(y/x)`, adjusted by hand for the quadrant |
| `copysign(x, y)` | two arguments | `fabs(x)` and a `-` sign typed yourself |
| `fmod(x, y)` | two arguments | the `%` operator: `7%3` |
| `gcd(a, b)` | two arguments | none in the calculator |
| `hypot(x, y)` | two arguments | `sqrt(x^2+y^2)` |
| `isclose(a, b)` | two arguments | compare by hand; `fabs(a-b)` is available |
| `ldexp(x, i)` | two arguments | `x*2^i` |
| `pow(x, y)` | two arguments | the `^` / `**` operator |
| `frexp(x)` | returns a pair | none |
| `modf(x)` | returns a pair | `trunc(x)` and `x-trunc(x)` |
| `fsum(...)` | needs a sequence | use `+` |

None of Python's built-ins are reachable either: `abs`, `round`, `min`, `max`, `int`
and friends are not part of the allow-list, so `abs(-3)` does nothing. Closest
replacements: `abs(x)` → `fabs(x)`, `round(x)` → `floor(x+0.5)` (halves always round up).
`min`, `max` and `int` have no replacement.

---

## What the result list shows

An expression that evaluates to a **whole number** produces up to five rows, one per
representation, top to bottom (a negative answer gets four of them — the byte size is
dropped):

| Row | For `2^10` | Controlled by |
|-----|-----------|---------------|
| Decimal | `1024` | *Show group separator in result* |
| Hexadecimal | `0x0400` | *Show result as → Hex* |
| Octal | `0002000` | *Show result as → Oct* |
| Binary (spaces every 4 bits, counted from the left) | `0000 0100 0000 0000` | *Show result as → Bin* |
| Byte size | `1 KB` | *Show result as → Size* |

The padding zeroes come from *Calculation bit width* (16 bits by default), and each row
pads to what that width needs: 4 hex digits, 6 octal digits and 16 binary digits for
16 bits. A number wider than the setting simply prints longer instead of being cut off —
`65535` fills its 16 bits exactly (`0xffff`, `0177777`).

A **negative** answer keeps its minus sign only in the decimal row. The base rows show the
value as **two's complement in the configured bit width**, which is the number a debugger
or a hex editor would show for that word, and there is no byte-size row (a negative number
has no size):

| For `-2` at | Decimal | Hex | Octal | Binary |
|-------------|---------|-----|-------|--------|
| 8 bits | `-2` | `0xfe` | `0376` | `1111 1110` |
| 16 bits (default) | `-2` | `0xfffe` | `0177776` | `1111 1111 1111 1110` |
| 32 bits | `-2` | `0xfffffffe` | `037777777776` | `1111 … 1110` (32 bits) |
| 64 bits | `-2` | `0xfffffffffffffffe` | `01777777777777777777776` | `1111 … 1110` (64 bits) |

`-1` is the all-ones word (`0xffff` / `0177777` at 16 bits), and the most negative value
that still fits, `-32768`, is `0x8000`.

If the magnitude does not fit the signed range of the chosen width, the base rows fall
back to a sign plus the magnitude instead of silently wrapping — at 16 bits `-32769`
prints `-0x8001`, `-100000` prints `-0x186a0`, and no row pretends to be a 16-bit word.

An expression that evaluates to a **fraction** produces a single row with the decimal
value, rounded to *Decimal output precision*:

* `10/4` → `2.5`
* `1/3` → `0.333`
* `0.0001` → `0.0` (three decimals cannot show it — raise the precision)
* `sqrt(4)` → `2` **and** the base/size rows: a float that happens to be a whole number
  is treated as an integer.

---

## The options, in plain words

Open **Options → Plugins → CalcyPy**.

| Setting | What it does |
|---------|--------------|
| **Decimal point and group separator** | *System default* follows your Windows locale. The other two force `1.234,5` (comma as decimal point) or `1,234.5` (dot as decimal point). Affects both how you may type numbers and how results are printed. |
| **Decimal output precision** | How many decimals a fractional result is rounded to (default 3). |
| **Show group separator in result** | Prints `1,234` instead of `1234`. |
| **Use Enter key to Copy result to Clipboard** | Pressing Enter on a result row copies that row's text (default on). Turn it off to make Enter do nothing. |
| **Show result as → Bin / Oct / Hex / Size** | Which extra rows an integer result gets. Untick the ones you never read. |
| **Show base prefix in result** | Adds `0x` to hex and `0` to octal (so `0x0400`, `0002000`). |
| **Show leading zeros in bin / oct / hex** | Pads to the full bit width. Untick for compact output (`0x400`, `02000`, `1000 0000 000`). |
| **Calculation bit width** | 8 / 16 / 32 / 64 — the zero-padding width, and the width a negative answer is shown as two's complement in. It is not a limit on the arithmetic: a bigger number just prints longer. |

Click **OK** to apply. The settings are stored per plugin in Launchy's ini file, so they
survive restarts.

---

## Known limits

| What you see | Why |
|--------------|-----|
| A negative answer is a *long* word in the base rows (`-2` → `0xfffe` at 16 bits) | that is two's complement by design — set a smaller *Calculation bit width* if you want the short one (`0xfe` at 8 bits) |
| `-32769` (or any value outside the signed range) shows `-0x8001` rather than a wrapped word | the plugin refuses to pretend the value fits the chosen width |
| `sqrt(-1)`, `acos(2)`, `log(0)`, `1/0` show nothing | these are domain errors / division by zero; the plugin reports "no result" rather than an error |
| `inf` alone, `nan` alone, `frexp(2)`, `modf(2.5)` show nothing | the formatter only handles a single real number, not infinities, NaN, or pairs of numbers |
| Two-argument functions never work | see *Functions that cannot be called* — a comma is not an allowed character |
| Very large integers print a huge *Size* row (e.g. `factorial(20)`) | that row is arithmetic on bytes; 2.4×10¹⁸ bytes really is 2.2×10⁹ GB. Untick *Size* if it is noise |
| Nothing happens | the input must be a single expression with no Tab in it, the plugin must be enabled, and a leading space blocks evaluation |

---

## Quick reference

```text
numbers      42   3.14   .5          (no 1e3, no 0x10, no 5.)
operators    + - * / // % ^ ** ( )
constants    pi  tau  inf  nan      (no e)
trig         sin cos tan asin acos atan
hyperbolic   sinh cosh tanh asinh acosh atanh
angles       degrees radians
powers/logs  sqrt exp expm1 log log10 log2 log1p
rounding     ceil floor trunc fabs
misc         factorial erf erfc gamma lgamma isnan isinf isfinite
unusable     atan2 copysign fmod gcd hypot isclose ldexp pow frexp modf fsum
```
