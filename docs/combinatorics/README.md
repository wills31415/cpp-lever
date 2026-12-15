# `combinatorics` — the finite objects that are counted, listed and drawn

Stratum M3, generic. Header `<lever/combinatorics>`, CMake target `lever::combinatorics`.
Its names are in `lever::combinatorics`, alias `combin` (`namespace combin = lever::combinatorics;`),
except `lever::permutation`, in `lever::`. Examples:
[`examples/combinatorics/permutations.cpp`](../../examples/combinatorics/permutations.cpp),
[`examples/combinatorics/counting.cpp`](../../examples/combinatorics/counting.cpp),
[`examples/combinatorics/classes.cpp`](../../examples/combinatorics/classes.cpp),
[`examples/combinatorics/subsets.cpp`](../../examples/combinatorics/subsets.cpp).

Three things: the objects (a permutation, a word, a subset), the numbers that count the classical
families, and the classes of objects — the permutations, the derangements, the words, the
arrangements, the combinations, the subsets — with their cardinal, their objects in order, the rank
of an object and the object of a rank. The partitions come next.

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
| `s.size()`, `for (std::size_t image : s)`, `s.data()`, `s.is_identity()`, `fixed_points(s)` | wide | O(1), O(n) |
| `s == t`, `s < t` (`<=>`) | wide: permutations of different sizes are different; the order of a dictionary on the images | O(n) |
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
  will be given in the ring of the user's choice, as the numbers below). The rank of a permutation and the listing of Sₙ are given by the class
  `combin::permutations(n)`, below; a uniform permutation is drawn in that class (`rnd::uniform_in`).

## `lever::combinatorics::word` — `notions/combinatorics/word.hpp`

A word: a finite sequence (w₀, …, w_{k − 1}) of natural numbers, its letters. It is the object of
several families — the words of a length, the arrangements, later the compositions and the Dyck
paths. Regular; `constexpr`.

```cpp
combin::word const podium{7, 2, 9};                   // three letters: 7, then 2, then 9
podium.size() == 3 && podium[0] == 7;
combin::word{2, 7, 9} < podium;                       // the order of a dictionary
for (runner const& r : select(podium, runners)) …     // runners[7], runners[2], runners[9]
```

| Operation | Contract | Cost |
|---|---|---|
| `word{w₀, …, w_{k−1}}`, `word(letters)` (explicit: anything with `data()` and `size()`), `word()` (the empty word) | wide: any sequence is a word | O(k) |
| `w.size()`, `w[i]`, `for (std::size_t letter : w)`, `w.data()` | i < k (`LEVER_PRE`) | O(1) |
| `v == w`, `v < w` (`<=>`) | wide; the order of a dictionary, a word that begins another one first | O(k) |
| `select(w, v)`, v anything with `size()` and `v[i]`: a view of v[w₀], v[w₁], … | the letters are indices of v: otherwise `lever::outside_domain`, checked when the view is made | O(k), then O(1) for an element |

- **A word holds no constraint and knows no alphabet**: (7, 2, 9) is the same word among 10 letters
  or among 20. The class says which words are its own.
- **`select` applies a word to a sequence of the user**: the classes work on indices, {0, …, n − 1},
  and what they give is applied to one's own data afterwards — as `permute` does for a permutation.
  The view copies nothing and gives references; it has `size()`, `[i]` and is gone through with
  `for`. The view of a temporary word keeps the word; a temporary sequence is refused at compile
  time, since the view would outlive it.
- **A word and a permutation read each other**: `lever::permutation(w)` is the permutation whose
  images are the letters (checked), `combin::word(s)` the word of the images.

## `lever::combinatorics::subset` — `notions/combinatorics/subset.hpp`

A finite set of natural numbers, as {3, 17, 22}. It is the object of the combinations (the subsets of
k elements) and of the class of all the subsets of {0, …, n − 1}. Regular; `constexpr`.

```cpp
combin::subset const hand{17, 3, 22};                 // {3, 17, 22}: the order of writing does not count
hand.size() == 3 && hand.contains(17);
for (std::size_t i : hand) …                          // 3, 17, 22: increasing
hand | combin::subset{3, 4};                          // the union {3, 4, 17, 22}; also union_of(s, t)
hand.subset_of(combin::subset{3, 17, 22, 40});        // inclusion
complement(combin::subset{0, 2}, 4);                  // {1, 3}
for (card const& c : select(hand, deck)) …            // deck[3], deck[17], deck[22]
```

