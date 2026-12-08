# `probability` — laws and random variables

Level N3, stratum M6. Header `<lever/probability.hpp>`, CMake target `lever::probability` (it uses
`random`). Namespace `lever::probability`. Example: [`examples/probability/laws.cpp`](../../examples/probability/laws.cpp).

## Laws — `lever::probability::laws`

A law is a probability measure on the line (`<lever/probability/law.hpp>`): it has masses, a density,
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

## Random variables — `<lever/probability/variable.hpp>`

```cpp
namespace prob = lever::probability;
prob::space omega;                                    // (Ω, F, P)
prob::variable const X(omega, N);                     // a new independent factor of Ω
prob::variable const Y(omega, laws::gamma({.shape = 2.5, .rate = 2}));
lever::generators::philox4x64 g(2026);
X(g);                                                 // the correct rounding of an exact draw
Y(g, lever::approximate);                             // Y has no exact draw: asked for
auto const w = prob::outcome(omega, g);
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

## Design

[`design/decisions.md`](../../design/decisions.md): S23 (laws and variables), S24 (the gamma family),
S27 and S31 (`lever::approximate`).
