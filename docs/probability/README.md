# `probability` — laws and random variables

Stratum M5. Header `<lever/probability>`, CMake target `lever::probability` (it uses
`random`). Namespace `lever::probability` (alias `proba`). Example: [`examples/probability/laws.cpp`](../../examples/probability/laws.cpp).

## Laws — `lever::probability::laws`

A law is a probability measure on the line (`notions/probability/law.hpp`): it has masses, a density,
a distribution function, quantiles and moments, but no value — only random variables are drawn.

| Law | On | Number types |
|---|---|---|
| `bernoulli`, `binomial`, `geometric`, `discrete_uniform` | ℤ | `double`, or an exact field (`lever::rational`) |
| `poisson` | ℤ | `double` |
| `uniform` | ℝ | `double`, or an exact field |
| `exponential`, `normal` | ℝ | `double` |
| `gamma`, `chi_squared`, `beta`, `student_t`, `fisher_f` | ℝ | `double` |

```cpp
namespace laws = lever::probability::laws;
laws::normal const N({.mean = 1, .stddev = 2});
N.variance();                          // the reference: correctly rounded
N.cdf(3.0, lever::approximate);        // within 0.51 ulp
laws::binomial<lever::rational> const B({.trials = 10, .p = lever::rational(1, 3)});
B.pmf(3) == lever::rational(15360, 59049);   // exact
```

- **Over `double`** each function has the guarantee its header publishes: the moments are exact or
  correctly rounded (the reference, called without a tag); the densities, distribution functions,
  quantiles and entropies are within a bound (0.51 or 1 ulp, measured against mpmath) and are asked
  for with **`lever::approximate`** — without it, a deleted overload refuses the call and names the
  rule (design/decisions.md S27).
- **Over an exact field** every function is exact, and the law is a measure of
  [`measure_theory`](../measure_theory/README.md): `L(I)` is the exact probability of an interval, and
  mixtures (`½·P + ½·Q`), restrictions and images apply.
- Every function also accepts the tag (a reference, or an exact function, answers with itself), so
  generic code writes `law.cdf(x, lever::approximate)` for any law.
- Contracts: the parameters (σ > 0, 0 ≤ p ≤ 1…) and the arguments of the quantiles are narrow
  contracts (`LEVER_PRE`); a NaN argument gives a NaN. Each header gives the costs.

## Random variables — `notions/probability/variable.hpp`

```cpp
namespace proba = lever::probability;
proba::space omega;                                    // (Ω, F, P)
proba::variable const X(omega, N);                     // a new independent factor of Ω
proba::variable const Y(omega, laws::gamma({.shape = 2.5, .rate = 2}));
lever::generators::philox4x64 g(2026);
X(g);                                                 // the correct rounding of an exact draw
Y(g, lever::approximate);                             // Y has no exact draw: asked for
auto const w = proba::outcome(omega, g);
(X - X)(w) == 0;  (X + Y)(w, lever::approximate);     // one value of X at ω, everywhere
```

- **The space** numbers its variables in the order of their creation; an outcome ω reads two words of
  the generator, and each variable draws from its own counter-based stream at ω: a value depends on
  (ω, identity) alone — the same at every occurrence, on any number of threads (charter R2).
- **Draws**: `X(g)` draws exactly — the value is the correct rounding of a value drawn exactly from the
  law — and does not compile when the law has no exact draw; `X(g, lever::approximate)` uses the
  law's approximate algorithm (or its exact one). Exact draws: Bernoulli, the discrete uniform law,
  the normal and exponential laws, every law over an exact field; approximate: binomial, geometric
  and uniform over `double`, Poisson, the gamma family.
- **Expressions**: `X + Y`, `X − Y`, `X · Y`, `−X`, with constants; `/` for floating-point values.
  Evaluated at an outcome on the values of the variables.

## The operations of arrays on variables — `notions/probability/functions.hpp`

A random variable is a family indexed by the outcomes ω ∈ Ω, as an array is a family indexed by
positions: the same operations apply, each family evaluating them its way (S48).

```cpp
auto const Z = lever::exp(X) / (1.0 + lever::exp(X));      // the functions of elementary, at each ω
auto const A = X > 0.0;                                     // an event: a variable of truth values
auto const E = (B >= 3) && !(B > 5);                        // ∩, ∪, complement
auto const F = lever::equal(B, 3);                          // the event {B = 3}
auto const Y = lever::where(A, X, 0.0);                     // max(X, 0)
auto const D = lever::cast<double>(B);                      // static_cast of the values
double const p = proba::mean(A, g, 100000, lever::approximate);   // P(X > 0), by Monte Carlo
```

- **Functions**: `exp`, `exp2`, `expm1`, `log`, `log2`, `log10`, `log1p`, `sin`, `cos`, `tan`, `atan`;
  `atan2` and `pow` of two variables or with a constant; on variables of floating-point values, each
  value correctly rounded as on numbers. A variable defines the protocol `lever_map` of
  `notions/core/pointwise.hpp` (S53), so every function of `elementary_functions` applies to it; the special
  functions, approximate, are refused (their tag could not reach the evaluation).
- **Events**: `<`, `<=`, `>`, `>=` give events, combined by `&&`, `||`, `!`; the events {X = Y} and
  {X ≠ Y} are named, `lever::equal(X, Y)` and `lever::not_equal(X, Y)`, Y a variable or a constant;
  `==` stays the identity of two variables (the same map, a `bool`), as `==` of two arrays is their
  equality, so `B == 3` is refused.
- **`where(A, X, Y)`**, X or Y a constant; **`lever::cast<T>(X)`**.
- **`mean(X, g, n, lever::approximate)`**: the Monte Carlo estimate over the outcomes
  `g.substream(0)` to `g.substream(n − 1)`, summed exactly and rounded once, then divided by n: the
  same bits in any order and on any number of threads (charter R1, R2). For an event, it estimates
  P(A). Its error is statistical, O(σ/√n). Narrow contract: n > 0.
- **Not yet**: exact probabilities of events when the law allows them; arrays of variables and random
  arrays (refused: they are families on positions × Ω); the special functions on variables.

## Design

[`design/decisions.md`](../../design/decisions.md): S23 (laws and variables), S24 (the gamma family),
S27 and S31 (`lever::approximate`), S48 (the operations of arrays on variables).
