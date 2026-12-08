# `rational` — ℚ, closed and exact

Level N3, stratum M2. Header `<lever/rational.hpp>`, CMake target `lever::rational` (it uses
`integer`). Example: [`examples/rational/exact_fractions.cpp`](../../examples/rational/exact_fractions.cpp).

## `lever::rational` — `<lever/rational/rational.hpp>`

The rational numbers without bound: every operation returns the true value. A numerator and a
denominator (`lever::integer`), always normalized (gcd 1, denominator > 0), so equal values have equal
members. Regular, `constexpr`, a field by explicit opt-in (`lever::field<lever::rational>`).

```cpp
lever::rational const x(1, 3);
x + lever::rational(1, 6) == lever::rational(1, 2);
lever::integer(1) / 3 == x;            // ℤ is not closed under division: a rational
lever::rational(0.1);                  // the exact value of the double 0.1, not 1/10
static_cast<double>(x);                // correctly rounded
```

| Operation | Cost (m, n words) |
|---|---|
| `+ − × ÷` (gcds included) | O((m + n)²) |
| comparison | O(m · n) |
| `pow(x, k)` for any integer k; `inverse(x)`; `floor`, `ceil`, `trunc` | O((k · m)²) for `pow` |
| `static_cast<float>(x)`, `static_cast<double>(x)` | correctly rounded |

- **Errors** (charter §4.4, case 3): a zero denominator, a division by zero, the inverse of zero, a
  negative power of zero, an infinity or a NaN throw `lever::outside_domain`. Every contract is wide.
- **Mixing**: machine integers, `lever::integer` and `lever::ratio` convert implicitly and exactly;
  floating-point values never mix (refused at compile time); `rational(x)` takes the exact value of a
  finite floating-point x.

## `lever::ratio` — `<lever/rational/ratio.hpp>`

The compile-time rational: an exact fraction of two `std::int64_t`, usable as a template argument
(`pow<1/3_q>(x)`). Every operation is `consteval`: an overflow or a zero denominator is a compile
error, never a wrong value.

```cpp
using namespace lever::literals;
static_assert(1/3_q + 1/6_q == 1/2_q);
```

## Text — `<lever/rational/text.hpp>`

`lever::to_decimal(x)` (`"-3/2"`, `"2"`) and `lever::from_decimal<lever::rational>(text)` (a
`std::optional`).

## Design

[`design/decisions.md`](../../design/decisions.md): S7 (`rational`), S7a (`ratio`), S32
(`lever::outside_domain`, the cost of the header).
