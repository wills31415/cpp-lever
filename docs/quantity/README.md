# `quantity` — physical quantities

Level L5, stratum P0. Header `<lever/quantity.hpp>`, CMake target `lever::quantity`.
Example: [`examples/quantity/kinetic_energy.cpp`](../../examples/quantity/kinetic_energy.cpp).

A quantity is a value of a number type T in a unit U known at compile time — the number type first,
as `std::chrono::duration<Rep, Period>` (charter §5.2; S36). The dimension follows from the unit and is
checked at compile time; conversions between units are exact where they can be, and only there
implicit.

```cpp
using namespace lever::si;
lever::quantity<int, kilometre> a = 3 * kilometre;
lever::quantity<int, metre> b = a;              // × 1000, exact: implicit
auto d = a + 500 * metre;                       // the common unit: quantity<int, metre>, 3500
auto e = lever::rational(1, 2) * (lever::rational(3) * kilogram) * lever::pow<2>(lever::rational(4) * metre / second);
e.in(kilojoule);                                // 3/125, exact over ℚ
lever::cast<kilometre>(1500 * metre);           // 1 km: explicit, truncated over int
lever::cast<radian>(90.0 * degree, lever::approximate);   // π/2, within 2 ulps
```

## Dimensions — `<lever/quantity/dimension.hpp>`

A dimension is a value: L^a M^b T^c I^d Θ^e N^f J^g, the exponents of the seven base quantities of the
ISQ exact rationals (`lever::ratio`), computed at compile time. `lever::dimensions::force == mass *
length / pow<2>(time)`; `pow<1/2_q>(area) == length`.

## Units — `<lever/quantity/unit.hpp>`

A unit is a dimension and a **magnitude**, its factor to the coherent SI unit, exact: c · 10ᵉ · πᵏ with
c a compile-time rational (`lever::magnitude`, normalized: equal magnitudes are equal values). The
kilometre is 10³, the minute 60, the electronvolt 1.602176634 · 10⁻¹⁹, the degree π/180. A unit
constant has a type of its own (`lever::unit<V>`, empty), so `3 * kilometre` knows its unit at compile
time; units multiply, divide and take integer powers (`pow<2>(kilometre) == mega * metre * metre`).
`lever::si::one` is the dimensionless unit of magnitude 1 (the SI's unit one).

## `lever::quantity<T, U>` — `<lever/quantity/quantity.hpp>`

T is a number type (`int`, `double`, `rational`, a field of the user) or a module
(`quantity<vector<rational, 3>, metre / second>`: one unit for the whole vector); a quantity is never
inside another type. `q.value()` is the number of units of the type; `q.in(u)` the number of units of
u, exactly.

| Operation | Rule |
|---|---|
| `x * unit`, `quantity<T, U>(x)` | x units (`3 * metre` is over `int`, `3.0 * metre` over `double`) |
| `+`, `−`, `==`, `<=>` (so `<`, `<=`, `>`, `>=`) | one dimension only; across units, in the common unit (the gcd of the magnitudes: km + m is in metres, h + min in minutes); the values as T's operations give them |
| `·`, `÷` | units multiply and divide; the values as T's |
| `s * q`, `q * s`, `q / s` | a scalar (a number, never a quantity) |
| `pow<k>(q)` | an integer k; a root is refused (√2 ∉ ℚ) |
| implicit conversion | same dimension, and exact: an integer factor for an integer type; any rational factor for a field; for `float` and `double` an integer factor or the inverse of one, applied by one correctly rounded operation; never a factor with π |
| `lever::cast<U>(q)` | integer types: the exact value truncated toward zero; fields: exact |
| `lever::cast<U>(q, lever::approximate)` | `float`, `double`, any factor (π included): x times the factor rounded once, within 2 ulps |
| `lever::quantity_of<Q, D>` | the concept of any quantity of dimension D, whatever its unit and number type: `void f(lever::quantity_of<lever::dimensions::length> auto d)` |

Units with different powers of π have no common exact unit: degrees and radians do not add (convert
one first). Quantities of one unit over a field K are a vector space over K (`lever::vector_space`, by
explicit opt-in). Costs: O(1) operations of T.

## The SI — `<lever/quantity/si.hpp>`

SI Brochure, 9th edition (2019, BIPM), in `lever::si`: the base units (table 2: `metre`, `kilogram`,
`second`, `ampere`, `kelvin`, `mole`, `candela`); the derived units with special names (table 4:
`radian`, `hertz`, `newton`, `pascal`, `joule`, `watt`, `coulomb`, `volt`, `farad`, `ohm`, `siemens`,
`weber`, `tesla`, `henry`, `lumen`, `lux`, `becquerel`, `gray`, `sievert`, `katal`); the prefixes from
`yocto` to `yotta` (table 7), as dimensionless units (`kilo * metre == kilometre`), and a few prefixed
units by name (`gram`, `kilometre`, `millisecond`, `kilojoule`…); the non-SI units accepted for use
with the SI whose value is exact (table 8: `minute`, `hour`, `day`, `astronomical_unit`, `degree`,
`arcminute`, `arcsecond`, `hectare`, `litre`, `tonne`, `electronvolt`).

## Not yet

Kinds of quantities (the hertz and the becquerel are the same unit here, as the joule and the newton
metre); other systems of quantities (Gaussian CGS, natural units) as parameters; affine quantities
(degrees Celsius); conversions with π over computable numbers (`real`).

## Design

[`design/decisions.md`](../../design/decisions.md): S9 (`quantity`), S36 (the number type first, the
quantity outside), S47 (units in the type, magnitudes, conversions).
