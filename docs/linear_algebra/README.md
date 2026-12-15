# `linear_algebra` — Kⁿ and the matrices over any field

Stratum M3, generic. Header `<lever/linear_algebra>`, CMake target `lever::linear_algebra`.
Examples: [`examples/linear_algebra/vectors.cpp`](../../examples/linear_algebra/vectors.cpp),
[`examples/linear_algebra/exact_elimination.cpp`](../../examples/linear_algebra/exact_elimination.cpp),
[`examples/linear_algebra/matrices_and_arrays.cpp`](../../examples/linear_algebra/matrices_and_arrays.cpp).

## `lever::vector<K, n>` — `notions/linear_algebra/vector.hpp`

The vector space Kⁿ of n-tuples over a field K (any type with `lever::field<K>`: `rational`, a finite
field of the user…). Regular, and a vector space over K by explicit opt-in
(`lever::vector_space<lever::vector<K, n>, K>`), whose axioms its conformance suite checks.

```cpp
lever::vector<rational, 3> u{1, 2, 3}, v{4, 5, 6};
auto w = 2 * u - v / 3;   // the operations of Kⁿ, exact when K is
rational p = dot(u, v);   // Σ uᵢvᵢ
```

| Operation | Result | Cost |
|---|---|---|
| `vector<K, n>{k₁, …, kₙ}` | built from exactly n components (a constraint: the traits say it) | O(n) |
| `u[i]` | the component i; narrow contract i < n (`LEVER_PRE`) | O(1) |
| `u + v`, `u - v`, `-u`, `k * u`, `u * k`, `u / k` | the operations of Kⁿ (`/ k` for k ≠ 0, the contract of K's division) | O(n) operations of K |
| `u == v` | equality of the components | O(n) |
| `dot(u, v)` | the standard bilinear form Σ uᵢvᵢ: symmetric, not always an inner product (over Z/pZ some nonzero vectors are orthogonal to themselves; over ℂ there is no conjugation) | O(n) |
| `vector<K, n>()` | the zero vector | O(n) |

Every operation is exact relative to the arithmetic of K (charter §4.6). The operations are evaluated
at once: Kⁿ stays eager (it allocates nothing over fields of machine words; design/decisions.md S12,
S19). K⁰ is a regular type too.

## `lever::matrix<K, m, n>` — `notions/linear_algebra/matrix.hpp`

The m × n matrices over a field K, each extent known at compile time or only at run time
(`lever::dynamic_extent`, the default: `lever::matrix<K>`). Kᵐˣⁿ is a vector space over K; the square
matrices Kⁿˣⁿ an **algebra** over K (`lever::algebra_over<lever::matrix<K, n, n>, K>`: a ring, not
commutative, and a vector space, k(ab) = (ka)b = a(kb)), declared for static extents. A matrix whose
extents are known only at run time declares no structure (its zero and its identity have no size).

```cpp
lever::matrix<rational, 3, 3> const a{{2, 1, 0}, {1, 3, 1}, {0, 1, 4}};
det(a) == 18 && rank(a) == 3 && a * inverse(a) == lever::matrix<rational, 3, 3>::identity();
auto const x = solve(a, lever::vector<rational, 3>{1, 2, 3});   // *x == (1/3, 1/3, 2/3), exactly
lever::matrix<lever::modular<5>> d(4, 6);                       // sizes at run time
auto const basis = kernel(d);                                   // its columns: a basis of ker d
```

| Operation | Contract | Cost (operations of K) |
|---|---|---|
| `matrix<K, m, n>{{…}, {…}}`, `matrix<K>(rows, columns)` (zero) | rows of equal lengths, the static extents respected (`LEVER_PRE`) | O(mn) |
| `a[i, j]` | i < rows, j < columns (`LEVER_PRE`) | O(1) |
| `a + b`, `a − b`, `−a`, `k * a`, `a * k`, `a / k` | shapes equal | O(mn) |
| `a * b` (the matrix product), `a * v` (a vector) | inner extents equal | O(mnp) |
| `transpose(a)`, `==` | wide | O(mn) |
| `rref(a)`, `rank(a)` | wide | O(mn · min(m, n)) |
| `det(a)`, `inverse(a)` | square (`LEVER_PRE` at run time); `inverse` of a singular matrix throws `lever::outside_domain` | O(n³) |
| `kernel(a)` (n × dim ker), `image(a)` (m × rank) | wide; a basis as columns | O(mn · min(m, n)) |
| `solve(a, b)`, b a matrix or a vector: a `std::optional`, empty when a x = b has no solution | rows of b = rows of a | O(mn · min(m, n)) |

- **Shapes**: static extents that do not fit are refused at compile time (`a * b` of 2 × 3 and 2 × 3);
  run-time ones throw `lever::shape_mismatch`. A static matrix converts implicitly to run-time extents,
  back explicitly (checked). `matrix<K, 2, 3> * matrix<K>` is a 2 × run-time matrix.
- **Exact elimination**: Gauss–Jordan, the first nonzero entry of a column as pivot: over an exact
  field the result is exact, and over ℚ the sizes of the numbers stay polynomial. The kernel basis sets
  the free variables to 1 in turn; the image basis is the pivot columns of a; `solve` sets the free
  variables to 0 (every solution is x + kernel(a) y).
- **`a * b` is the matrix product**: a matrix is a linear map. `mdarray`'s `*` is pointwise (the
  algebra of Kᴵ): two types, two products. `matrix(c)` is c times the identity, explicit: a scalar is
  no matrix.
- **Matrices and arrays** (S51), with no bridge header: `lever::matrix m(x)` copies any family of rank
  2 with the interface of `std::mdspan` (a `lever::mdarray`, a view, `std::mdspan`), explicitly, its
  element type and static extents deduced (static extents that differ: refused at compile time; a
  run-time one that differs from a static one: `lever::shape_mismatch`). `lever::as_mdarray(a)` sees
  the entries of a matrix as an array without copy — the Hadamard product, thresholds, the index
  notation — writable unless the matrix is const: a matrix declares the protocol
  `lever::contiguous_row_major` of `notions/core/shape.hpp`.
- **Not yet**: matrices over `double` (approximate elimination with a bound and a tag), over rings that
  are not fields (Bareiss's fraction-free determinant over ℤ, Smith and Hermite forms).

## Design

[`design/decisions.md`](../../design/decisions.md): S8 (`linear_algebra`), S12 (lazy expressions measured on Kⁿ), S51 (matrices and arrays), S46
(matrices).
