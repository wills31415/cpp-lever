# `combinatorics` — the finite objects that are counted, listed and drawn

Stratum M3, generic. Header `<lever/combinatorics>`, CMake target `lever::combinatorics`.
Its counting functions are in `lever::combinatorics`, alias `combin`
(`namespace combin = lever::combinatorics;`); `lever::permutation` is in `lever::`. Examples:
[`examples/combinatorics/permutations.cpp`](../../examples/combinatorics/permutations.cpp),
[`examples/combinatorics/counting.cpp`](../../examples/combinatorics/counting.cpp).

Today the library holds the permutations and the numbers that count the classical families. The
classes of objects (arrangements, combinations, partitions…), with their enumeration, come next.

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
  (the least common multiple of the lengths of its cycles; it can leave 64 bits from n = 358 on, and
  will be given in the ring of the user's choice, as the numbers below), the rank in lexicographic order and the enumeration of Sₙ (the
  classes of objects), uniform draws (in `random`: `shuffle`).

## The numbers that count — `notions/combinatorics/counting.hpp`

How many objects a classical family holds, **given in the ring that the user chooses**. The functions
are in `lever::combinatorics`, alias `combin`.

```cpp
namespace combin = lever::combinatorics;

combin::factorial<lever::integer>(25);          // 15511210043330985984000000
combin::binomial<lever::integer>(52, 5);        // 2598960: the hands of 5 cards among 52
combin::binomial<lever::modular<7>>(10, 3);     // 1: 120 = 17 · 7 + 1
combin::binomial<lever::modular<7>>(7, 7);      // 1, although 7! = 0 there
combin::subfactorial<lever::rational>(10) / combin::factorial<lever::rational>(10);   // 16481/44800
```

| Function | It counts | Example | Cost, in operations of R |
|---|---|---|---|
| `factorial<R>(n)` | the permutations of n elements: n! | 5 → 120 | n · log₂ n / 64 products |
| `falling_factorial<R>(n, k)` | the arrangements of k elements among n: n (n − 1) … (n − k + 1) | 10, 3 → 720 | k · log₂ n / 64 products |
| `rising_factorial<R>(n, k)` | n (n + 1) … (n + k − 1) | 10, 3 → 1320 | k · log₂ (n + k) / 64 products |
| `binomial<R>(n, k)` | the parts of k elements among n (the combinations) | 10, 3 → 120 | m · log₂ n / 64 products, m = min(k, n − k) |
| `multinomial<R>({k₁, …, kᵣ})` | the words with kᵢ letters of the i-th kind | {2, 3, 5} → 2520 | a binomial for each part |
| `subfactorial<R>(n)` | the derangements: the permutations with no fixed point | 4 → 9 | n products and sums |
| `catalan<R>(n)` | the Dyck paths of 2n steps, the binary trees of n nodes | 4 → 14 | n · log₂ n / 64 products |
| `stirling_first<R>(n, k)` | the permutations of n elements with k cycles | 5, 2 → 50 | n · min(k, n − k + 1) products and sums |
| `stirling_second<R>(n, k)` | the partitions of n elements in k blocks | 5, 2 → 15 | n · min(k, n − k + 1) products and sums |
| `bell<R>(n)` | the partitions of n elements | 5 → 52 | n² / 2 sums |

- **The result is the image of a natural number.** A number of objects is a natural number N; a
  function gives N · 1 in R, its image by the one morphism of rings ℤ → R: N itself in ℤ and ℚ, its
  residue in ℤ/nℤ. So nothing is divided in R, where n! / (k! (n − k)!) may not exist (0 / 0 for
  `binomial<lever::modular<7>>(7, 7)`): the divisions of the classical formulas are done beforehand,
  on the factors, in machine arithmetic, and R only multiplies and adds.
- **R is any ring** (`lever::ring`: a type that declares the structure) — `lever::integer`,
  `lever::rational`, `lever::modular<n>` for any n, a ring of the user. It has no default: a machine
  integer overflows (21! leaves 64 bits) and is no ring, so `combin::factorial<int>(5)` does not
  compile.
- **The arguments are natural numbers** (`std::uint64_t`), **and every contract is wide**: a family
  with no object has 0 of them — `binomial<R>(3, 5)`, `falling_factorial<R>(3, 5)`,
  `stirling_second<R>(3, 5)` are 0 — and the empty cases are 1 (0!, `binomial<R>(n, 0)`, C₀, B₀,
  S(0, 0)). The one limit: the parts of `multinomial` sum below 2⁶⁴ (`lever::outside_domain`
  otherwise). `multinomial` also takes anything with `data()` and `size()`.
- **`stirling_first` is the unsigned one**, which counts; conventions differ. The signed one is
  (−1)^(n − k) times it, a coefficient of the polynomial X (X − 1) … (X − n + 1).
- **Each number bears its name of number**; the names of objects (arrangements, combinations,
  derangements, partitions) are kept for the classes of objects to come, each of which will give its
  number of objects. `binomial` and `multinomial` also name laws of `probability`: the namespaces
  tell them apart.
- **Memory**: `binomial` and `catalan` hold their m (their n) factors, 9 bytes each; the Stirling
  numbers k + 1 elements of R; `bell` n.
- **Not yet**: the numbers of a second circle (double factorial, Eulerian, Lah, Narayana, Motzkin
  numbers…); the numbers with no name of their own (the partitions of an integer, the involutions…),
  which come with their class; approximate results (`double`: `lgamma` of `special_functions` gives the
  logarithm of a factorial).

## Design

[`design/decisions.md`](../../design/decisions.md): S75 (`combinatorics`, the permutation), S76 (the
numbers that count: their ring, their names, the alias).
