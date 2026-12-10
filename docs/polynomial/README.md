# `polynomial` — K[X] over a ring

Level N4, stratum M3. Header `<lever/polynomial.hpp>`, CMake target `lever::polynomial` (generic: it
names no number type). Example:
[`examples/polynomial/roots_and_gcd.cpp`](../../examples/polynomial/roots_and_gcd.cpp).

## `lever::polynomial<K>` — `<lever/polynomial/polynomial.hpp>`

The polynomials in one indeterminate over any ring K of [`algebra`](../algebra/README.md): `integer`,
`rational`, `modular<n>`, or polynomials themselves (ℤ[X][Y]). A construction of rings (S36): K[X] is
a ring, commutative when K is; over a field it is Euclidean. Exact when K is; regular; `constexpr`.

```cpp
using P = lever::polynomial<lever::rational>;
auto const X = P::monomial(1);
P const p{1, 0, -2};                        // 1 − 2X²: coefficients by increasing degree
p == 1 - 2 * X * X;                         // the same polynomial, written with X
p(lever::rational(1, 2)) == lever::rational(1, 2);        // evaluation, Horner
auto const [q, r] = divide(p, X + 1);       // q = 2 − 2X, r = −1
gcd((X - 1) * (X - 1) * (X + 2), (X - 1) * (X + 3)) == X - 1;   // monic
p(X + 1);                                   // composition: evaluation at a polynomial
```

| Operation | Contract | Cost (degrees m, n) |
|---|---|---|
| `+`, `−`, unary `−`, `==` | wide | O(m + n) |
| `·` | wide | O(m · n), schoolbook |
| `p(x)`, x in K or in a ring holding K | wide | O(n) operations |
| `derivative(p)` | wide | O(n) |
| `pow(p, k)` | k ≥ 0 (`LEVER_PRE`) | O(k² n²) |
| `degree(p)`: a `lever::polynomial_degree`, −∞ for p = 0 | wide | O(1) |
| `leading(p)` | p ≠ 0 (`LEVER_PRE`) | O(1) |
| `divide(a, b)` → `{quotient, remainder}`, K a field | b ≠ 0 (`LEVER_PRE`) | O((m − n + 1) · n) |
| `gcd(a, b)`, K a field | wide; monic, gcd(0, 0) = 0 | O(m · n) divisions |

- **Representation**: dense, a₀ first, without trailing zeros; `p[k]` is the coefficient of Xᵏ (zero
  beyond the degree). Equal polynomials have equal representations.
- **The degree of the zero polynomial is −∞**: `degree(p)` is a `lever::polynomial_degree`
  (`<lever/polynomial/degree.hpp>`), ℕ ∪ {−∞} exactly. It compares with degrees and with integers of
  every type (−∞ below all of them: `for (std::size_t k = 0; k <= degree(p); ++k)` runs no loop for
  0); `+` is total (−∞ absorbs: deg(pq) = deg p + deg q over an integral domain, 0 included); `a − b`
  requires b finite and b ≤ a (or a = −∞); `value()` requires a finite degree (`p[degree(p).value()]`).
  −∞ is written `-lever::sets::infinity`. `leading(p)` requires p ≠ 0; `p.is_zero()` tells.
- **Constants**: every value that converts to K converts to the constant polynomial (K ⊂ K[X]):
  `2 * p`, `p + 1`, `p == 1`.
- **Evaluation** at a value of K, or of any ring A that holds K (`A(c)` for c in K): a polynomial
  (composition), later a matrix or a complex number. Horner's rule.
- **Characteristic**: k·aₖ in the derivative is aₖ added k times, so 𝔽ₚ[X] behaves: (Xᵖ)′ = 0.
- **Not yet**: polynomials over `double` (they wait for the rule of approximate numbers in the
  constructions, S44), pseudo-division over rings that are not fields, roots, resultants, faster
  products (Karatsuba, FFT over 𝔽ₚ).

## Design

[`design/decisions.md`](../../design/decisions.md): S44 (`polynomial`), S36 (how constructions
compose).
