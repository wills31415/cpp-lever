# `measure_theory` — measures with exact masses, on the line and on products

Stratum M4, generic. Header `<lever/measure_theory>`, CMake target `lever::measure_theory`.
Namespace `lever::measure_theory` (alias `meas`).
Examples: [`examples/measure_theory/measures.cpp`](../../examples/measure_theory/measures.cpp),
[`examples/measure_theory/products.cpp`](../../examples/measure_theory/products.cpp),
[`examples/measure_theory/convolution.cpp`](../../examples/measure_theory/convolution.cpp).

A measure μ is given on a **semiring of sets** — the intervals of the line (the real line, or ℤ for a
discrete order), the products of intervals of ℝⁿ, the rectangles of a product — and extends from
it in one way, when σ-finite, to the σ-algebra that the semiring generates (Carathéodory's
extension theorem; Folland, *Real Analysis*, 2nd ed., 1999, §1.4–1.5). A measure of the library is
therefore given by μ(A) for every set A of its family, a set of [`sets`](../sets/README.md), written
as in mathematics.

```cpp
namespace meas = lever::measure_theory;
meas::lebesgue<rational>(sets::interval<rational>(0, rational(1, 3)))   // 1/3
auto const mu = rational(1, 2) * meas::lebesgue<rational> + meas::dirac(rational(0));   // ½λ + δ₀
auto const area = meas::product(meas::lebesgue<rational>, meas::lebesgue<rational>);    // λ ⊗ λ
area(sets::product(sets::interval<rational>(0, 2), sets::interval<rational>(0, 3)))     // 6
```

A type is a measure (the concept `meas::measure`) when it names the type of the sets that it
measures (`set_type`, a `sets::semiring_of_sets`) and the ring of its masses (`mass_type`), and μ(A)
returns an `extended_nonnegative<mass_type>` — for A a set of the family, and for A a finite union of
them (`sets::finite_union`). A measure on the line also names the type of its points (`value_type`).

**A measure measures the finite unions of its sets**, as in mathematics: a function additive on a
semiring extends in one way to the ring of its finite unions, μ(A₁ ⊔ … ⊔ Aₖ) = μ(A₁) + … + μ(Aₖ).

```cpp
meas::lebesgue<rational>(sets::interval<rational>(0, 1) | sets::interval<rational>(2, 3))   // 2
area(rectangle | other) + area(rectangle & other) == area(rectangle) + area(other)         // true
```

That extension is written once, in `meas::additive_extension`, from which every measure of the
library derives; a measure of the user does the same, with one line:

