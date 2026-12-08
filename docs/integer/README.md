# `integer` — ℤ, closed and exact

Level N3, stratum M2. Header `<lever/integer.hpp>`, CMake target `lever::integer`.
Example: [`examples/integer/factorial.cpp`](../../examples/integer/factorial.cpp).

## `lever::integer` — `<lever/integer/integer.hpp>`

The integers without bound: every operation returns the true value (charter §4.6). Sign and
magnitude (a `bigint::natural`); zero is never negative. Regular, `constexpr` wherever the substrate
is; a commutative ring by explicit opt-in (`lever::commutative_ring<lever::integer>`).

```cpp
lever::integer const n = pow(lever::integer(2), 200) - 1;   // 2^200 − 1, exactly
div_euclid(-7, 2) == -4 && rem_euclid(-7, 2) == 1;          // −7 = −4 · 2 + 1
static_cast<double>(n);                                      // correctly rounded
```

| Operation | Contract | Cost (m, n words) |
|---|---|---|
| `+`, `−`, unary `−`, `<=>`, `==` | wide | O(m + n) |
| `·` | wide | O(m · n) |
| `div_euclid(a, b)`, `rem_euclid(a, b)` | b ≠ 0 (`LEVER_PRE`); 0 ≤ r < \|b\| | O(m · n) |
| `gcd(a, b)` | wide, ≥ 0 | O((m + n)²) |
| `pow(n, k)` | k ≥ 0 (`LEVER_PRE`); 0⁰ = 1 | O((k · m)²) |
| `static_cast<float>(n)`, `static_cast<double>(n)` | wide | correctly rounded |

- ℤ is not closed under division: there is no `/` or `%`; `a / b` is a `lever::rational`
  ([`rational`](../rational/README.md)).
- Machine integers mix in everywhere (implicit, exact); floating-point values never do (refused at
  compile time); `integer(x)` converts a floating-point x that is an integer, exactly, and throws
  `lever::outside_domain` otherwise (±∞, NaN, a fractional part).
- The values are integers: `lever::sets::interval<lever::integer>` is a set of integers.

## Text — `<lever/integer/text.hpp>`

`lever::to_decimal(n)` and `lever::from_decimal(text)` (a `std::optional`: an optional sign, then
decimal digits, nothing else). O(n²).

## Design

[`design/decisions.md`](../../design/decisions.md): S6 (`integer`), S32 (`lever::outside_domain`).
