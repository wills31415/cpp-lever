# `measure_theory` — measures on the line with exact masses

Stratum M4, generic. Header `<lever/measure_theory>`, CMake target `lever::measure_theory`.
Namespace `lever::measure_theory` (alias `meas`).
Example: [`examples/measure_theory/measures.cpp`](../../examples/measure_theory/measures.cpp).

A measure μ on the Borel sets of the line (the real line, or ℤ for a discrete order) is determined,
when σ-finite, by its values on the intervals (Carathéodory's extension theorem; Folland, *Real
Analysis*, 2nd ed., 1999, §1.4–1.5). A measure of the library is therefore given by μ(I) for every
interval I of [`sets`](../sets/README.md), written as in mathematics.

```cpp
namespace meas = lever::measure_theory;
meas::lebesgue<rational>(sets::interval<rational>(0, rational(1, 3)))   // 1/3
auto const mu = rational(1, 2) * meas::lebesgue<rational> + meas::dirac(rational(0));   // ½λ + δ₀
```

## Masses — `extended_nonnegative<K>` (`notions/measure_theory/extended.hpp`)

[0, +∞] over an exact, totally ordered commutative ring K (`rational`, `integer`; never a machine
integer, which overflows, nor a floating-point type, which rounds). The arithmetic of measure theory
(Rudin, *Real and Complex Analysis*, 3rd ed., §1.22): x + ∞ = ∞, x · ∞ = ∞ for x > 0, 0 · ∞ = 0; no
subtraction. Contracts: a value is nonnegative, `value()` requires a finite one (`LEVER_PRE`).

## Measures — `notions/measure_theory/measures.hpp`

| Measure | μ(I) |
|---|---|
| `lebesgue<K>` (λ, K an ordered field) | the length sup I − inf I of a bounded interval, +∞ for an unbounded one, 0 for ∅ |
| `counting_measure<Z, K = Z>` (Z a type of integers) | the number of integers in I, +∞ when unbounded, a value of the exact ring K (`counting_measure<int, lever::integer>` counts ints exactly; `counting_measure<int>` is refused) |
| `dirac(x)`, `dirac_measure<T, K = T>` (δₓ) | 1 if x ∈ I, 0 otherwise; x a point of the line (not NaN, not ±∞: `LEVER_PRE`) |

`total_mass(μ)` is μ of the whole line. A floating-point type is no field: its intervals are measured
over the rationals they denote.

## Constructions — `notions/measure_theory/constructions.hpp`

| Construction | Meaning |
|---|---|
| `c * μ` | (cμ)(A) = c · μ(A), c ≥ 0 finite |
| `μ + ν` | (μ + ν)(A) = μ(A) + ν(A), same points and masses |
| `restriction(μ, B)` | A ↦ μ(A ∩ B), B an interval |
| `pushforward(μ, affine_map<K>(a, b))` | the image measure f#μ, A ↦ μ(f⁻¹(A)), f(x) = a·x + b, a ≠ 0 (`LEVER_PRE`) |

A construction stores copies of its operands; μ(A) costs what its operands cost, plus O(1) operations
on intervals and masses.

## Conformance — `notions/measure_theory/conformance.hpp`

`lever::conformance::check_measure` checks μ(∅) = 0, monotony, additivity over a split interval and
μ(A ∪ B) + μ(A ∩ B) = μ(A) + μ(B) on samples; every measure of the library runs it. Countable
additivity, a statement about limits, is proven for each measure in its header, not tested.

## Design

[`design/decisions.md`](../../design/decisions.md): S20 (`sets` and `measure_theory`).