```cpp
struct my_measure : meas::additive_extension {
    using set_type = …;  using mass_type = …;
    using meas::additive_extension::operator();         // μ of a finite union
    meas::extended_nonnegative<mass_type> operator()(set_type const& set) const;   // μ of a set
};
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

`total_mass(μ)` is μ of the whole space (the line; a product of lines). A floating-point type is no field: its intervals are measured
over the rationals they denote.

## Constructions — `notions/measure_theory/constructions.hpp`

| Construction | Meaning |
|---|---|
| `c * μ` | (cμ)(A) = c · μ(A), c ≥ 0 finite |
| `μ + ν` | (μ + ν)(A) = μ(A) + ν(A), same points and masses |
| `restriction(μ, B)` | A ↦ μ(A ∩ B), B a set of the family of μ |
| `pushforward(μ, affine_map<K>(a, b))` | the image measure f#μ, A ↦ μ(f⁻¹(A)), f(x) = a·x + b, a ≠ 0 (`LEVER_PRE`) |

`c * μ`, `μ + ν` and `restriction` hold for a measure on any family of sets; `pushforward` is for the
line. A construction stores copies of its operands; μ(A) costs what its operands cost, plus O(1)
operations on sets and masses.

## The product measure — `notions/measure_theory/product.hpp`

`product(μ, ν, …)` is μ ⊗ ν ⊗ …, the measure on the product of the spaces whose value on a product of
sets is the product of the measures of the factors — which determines it; `power<n>(μ)` is μ^⊗n.

```cpp
auto const area = meas::product(meas::lebesgue<rational>, meas::lebesgue<rational>);   // λ ⊗ λ
area(sets::product(sets::interval<rational>(0, 2), sets::interval<rational>(0, 3)));   // 6
auto const volume = meas::power<3>(meas::lebesgue<rational>);                          // λ³
meas::product(P, Q);                    // for exact laws: the joint law of two independent variables
```

One notion, as for the sets:

- **The power is a product**: `power<n>(μ)` measures what `product(μ, …, μ)` measures, with the same
  masses.
- **The product is associative**: a factor that is itself a product is spliced in, and the product
  of one measure is that measure.
- **A product of sets is measured however it is written**: `sets::product(a, b, c)` or
  `sets::power<3>(a)`.
- **0 · ∞ = 0**: a set that one factor does not see has no mass, whatever the others —
  (λ ⊗ δ₀)(ℝ × {1}) = 0.

The factors are measures with the same ring of masses, each on its own family: λ ⊗ (the counting
measure of ℤ) measures the parts I × J of ℚ × ℤ. The other constructions apply to a product:
`c * (μ ⊗ ν)`, a sum of products, the restriction to a rectangle (the product of the restrictions).

- **Not yet**: the marginals and the images of a product (projections).

## The convolution — `notions/measure_theory/convolution.hpp`

`convolution(μ, ν)` is μ ∗ ν, the image of μ ⊗ ν by (x, y) ↦ x + y: for laws, the law of X + Y for X and
Y independent.

```cpp
auto const two_dice = meas::convolution(die, die);     // the law of the sum of two dice
two_dice(sets::interval<std::int64_t>(7, 7));           // 1/6, exactly
meas::convolution(binomial, geometric);                // the law of B + G
meas::convolution(mu, meas::dirac(rational(1, 2)));    // μ shifted by 1/2
```

The set {(x, y) : x + y ∈ A} is no rectangle: the masses of μ ⊗ ν on rectangles do not give it in
general. Two cases are exact:

- **On ℤ**, for finite measures whose support is bounded below — the exact discrete laws
  (Bernoulli, binomial, geometric, discrete uniform), finite sums of Dirac masses and of counting
  measures restricted to bounded intervals, and their convolutions: (μ ∗ ν)(A) = Σᵢ μ({i}) ν(A − i), a
  finite sum when A is bounded above, and μ(ℤ) ν(ℤ) less the mass of the complement otherwise. The
  lowest point of each support is found at the construction, from 0 outwards. An infinite measure
  is refused (`lever::outside_domain`).
- **On the line, with a Dirac mass**: μ ∗ δₐ is μ shifted by a, its image by x ↦ x + a.

Costs: (μ ∗ ν)([a, b]) asks b − l + 1 masses of points of μ and as many masses of intervals of ν, l the
sum of the lowest points of the supports.

- **Not yet**: the convolution of measures with densities on the line (λ restricted to an interval,
  the uniform law): piecewise polynomial densities are closed under convolution and exact over ℚ,
  and come with a notion of density.

## Conformance — `notions/measure_theory/conformance.hpp`

`lever::conformance::check_measure(μ, draw_set)` checks, on any family of sets, μ(∅) = 0, monotony,
additivity — μ(A) = μ(A ∩ B) + the sum of the μ of the pieces of A ∖ B, a difference being finitely
many disjoint sets of the family — and the measure of the finite unions: μ(A ∖ B) + μ(A ∩ B) = μ(A),
μ(A ∪ B) + μ(A ∩ B) = μ(A) + μ(B); `check_measure(μ, draw_interval, draw_point)` adds, on the line,
the additivity over an interval split at a point. Every measure of the library runs it. Countable
additivity, a statement about limits, is proven for each measure in its header, not tested.

## Design

[`design/decisions.md`](../../design/decisions.md): S20 (`sets` and `measure_theory`), S80 (a measure is
defined on a family of sets), S81 (the product measure), S82 (the
measure of a finite union), S83 (the convolution).
