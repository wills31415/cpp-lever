# `real` — computable real numbers

Stratum M2. Header `<lever/real>`, CMake target `lever::real` (it uses `integer`,
`rational` and `certified`). Example: [`examples/real/exact_reals.cpp`](../../examples/real/exact_reals.cpp).

## `lever::real` — `notions/real/real.hpp`

A real number kept as the graph of its computation (shared, immutable nodes) and evaluated on demand,
as a ball that encloses its value, at increasing precision (64, 128, …, 16 384 bits). **No operation
rounds**: reading a real as a `double` is the correct rounding of the whole expression, once, at the
end (Ziv's strategy on the whole graph).

```cpp
using lever::real;
real const two = 2;
real const y = sqrt(two) * sqrt(two) - 2;    // nothing is computed: a graph
static_cast<double>(sqrt(two));              // the correct rounding of √2
lever::certified<double>(sqrt(two));         // its tightest enclosure
sqrt(two) < 3/2_q;                           // lever::tribool: decided (true)
y == 0;                                      // undecided: equality of reals is not decidable
```

- **Operations**: `+ − × ÷`, `sqrt`, `abs`, integer powers, three-valued comparisons
  (`lever::tribool`), the correct rounding to `float` and `double`, and the tightest certified
  enclosure. The elementary functions on reals (`lever::exp(x)`…, `notions/real/functions.hpp`) and the
  named constants as reals (`lever::numbers::pi_v<real>`) come with `<lever/real>` itself (S53):
  their kernels compute on the balls of `real` and need nothing of `elementary_functions`. Every function of
  `elementary_functions` is there; `asin`, `acos` and the hyperbolic functions are their definitions through
  `exp`, `log`, `sqrt` and `atan2`, exact like the rest (a read pays for a cancellation, as `asinh` far
  below 0, with the bits it needs).
- **Guarantee "exact"** (charter §2.2): every read is the correct rounding (to nearest, ties to even)
  of the exact value, or `lever::undecidable`; every comparison is true or false only when proven.
- **Decidability** (Richardson, 1968): equality, and the correct rounding of an exact midpoint, are
  not decidable in general; they are decided when the balls decide them — always for exact graphs
  (integers, dyadic values, their sums, differences, products, exact square roots: √4 == 2). At the
  precision ceiling, a read throws `lever::undecidable` and a comparison returns `lever::undecided`.
  A zero is read +0; −0 only for a value certainly negative.
- **Mixing**: machine integers, `integer`, `rational` and `ratio` convert implicitly and without loss
  (ℤ ⊂ ℚ ⊂ ℝ); a floating-point value never mixes (refused at compile time); `real(x)` takes the exact
  value of a finite floating-point x. With a `certified<F>`, the result is certified.
- **Domains**: a division by an exact zero, or the square root of a real certainly negative, throws
  `lever::outside_domain` when read; a value straddling the edge up to the ceiling makes the read
  `lever::undecidable`.
- **Costs**: building costs one node (an allocation) per operation. A read evaluates the graph at
  increasing levels until it decides, each node at most once per level: + − × O(p) to O(p²) word
  operations at p bits, ÷ and √ O(p²); a read decided at the first level costs a few microseconds.
  Reading equal reals (an undecided comparison) evaluates every level, up to 16 384 bits.
- **Threads**: as the standard library's types — concurrent `const` operations need no
  synchronization, even on reals that share nodes; a result never depends on the order of reads.
- **Declared limits**: evaluation is recursive along the graph (a graph millions of nodes deep may
  exhaust the stack when read); exponents stay within ±2⁶⁰.
- Equality is three-valued: copies and assignment are regular, `==` is not a `bool` (charter §4.2).

## Design

[`design/decisions.md`](../../design/decisions.md): S17 (`real`), S27 (numbers whose equality is
undecidable).
