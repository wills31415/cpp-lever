# `combinatorics` — the finite objects that are counted, listed and drawn

Stratum M3, generic. Header `<lever/combinatorics>`, CMake target `lever::combinatorics`.
Example: [`examples/combinatorics/permutations.cpp`](../../examples/combinatorics/permutations.cpp).

Today the library holds the permutations. The counting functions (factorials, arrangements,
combinations…) and the classes of objects with their enumeration come next.

## `lever::permutation` — `notions/combinatorics/permutation.hpp`

A permutation of {0, …, n − 1}: a bijection of that set onto itself, an element of the symmetric
group Sₙ. It is given by its images s(0), …, s(n − 1), or as a product of disjoint cycles. Regular;
`constexpr`.

```cpp
lever::permutation const s{2, 0, 1};                           // s(0) = 2, s(1) = 0, s(2) = 1
auto const t = lever::permutation::from_cycles(3, {{0, 1}});   // the transposition (0 1)
(s * t)(0) == 0;                                               // s(t(0)) = s(1): t first
inverse(s) * s == lever::permutation::identity(3);
sign(s) == 1 && sign(t) == -1;                                 // a 3-cycle is even
pow(s, -1) == inverse(s) && pow(s, 3).is_identity();
permute(s, std::array{'a', 'b', 'c'});                         // {'b', 'c', 'a'}
```

| Operation | Contract | Cost |
|---|---|---|
| `permutation{s₀, …, sₙ₋₁}`, `permutation(images)` (explicit: anything with `data()` and `size()`) | the images are 0, …, n − 1, each once: otherwise `lever::outside_domain` | O(n) |
| `permutation::identity(n)`, `permutation()` (the permutation of the empty set) | wide | O(n) |
| `permutation::from_cycles(n, {{a₀, a₁, …}, …})` | disjoint cycles within {0, …, n − 1}: otherwise `lever::outside_domain`; the elements that no cycle names are fixed | O(n) |
| `s(i)` | i < n (`LEVER_PRE`) | O(1) |
| `s.size()`, `for (std::size_t image : s)`, `s.is_identity()`, `fixed_points(s)` | wide | O(1), O(n) |
| `s == t` | wide: permutations of different sizes are different | O(n) |
| `s * t`, `s *= t` | equal sizes: otherwise `lever::shape_mismatch` | O(n) |
| `inverse(s)` | wide | O(n) |
| `pow(s, k)`, k any 64-bit integer | wide; `pow(s, 0)` is the identity, `pow(s, -1)` the inverse | O(n), whatever k |
| `sign(s)` (+1 or −1), `cycle_count(s)` (the fixed points counted) | wide | O(n) |
| `inversions(s)`: the pairs i < j with s(i) > s(j) | wide | O(n log n) |
| `permute(s, v)`, v anything regular with `size()` and `v[i]` | v of length n: otherwise `lever::shape_mismatch` | O(n) |

- **The product is the composition of maps**, the one on the right first: `(s * t)(i) == s(t(i))`,
  as one writes s ∘ t. (Some texts and programs compose from left to right; this library does not.)
- **The action on sequences**: `permute(s, v)` moves the element of index i to the position s(i),
  `permute(s, v)[s(i)] == v[i]`, so that `permute(s * t, v) == permute(s, permute(t, v))`: an action
  of Sₙ on the sequences of length n.
- **Every value is a bijection**: the images are checked once, at construction, and what is no
  permutation is outside the domain of the type (charter §4.4). The size is known at run time: the
  permutations of every size share one type, as the matrices of run-time extents do.
- **A power costs one pass**, whatever the exponent: on a cycle of length l, sᵏ moves each element
  k mod l places along the cycle.
- **The signature** is (−1)^(n − c) for c cycles; it is the parity of the number of inversions, and a
  morphism: `sign(s * t) == sign(s) * sign(t)`.
- **Not yet**: the cycles as values and the cycle type (a partition of n), the order of a permutation
  (it can leave 64 bits from n = 358 on: it waits for the counting functions, which give their result in
  the ring of the user's choice), the rank in lexicographic order and the enumeration of Sₙ (the
  classes of objects), uniform draws (in `random`: `shuffle`).

## Design

[`design/decisions.md`](../../design/decisions.md): S75 (`combinatorics`, the permutation).
