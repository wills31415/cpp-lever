# `elementary_functions` — correctly rounded elementary functions

Stratum M4. Header `<lever/elementary_functions>`, CMake target `lever::elementary_functions`.
Example: [`examples/elementary_functions/rounded.cpp`](../../examples/elementary_functions/rounded.cpp).

The elementary functions for `float` and `double`, with the names of `<cmath>`, in namespace `lever`:

| Family | Functions |
|---|---|
| exponentials and logarithms | `exp`, `exp2`, `expm1`, `log`, `log2`, `log10`, `log1p` |
| powers | `pow` |
| trigonometric functions | `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2` |
| hyperbolic functions | `sinh`, `cosh`, `tanh`, `asinh`, `acosh`, `atanh` |

- **Guarantee**: each result is the exact value **rounded to nearest, ties to even** (Ziv's method: a
  fast phase in double-double, an accurate phase in multiprecision fixed point). It is unique, hence
  the same bits on every compiler, platform and option set, and in constant evaluation (charter R3).
- **Exceptional values**: IEEE 754 and Annex F of the C standard (exp(−∞) = +0, log(0) = −∞, log of a
  negative number is NaN, asin and acos beyond [−1, 1] and acosh(x < 1) are NaN, atanh(±1) = ±∞,
  overflow gives ±∞…).
- **Contracts**: wide, `noexcept`, `constexpr`.
- **Cost** (Apple Clang, `-O2`, x86-64 without FMA): exp 22 ns, log 17 ns, sin 32 ns, atan 30 ns,
  pow 69 ns per call, against 4 to 16 ns for a libm that is not correctly rounded.
- **Qualify the calls** (`lever::exp`): with `using namespace lever`, `exp(2.0)` is ambiguous with
  `::exp` of `<math.h>`, which is not correctly rounded — a compile error rather than a silent switch.

## On families — arrays, random variables… (`notions/elementary_functions/pointwise.hpp`, in `<lever/elementary_functions>`)

Each function applied pointwise to any family that defines the protocol `lever_map` of
`notions/core/pointwise.hpp` (design/decisions.md S53) — an array, a view, an expression or the index
notation of [`mdarray`](../mdarray/README.md), evaluated in the one loop of the statement (S35); a
random variable of [`probability`](../probability/README.md) (S48); a type of the user. With the headers
of the two libraries, in any order, and no other:

```cpp
a = lever::exp(x);    ≡    a[i] = lever::exp(x[i]);    ≡    a[i] = lever::exp(x)[i];
soft[i] = lever::exp(x[i]) / lever::sum[j](lever::exp(x[j]));
h[i, j] = lever::exp(-0.5 * (i + j));    // axes as values
```

A family of the user defines `lever_map(f, x)` (and `lever_map(f, x, c)` for the binary functions),
found by argument-dependent lookup, and receives every function at once.

## Beyond floating point

- On enclosures (`notions/elementary_functions/certified.hpp`, in `<lever/elementary_functions>`): the same functions
  on any type of the protocol of enclosures (`notions/core/enclosure.hpp`, S53; `lever::certified<F>`
  declares it), enclosures rounded outward, with the headers of the two libraries in any order. The
  result is built through the type's own access, never from a user's bounds (S14).
- On real numbers: the same functions come with [`real`](../real/README.md) itself (`<lever/real>`,
  S53): their kernels compute on its balls and need nothing of `elementary_functions`.
- The named constants (`lever::numbers::pi_v<T>`…) are the library [`numbers`](../numbers/README.md),
  `<lever/numbers>`, included by `<lever/elementary_functions>`: each type of numbers brings its value
  (S53).
- On complex numbers over double (`notions/elementary_functions/complex.hpp`, in `<lever/elementary_functions>`): any
  type of the protocol of complex numbers (`notions/core/complex_number.hpp`, S53) — `lever::complex<double>`
  declares it, `std::complex` does not —, with the headers of the two libraries in any order: `arg(z)`
  correctly rounded (atan2), `abs(z)` correctly rounded (S57: an exact sum of squares, the midpoints
  compared exactly when the fast phase does not decide; a Pythagorean hypotenuse that is a midpoint goes
  to even), and `exp`, `log`, `sqrt`, the trigonometric and hyperbolic functions and their inverses (`sin` …
  `atanh`, the whole of C's `<complex>`) asked for with `lever::approximate`, each part within its bound
  measured against mpmath (exp 3 ulps — 5 when e^a overflows —, log 3, sqrt 3; sin, cos, sinh,
  cosh 3 — 5 beyond 709 —, tan, tanh 5, asin, acos, asinh, acosh 5, atan, atanh 3); the branch cuts,
  signed zeros and infinities of C's Annex G (`log(−1 ± 0i) = ±πi`, `sqrt(−4 ± 0i) = ±2i`,
  `asin(2 ± 0i) = π/2 ± 1.3169…i`). And `pow(z, n)` for a machine integer n
  (`notions/elementary_functions/complex_power.hpp`, S55): each part correctly rounded, untagged — exact values
  exact (i² = −1 + 0i), midpoints to even; `pow(z, w)` and `pow(z, x)` with `lever::approximate`, each
  part within 3 ulps plus 2^−64 (1 + |w log z|) |z^w|. Over float (S56), the same functions, computed
  over double and rounded once: within 1 ulp of float, `arg` and `pow(z, n)` correctly rounded.
- On complex numbers over certified numbers and computable reals (`notions/elementary_functions/complex_formulas.hpp`,
  in `<lever/elementary_functions>`, S58): every function untagged, by its formula on the parts — exact over
  `lever::real`, an enclosure over `lever::certified<F>`; the inverses by their defining formulas (NIST
  DLMF §4.23, §4.37), the principal determination on the cuts.

## Design

[`design/decisions.md`](../../design/decisions.md): S13 (`elementary_functions`), S14 (certified), S17 (real), S49
(complex).
