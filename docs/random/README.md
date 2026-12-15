# `random` — draws with an exact law

Stratum M3 (finite draws: S63). Header `<lever/random>` (it includes the generators), CMake target
`lever::random`. Namespace `lever::random` (alias `rnd`). Examples: [`examples/random/dice.cpp`](../../examples/random/dice.cpp),
[`examples/random/cards.cpp`](../../examples/random/cards.cpp).

**Exact law**: when the generator's words are independent and uniform, every probability is the
exact one — a die gives each face with probability exactly 1/6, not 1/6 up to a bias. A draw is a
function of the generator's words alone, so it gives the same results on every platform, compiler
and option set, and in constant evaluation (charter R3); its **consumption of words** is part of its
specification.

| Function | Draws | Consumption of words |
|---|---|---|
| `random_bits(g)` | 64 uniform bits | one word of a 64-bit generator (⌈64/w⌉ for 2^w values; rejection for other ranges) |
| `uniform_below(n, g)` | an integer uniform on [0, n), n > 0 (narrow contract) | Lemire's method: one word, one more each time a word is rejected, with probability (2⁶⁴ mod n)/2⁶⁴ < n/2⁶⁴ |
| `uniform_int(a, b, g)` | an integer uniform on [a, b], a ≤ b, any integer type of at most 64 bits but `bool` | that of `uniform_below`, or of `random_bits` when [a, b] holds 2⁶⁴ values |
| `uniform_real<T>(g)` | U ∈ [0, 1) rounded **down** to T: each x of T in [0, 1) with probability x⁺ − x, subnormals included; 1 never | words up to the first nonzero one (at most 17 for `double`, 3 for `float`; beyond, the result is +0), then one more with probability 2⁻¹² (`double`) or 2⁻⁴¹ (`float`) |
| `uniform_dyadic<T>(g)` | uniform on the multiples of 2^−p in [0, 1), p the precision of T | one word |
| `bernoulli_trial(num, den, g)` | `true` with probability num/den, 0 ≤ num ≤ den, den > 0 | that of `uniform_below(den, g)` |
| `bernoulli_trial(p, g)` | `true` with probability p, a binary64 number of [0, 1] | one word, one more with probability 2⁻⁶⁴ each time U's word equals p's |
| `shuffle(sequence, g)` | a uniform permutation in place (Fisher–Yates, from the first element on: the element i is exchanged with the element i + `uniform_below(n − i, g)`): a built-in array or a range of random-access iterators (proxies such as `std::vector<bool>`'s refused) | one `uniform_below(m, g)` for m from n down to 2 |

**The shuffle settles the first element first**, then the second, and so on — as cards are dealt:
after k steps the first k elements are k elements of the sequence drawn without replacement, in the
order of their draws. The usual form (Knuth's algorithm P; the shuffles of Python and of NumPy)
settles the last element first: the law is the same, and so are the draws of `uniform_below` and
their order, but the same words of the generator give another permutation (design/decisions.md S79).

## In a class of objects — `notions/random/classes.hpp`

`uniform_in(c, g)` draws an object of a class of [`combinatorics`](../combinatorics/README.md), each
with the same probability exactly.

```cpp
namespace combin = lever::combinatorics;
auto const hand  = rnd::uniform_in(combin::combinations(52, 5), g);   // a hand of 5 cards among 52
auto const order = rnd::uniform_in(combin::permutations(52), g);      // an order of the pack
select(rnd::uniform_in(combin::words(n, n), g), data);                // a bootstrap resample of data
```

The draws are **one experiment seen several ways** — a pack of cards shuffled, dealt, a hand looked
at. On the same words of the generator:

| Class | The object drawn | Draws of `uniform_below` |
|---|---|---|
| `permutations(n)` | the pack shuffled: s(i) is the card that comes to the place i, and `shuffle(v, g)` puts at the place i the element s(i) of v | n − 1: bounds n, n − 1, …, 2 |
| `arrangements(n, k)` | the k first cards dealt, in order: s(0), …, s(k − 1) | the first k of these |
| `combinations(n, k)` | the set of these k cards | the same |
| `derangements(n)` | the shuffle, started again as soon as a card comes to its own place | about 1.7 n on average |
| `words(n, k)` | k letters, each `uniform_below(n, g)` | k, below n |
| `subsets(n)` | each of 0, …, n − 1 kept when `uniform_below(2, g)` is 1: the places of the letters 1 of the word of `words(2, n)` | n, below 2 |
| any other ranked class of fewer than 2⁶⁴ objects | the object of a uniform rank | one, below its number of objects |

- **The identities are part of the specification**: the arrangement is the beginning of the
  permutation, the combination the set of the arrangement, the shuffle the action of the
  permutation (`permute(inverse(s), v)`). No draw is made of a bound 1.
- **With `select`, the samplings of statistics**: without replacement (a combination), the same in
  order (an arrangement), with replacement (a word).
- **The class says how an object is made from choices** (`from_choices`, in `combinatorics`), and
  the choices are drawn here: the uniform law on the class is the image of the uniform law on the
  choices. That law is checked there with no generator, by going through every sequence of choices.
- **k cards cost k draws and a memory in k**, whatever n: a pack of 10¹² cards is not laid out.
- A class with no object has no uniform law: `lever::outside_domain`.
- **Not yet**: the law itself, in `probability` (the probability of an object, of a class within a
  class): a law is there a measure on the line.

## Over exact numbers

Over exact numbers (S60), with the headers of the two libraries, in any order — `<lever/random>`
does not include the number types: the draws read the protocols of `notions/core/exact_number.hpp`,
which `lever::integer` and `lever::rational` declare (and a type of the user may):

- `uniform_below(n, g)` and `uniform_int(a, b, g)` for an unbounded integer (`lever::integer`; m =
  ⌈k/64⌉ words per attempt, fewer than 2m on average);
- `bernoulli_trial(p, g)` for an exact fraction (`lever::rational`): true with probability exactly p.

## Design

[`design/decisions.md`](../../design/decisions.md): S16 (`generators` and `random`), S79 (the shuffle
from the first element on; the uniform draws in a class).
