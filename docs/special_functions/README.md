# `special_functions` — special functions with published bounds

Stratum M4. Header `<lever/special_functions>`, CMake target `lever::special_functions` (it uses
`elementary_functions`). Example: [`examples/special_functions/normal_tail.cpp`](../../examples/special_functions/normal_tail.cpp).

For `float` and `double`, in namespace `lever`, with the names of `<cmath>` where it has them, of
Boost.Math otherwise:

| Family | Functions | Header |
|---|---|---|
| error function (DLMF 7) | `erf`, `erfc`, `erf_inv`, `erfc_inv` | `notions/special_functions/error_function.hpp` |
| gamma function (DLMF 5) | `tgamma`, `lgamma`, `digamma` | `notions/special_functions/gamma.hpp` |
| incomplete gamma (DLMF 8) | `gamma_p`, `gamma_q`, `gamma_p_inv`, `gamma_q_inv` | `notions/special_functions/incomplete_gamma.hpp` |
| beta functions (DLMF 5.12, 8.17) | `beta`, `lbeta`, `ibeta`, `ibetac`, `ibeta_inv`, `ibetac_inv` | `notions/special_functions/beta.hpp` |
| modified Bessel (DLMF 10.25) | `cyl_bessel_i` | `notions/special_functions/bessel.hpp` |

## The guarantee is asked for

None of them has a correctly rounded version yet, so each is called with **`lever::approximate`**
(design/decisions.md S27):

```cpp
double p = lever::erfc(3.0, lever::approximate);   // within 0.51 ulp
lever::erfc(3.0);                                  // refused at compile time: the reference is asked for
```

The untagged call asks for the reference (the correct rounding) and is a deleted overload whose
message names the rule. The day a function gets a correctly rounded version, the untagged call
computes it, and the tagged code does not change.

- **Bound**: a forward error bound in ulps of the exact value — 0.51 ulp in `double`,
  (1/2 + 2⁻²⁸) ulp in `float` (the `double` result rounded once) — measured against mpmath on the
  reference vectors, not proven; `lgamma` and `digamma` of a negative argument are accurate in
  absolute value only near their zeros (2⁻⁵⁸), `lbeta` near the curve B(a, b) = 1 (2⁻⁷⁰).
- **Exceptional values**: Annex F of the C standard where it defines the function; outside a domain,
  NaN (each header lists them); a NaN argument gives a NaN.
- **Reproducibility**: the same bits for the same build; elsewhere the same result up to the bound.
- **Constant evaluation**: `constexpr`; the incomplete functions and I_ν may need raised step limits
  (their headers say how many).
- **Qualify the calls** (`lever::erf`): with `using namespace lever`, `erf(2.0)` is ambiguous with
  `::erf` of `<math.h>`.

## On families (`notions/special_functions/pointwise.hpp`, in `<lever/special_functions>`)

Each function applied pointwise to any family that defines the protocol `lever_map` of
`notions/core/pointwise.hpp` (design/decisions.md S53) — an array, an expression or the index notation
of [`mdarray`](../mdarray/README.md) — with the tag as on numbers: `lever::erfc(x, lever::approximate)`,
`r[i] = lever::gamma_p(a[i], x[i], lever::approximate)` (S35). With the headers of the two libraries, in
any order. The functors are marked approximate: a random variable refuses them (its evaluation asks for
the reference, S48).

## Design

[`design/decisions.md`](../../design/decisions.md): S15 (`special_functions`), S18 (incomplete functions, I_ν),
S27 and S30 (`lever::approximate`).
