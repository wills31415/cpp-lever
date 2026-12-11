# `complex` — K[i] over a ring or a number type

Level N3, stratum M2. Header `<lever/complex.hpp>`, CMake target `lever::complex` (it uses `integer`
and `rational`). Example:
[`examples/complex/gaussian_and_exact.cpp`](../../examples/complex/gaussian_and_exact.cpp).

## `lever::complex<K>` — `<lever/complex/complex.hpp>`

The complex numbers over K, K[i] = K[X]/(X² + 1): a construction of rings (S36), whose guarantee is
K's. `z.real()`, `z.imag()`; the parts follow each other in memory, as in `std::complex`.

```cpp
lever::complex<lever::rational> const z{1, 2};       // ℚ(i), exact
z * conj(z) == 5 && 1 / z == lever::complex<lever::rational>{lever::rational(1, 5), lever::rational(-2, 5)};
lever::complex<lever::integer> g{3, 4};             // the Gaussian integers ℤ[i]
lever::complex<lever::modular<7>> f{2, 3};          // 𝔽₄₉, a field (7 ≡ 3 mod 4)
lever::complex<double> w{0.1, 0.2};  w * w;         // each part correctly rounded
lever::complex<lever::certified<double>> c;         // a pair of enclosures
```

| K | Structure | Division |
|---|---|---|
| a field where −1 is not a square: `rational`, `modular<p>` with p ≡ 3 mod 4 | `field` | exact; by zero: K's rule (`lever::outside_domain`) |
| another field (`modular<5>`: −1 = 2²) or a commutative ring (`integer`, `modular<12>`) | `commutative_ring` | none |
| `float`, `double` | none (not a ring, S2) | each part correctly rounded |
| `certified<F>`, `real` | none (S14, S17) | K's own: enclosures, or computable |

- **Operations**: `+`, `−`, unary `−`, `·`, `/` (table), `==` (a `bool`, or a `lever::tribool` over
  certified and computable numbers), `conj(z)`, `norm(z)` = |z|² = a² + b² (in K). O(1) operations of K.
- **Over `float` and `double`, the reference** (S27): each part of `z * w`, `z / w` and `norm(z)` is the
  exact value correctly rounded (to nearest, ties to even), subnormals and overflow included. The
  textbook formula ac − bd can lose every digit (ac ≈ bd); here it cannot. Over `double`, a fast
  path gives the same bits: each part computed in double-double arithmetic with a bound on its error,
  kept when every value within the bound rounds to the same double (about 55 ns for `z * w`, 115 ns
  for `z / w`; the textbook quotient: 3 ns); otherwise — within about 2⁻⁹⁶ of a midpoint, near the
  subnormals — exact products and a correctly rounded sum, or exact rational arithmetic (about
  20 µs for a quotient). `float` takes the exact path. An exactly zero part has the sign the textbook formula gives (+0
  where it gives NaN). With an infinite or NaN part: the textbook formula in IEEE arithmetic, and for
  the division the recovery of infinities of C's Annex G.
- **Conversions**: every value that converts to K converts to the real complex number (K ⊂ K[i]);
  any complex type with `real()` and `imag()`, `std::complex` among them, converts explicitly in both
  directions. `lever::complex{1.0, 2.0}` deduces `complex<double>`.
- **Refused** (S36): `complex<int>` (machine integers overflow: `complex<lever::integer>` is ℤ[i]),
  `complex<vector<…>>` (no product of two vectors), quantities.
- **Compositions**: `lever::vector<lever::complex<rational>, n>`, `lever::polynomial<lever::complex<K>>`
  (X² + 1 = (X − i)(X + i) over ℚ(i)).
- **Functions** (in [`elementary`](../elementary/README.md), with `<lever/elementary.hpp>`, in any order):
  `arg(z)` and `abs(z)` correctly rounded (`abs` also with `lever::approximate`, faster); `exp`, `log`,
  `sqrt`, `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `sinh`, `cosh`, `tanh`, `asinh`, `acosh`, `atanh` with `lever::approximate`, within published
  bounds, the branch cuts of C's Annex G. `complex<K>` declares the protocol of complex numbers
  (`<lever/core/complex_number.hpp>`, S53): the functions take any type that declares it, by the type
  of its parts, without `elementary` including `complex`.
- **Powers** (S55): `pow(z, n)` for a machine integer n: over double each part correctly
  rounded (in `elementary`, untagged: i² = −1 + 0i, (2 + 3i)² = −5 + 12i exactly), over exact parts
  the exact power (a negative n over a field); `pow(z, w)` and `pow(z, x)` with `lever::approximate`,
  each part within 3 ulps plus 2^−64 (1 + |w log z|) |z^w|, exact for an integer exponent and on the
  axes ((−4 + 0i)^0.5 = 0 + 2i).
- **Over float** (S56): the same functions on `complex<float>`, computed over double and each part
  rounded once (within 1 ulp of float; measured 0.5), `arg` and `pow(z, n)` correctly rounded in
  binary32 itself.
- **Over certified numbers and computable reals** (S58): the same functions untagged, written once by
  their formulas on the parts (`<lever/elementary/complex_formulas.hpp>`): over `lever::real` each part
  exact (a read correctly rounded), over `lever::certified<F>` an enclosure (valid, not always the
  tightest); the principal determination on the cuts (`log(−1 + 0i) = iπ`), an argument across a cut
  `lever::undecidable`.
- **Not yet**: the Euclidean division of the Gaussian integers (a number theory domain).

## Design

[`design/decisions.md`](../../design/decisions.md): S45 (`complex`), S36 (how constructions compose),
S27 (guarantees), S49 (functions).