| Operation | Contract | Cost, for k elements |
|---|---|---|
| `subset{…}`, `subset(elements)` (explicit: anything with `data()` and `size()`), `subset()` (∅) | wide: the elements in any order, one written twice counts once | O(k log k) |
| `s.size()` (the number of elements), `s.is_empty()`, `for (std::size_t element : s)` (increasing), `s.data()` | wide | O(1) |
| `s.contains(i)` | wide | O(log k) |
| `s == t`, `s < t` (`<=>`) | wide; the order of the binary writing | O(k) |
| `s.subset_of(t)` | wide | O(k) |
| `s & t`, `s \| t`, `s - t`, `s ^ t` and `&=`, `\|=`, `-=`, `^=`; `intersection(s, t)`, `union_of(s, t)`, `difference(s, t)`, `symmetric_difference(s, t)` | wide | O(k) |
| `complement(s, n)`: {0, …, n − 1} ∖ s | wide | O(n) |
| `select(s, v)`: a view of the elements of v at the indices of s, increasing | the elements are indices of v: otherwise `lever::outside_domain` | O(k), then O(1) for an element |

- **A subset holds no constraint and knows no n**: it is a finite part of ℕ, and the class says
  which subsets are its own. That is why the complement takes n.
- **The order is that of the binary writing**, the number Σ 2ⁱ over the elements (the
  colexicographic order): the largest elements are compared first — ∅ < {0} < {1} < {0, 1} < {2} < …,
  and {5} < {3, 5}. It is the order in which the classes list. **So `<` is not inclusion**, which is
  `s.subset_of(t)`.
- **Each operation of sets has an operator and a name**: the operators for short formulas, the
  names for whoever does not know the convention, and for the code written on sets in general
  (`union` being a word of the language, the union is `union_of`).
- **A subset is a set for `sets`**: with `contains`, `subset_of`, `is_empty` and `intersection`, it
  passes the conformance suite of the operations on sets, written for the intervals.
- **A subset and a word read each other**: `combin::subset(w)` is the set of the letters of a word,
  `combin::word(s)` the increasing word of the elements.

## The classes of objects — `notions/combinatorics/classes.hpp`, `words.hpp`, `permutations.hpp`, `subsets.hpp`

A class is a value that stands for a finite set of objects of one type. One asks it how many they
are, whether an object is one of them, all of them in order — and, for a ranked class, the rank of an
object and the object of a rank.

```cpp
auto const podiums = combin::arrangements(10, 3);     // the words of 3 different letters below 10

cardinal<lever::integer>(podiums);                    // 720, in the ring of the user
podiums.size();                                       // 720, a std::uint64_t
podiums.contains(combin::word{7, 2, 9});              // true
for (combin::word const& podium : podiums) …          // all of them, in the order of the words

rank(podiums, combin::word{7, 2, 9});                 // 527: 527 podiums come before this one
podiums[527];                                         // the word (7, 2, 9)
```

| Class | Its objects | How many | Ranked | Listed (the first classes) |
|---|---|---|---|---|
| `combin::permutations(n)` | the permutations of {0, …, n − 1} (`lever::permutation`) | n! | yes | n = 3: 012 021 102 120 201 210 |
| `combin::derangements(n)` | those with no fixed point | `subfactorial(n)` | no | n = 3: 120 201 |
| `combin::words(n, k)` | the words of length k on {0, …, n − 1}: the maps from k elements to n, the k-tuples | nᵏ | yes | n = 2, k = 3: 000 001 010 011 100 101 110 111 |
| `combin::arrangements(n, k)` | those of k different letters: the injections, the ordered choices of k among n | `falling_factorial(n, k)` | yes | n = 3, k = 2: (0,1) (0,2) (1,0) (1,2) (2,0) (2,1) |
| `combin::combinations(n, k)` | the subsets of k elements of {0, …, n − 1} (`combin::subset`) | `binomial(n, k)` | yes | n = 4, k = 2: {0,1} {0,2} {1,2} {0,3} {1,3} {2,3} |
| `combin::subsets(n)` | every subset of {0, …, n − 1} | 2ⁿ | yes | n = 3: ∅ {0} {1} {0,1} {2} {0,2} {1,2} {0,1,2} |

