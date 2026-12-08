# `linear` — Kⁿ over any field

Level N4, stratum M3. Header `<lever/linear.hpp>`, CMake target `lever::linear`.
Example: [`examples/linear/vectors.cpp`](../../examples/linear/vectors.cpp).

## `lever::vector<K, n>` — `<lever/linear/vector.hpp>`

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

## Design

[`design/decisions.md`](../../design/decisions.md): S8 (`linear`), S12 (lazy expressions measured on Kⁿ).
