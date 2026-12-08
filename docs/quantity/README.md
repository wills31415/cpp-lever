# `quantity` — physical quantities

Level N5, stratum P0. Header `<lever/quantity.hpp>`, CMake target `lever::quantity`.
Example: [`examples/quantity/kinetic_energy.cpp`](../../examples/quantity/kinetic_energy.cpp).

Quantities parameterized by their number type K (charter §5.2): the dimension is checked at compile
time, the value is exact in K.

```cpp
using namespace lever::si;
auto v = K(3) * metre / second;          // quantity<dimensions::velocity, K>
auto e = K(1) / K(2) * m * pow<2>(v);    // kinetic energy: quantity<dimensions::energy, K>
K n = (d / metre).value();               // a value only through a unit
```

## Dimensions — `<lever/quantity/dimension.hpp>`

A dimension is a value: L^a M^b T^c I^d Θ^e N^f J^g, the exponents of the seven base quantities exact
rationals (`lever::ratio`), computed at compile time. `lever::dimensions::force == mass * length /
pow<2>(time)`; `pow<1/2_q>(area) == length`.

## `lever::quantity<D, K>` — `<lever/quantity/quantity.hpp>`

A value of K in the coherent SI unit of the dimension D. K is a field (exact arithmetic:
`lever::rational`, Z/pZ); a floating-point type is no field and waits for the approximate structures.

| Operation | Rule |
|---|---|
| `+`, `−`, comparisons | within one dimension only |
| `·`, `÷` | dimensions multiply and divide |
| `k * q`, `q * k` | the vector space over K (quantities of one dimension, by explicit opt-in) |
| `k * unit`, `q / unit` | in and out of a quantity: a value only through a unit |
| `pow<y>(q)` | y exact at compile time; an integer y only (√2 ∉ ℚ): a root waits for a number type that has roots |

Every operation is exact relative to K, `constexpr`, O(1) operations of K. `3 * si::metre` is refused
(an `int` is no field): write `K(3) * si::metre`. Making it a `quantity<…, rational>` waits for a
decision on the compile-time budget of N5 (design/decisions.md S27, S32).

## The SI — `<lever/quantity/si.hpp>`

The coherent units of the International System of Units, SI Brochure, 9th edition (2019, BIPM): the
base units (table 2: `metre`, `kilogram`, `second`, `ampere`, `kelvin`, `mole`, `candela`) and the
derived units with special names (table 4: `newton`, `joule`, `watt`, `pascal`, `coulomb`, `volt`…), in
`lever::si`.

## Design

[`design/decisions.md`](../../design/decisions.md): S9 (`quantity`), S27 (`3 * si::metre`).
