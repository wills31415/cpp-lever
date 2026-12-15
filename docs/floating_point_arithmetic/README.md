# `floating_point_arithmetic` — floating-point arithmetic

Substrate. Header `<lever/floating_point_arithmetic>`, CMake target `lever::floating_point_arithmetic` (it uses `big_integers`).
Namespace `lever::floating_point_arithmetic` (alias `fpa`). Example: [`examples/floating_point_arithmetic/exact_sums.cpp`](../../examples/floating_point_arithmetic/exact_sums.cpp).

The theory of binary floating-point numbers (Muller et al., *Handbook of Floating-Point Arithmetic*,
2nd ed., 2018) for `float` (binary32) and `double` (binary64), with its names. Every guarantee holds
under any compiler option: the options a compiler announces are refused, the others are covered by
local protection and by the tests of charter §4.1 (`notions/floating_point_arithmetic/environment.hpp`). Wide contracts,
`constexpr`, `noexcept` unless stated.

## Representation — `notions/floating_point_arithmetic/representation.hpp`

| Function | Result |
|---|---|
| `exponent(x)` | the exponent e of x = m · 2^e, 1 ≤ m < 2 (that of the least normal for subnormals) |
| `ulp(x)` | the unit in the last place of x, the gap between x and the next float of larger magnitude in its binade |
| `successor(x)`, `predecessor(x)` | the next float up and down (±∞ and NaN as IEEE 754 `nextUp`, `nextDown`) |

## Error-free transformations — `notions/floating_point_arithmetic/error_free.hpp`

| Function | Result |
|---|---|
| `two_sum(a, b)` | `{s, e}` with s = round(a + b) and a + b = s + e **exactly** (Knuth), for finite a, b without overflow |
| `fast_two_sum(a, b)` | the same for \|a\| ≥ \|b\| (Dekker), three operations |
| `two_product(a, b)` | `{p, e}` with a · b = p + e exactly, without an FMA instruction (Dekker's splitting), so that the result never depends on the target |
| `unfused_mul(a, b)` | round(a · b), never contracted into an FMA by the compiler |

## Directed rounding — `notions/floating_point_arithmetic/rounding.hpp`

`add`, `subtract`, `multiply`, `divide`, `sqrt` and `round<T>(x)` (to a narrower format) take a
direction, `floating_point_arithmetic::to_nearest`, `floating_point_arithmetic::toward_zero`, `floating_point_arithmetic::toward_positive` or `floating_point_arithmetic::toward_negative`,
and give the exact result rounded in that direction, **without touching the processor's rounding
mode**: the same bits in any thread and in constant evaluation. Special values as IEEE 754.

```cpp
double const below = floating_point_arithmetic::divide(1.0, 3.0, floating_point_arithmetic::toward_negative);   // below ≤ 1/3 ≤ above
double const above = floating_point_arithmetic::divide(1.0, 3.0, floating_point_arithmetic::toward_positive);
```

## Correctly rounded sums — `notions/floating_point_arithmetic/sum.hpp`

`floating_point_arithmetic::sum(terms)` and `floating_point_arithmetic::sum(terms, direction)`, for any range of `float` or `double`: the exact
sum, rounded once, **independent of the order of the terms** (charter R2, R3). Kulisch's long
accumulator (Neal's small superaccumulator); beyond 16 384 terms of a sequence of known size, Neal's
large superaccumulator, twice as fast, the same bits.

- Special values: a NaN, or +∞ and −∞ together, give NaN; an infinity wins over every finite term;
  an empty sum is +0; an exactly zero sum is −0 toward −∞ unless every term is +0, and +0 in the
  other directions unless every term is −0.
- Cost: O(n) time, O(1) memory (a 48 KiB heap block for the large accumulator, hence not
  `noexcept`).

## Design

[`design/decisions.md`](../../design/decisions.md): S10 (`floating_point_arithmetic`).
