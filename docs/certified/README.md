# `certified` — real numbers known by an enclosure

Stratum M2. Header `<lever/certified>`, CMake target `lever::certified` (it uses
`integer` and `rational`). Example: [`examples/certified/enclosures.cpp`](../../examples/certified/enclosures.cpp).

## `lever::certified<F>` — `notions/certified/certified.hpp`

A real number known by an enclosure [lower, upper] of floating-point numbers F (`float` or `double`).
Guarantee "certified" (charter §2.2): every operation returns an enclosure that contains the exact
result of the operation on every real number of its operands' enclosures. Bounds are rounded outward
by the directed rounding of [`floating_point_arithmetic`](../floating_point_arithmetic/README.md), never through the processor's rounding mode:
the same bits everywhere, in constant evaluation too.

```cpp
certified<double> const x = 2, third = lever::rational(1, 3);   // exact values
auto const z = sqrt(x) * third + 1/10_q;   // 1/10_q: its tightest enclosure
z.lower(); z.upper();                      // the number lies between them
static_cast<double>(z);                    // its correct rounding, or lever::undecidable
z < 1;                                     // lever::tribool
```

**Birth from exact values only** (charter §2.1): machine integers, `lever::integer`,
`lever::rational`, the compile-time `ratio` (`1/10_q`), implicitly (their tightest enclosure); a
`float` or `double` explicitly (`certified<double>(0.1)` says which number is meant); never from
bounds given by the caller. A floating-point value never mixes in an operation (refused at compile
time: 0.1 is not 1/10). `certified<float>` converts to `certified<double>` implicitly and exactly,
the converse explicitly (rounded outward).

| Operation | Guarantee | Cost |
|---|---|---|
| `+ − × ÷`, `sqrt`, `abs`, `lever::min`, `lever::max` | the tightest enclosure of the exact image of the operands' enclosures | O(1) floating-point operations |
| `< <= > >= == !=` | `lever::tribool`: decided when the enclosures decide it; against an exact value, the bounds are compared exactly | O(1); O(size) against a rational |
| `static_cast<F>(x)` | the correct rounding when every point of the enclosure rounds alike, otherwise `lever::undecidable` | O(1) |
| `lower()`, `upper()`, `midpoint()`, `width()` | the bounds; a value inside them; an upper bound of upper − lower | O(1) |

- **Domains** (charter §4.4): an enclosure entirely outside the domain throws `lever::outside_domain`
  (1/[0, 0], √[−2, −1]); an enclosure straddling its edge throws `lever::undecidable` (1/[−1, 1],
  √[−1, 4]). The caller writes the hypothesis when it is known: `sqrt(lever::max(x, 0))`.
- **Exceptional values**: none. Bounds are never NaN; after an overflow one bound may be infinite.
- **Dependency is not tracked**: x − x contains 0 without being the point 0. Hence `certified<F>` is
  no field, and its equality is three-valued: copies and assignment are regular, `==` is not a `bool`
  (charter §4.2).
- **Compiler options** (charter §4.1): a protected region, and every operation refuses to run when
  subnormals are flushed to zero.

`lever::min` and `lever::max` are the objects of [`core`](../core/README.md), qualified (not found by argument-dependent lookup).

The elementary functions apply to certified numbers with `<lever/elementary_functions>`, in any order
([`elementary_functions`](../elementary_functions/README.md)): `certified<F>` declares the protocol of enclosures
(`notions/core/enclosure.hpp`, S53), its access kept to the library. The named constants come with this
header: `lever::numbers::pi_v<certified<double>>`, the tightest enclosure.

## Design

[`design/decisions.md`](../../design/decisions.md): S14 (`logic` and `certified`), S27 (numbers
whose equality is undecidable).