| Operation | Of | Result |
|---|---|---|
| `cardinal<R>(c)` | every class | the number of objects, in the ring R (as the numbers that count, below) |
| `c.size()` | every class | the same in `std::uint64_t`; `lever::outside_domain` for a class of 2⁶⁴ objects or more |
| `c.contains(x)` | every class | whether x is an object of the class |
| `for (auto const& x : c)`, `c.begin()`, `c.end()` | every class | the objects, in the order of their type |
| `rank(c, x)`, `rank<R>(c, x)` | a ranked class | the number of objects of c before x, in `std::uint64_t` or in the ring R; `lever::outside_domain` when x is no object of c |
| `c[i]` (a `std::uint64_t`), `c[r]` (r in a ring that is ordered: `lever::integer`) | a ranked class | the object of that rank; `lever::outside_domain` when it is no rank of c |

- **Two levels**, the concepts `combin::combinatorial_class` and `combin::ranked_class`. The rank and
  the object of a rank draw an object uniformly (draw a rank), cut a listing in blocks of ranks, keep
  an object as a number, without listing anything; but not every family has them at a fair cost,
  and a class does not promise what it cannot keep. `derangements` is listed, not ranked.
- **The order belongs to the type of the objects, not to the class**: the classes list their
  objects in the order of their type (`x < y`: that of a dictionary for the words and for the
  permutations, by their images; that of the binary writing for the subsets). So every class of one type agrees with the others — the
  derangements come in the order of the permutations, of which they are some — and the rank of x in c
  is the number of objects of c that are below x.
- **Two forms for a number of objects and for a rank.** The machine form (`c.size()`, `rank(c, x)`,
  `c[i]`) is the usual one of a sequence in C++, for a table indexed by the rank; it is checked:
  the class knows from its construction whether its cardinal fits in 64 bits, and on a larger class
  the form is refused, never wrong (20! fits, 21! does not). The form in a ring (`cardinal<R>`,
  `rank<R>`, `c[r]`) holds for a class of any size: the 52! orders of a pack of cards, each with its
  rank in `lever::integer`.
- **The classes work on {0, …, n − 1}**, as `lever::permutation` does: what they give is made of
  indices, applied to one's own sequence by `select` or `permute`. The indices start at 0.
- **The rank of a combination does not depend on n**: {c₁ < … < c_k} has the rank
  C(c₁, 1) + C(c₂, 2) + … + C(c_k, k) (the combinatorial number system), so that the combinations
  among n are the first ones among n + 1. The price: it is not the order of a dictionary on the
  increasing writing, {0,1} {0,2} {0,3} {1,2} …, which other libraries follow (Python's
  `itertools.combinations`).
- **A listing is gone through once**: `c.begin()` is an input iterator, which holds the object that
  it shows and steps to the next one in place (O(1) on average for the six classes: see the heads
  of the files for each cost). The classes are ranges of the standard library.
- **`derangements` goes from a derangement to the next one directly.** Skipping the permutations that
  have a fixed point would not do, though one permutation in e is a derangement: the (n − 1)! that
  fix 0 come first, all together.
- **Conformance**: `lever::conformance::check_combinatorial_class(c)` and `check_ranked_class(c)`
  (`notions/combinatorics/conformance.hpp`) go through a class and compare what it says of its
  objects with what the listing shows — membership, the order, the number of objects, the rank as
  the place in the listing, the two forms of a number against each other;
  `check_ranks_in<I>(c)` does the same for the ranks given in an ordered ring I.
- **An object is made from choices**: `from_choices(c, choose, x)` makes in x the object of c that a
  sequence of choices gives, `choose(m)` being a number below m; it returns false when the choices
  are refused (the derangements refuse a card at its own place). Every object comes from the same
  number of sequences of choices, so that uniform choices give a uniform object: it is how
  [`random`](../random/README.md) draws in a class (`rnd::uniform_in(c, g)`), with no generator
  named here. The choices are those of a pack of cards shuffled and dealt — a permutation is the
  pack, an arrangement its first k cards, a combination their set —; a ranked class that says nothing
  is made from one choice, the rank. `lever::conformance::check_choices(c)` goes through every
  sequence of choices and counts.
- **Not yet**: the involutions, the multisets, the compositions, the Dyck paths, the partitions of a
  set and of an integer, each with its type where it needs one.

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
numbers that count: their ring, their names, the alias), S77 (the classes of objects: the protocol,
the types, the order, the two forms of a rank), S78 (the subset: its operations, their operators and
their names), S79 (an object made from choices; the uniform draws).
