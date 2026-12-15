# `sets` — intervals, their products, honest membership

Stratum M0, generic. Header `<lever/sets>`, CMake target `lever::sets` (it uses `logic`).
Namespace `lever::sets`. Examples: [`examples/sets/intervals.cpp`](../../examples/sets/intervals.cpp),
[`examples/sets/products.cpp`](../../examples/sets/products.cpp).

## `lever::sets::interval<T>` — `notions/sets/interval.hpp`

An interval of the line, {x : a ≤ x ≤ b}, each bound included, excluded or infinite; `T` is the type
of the bounds. The points are the **integers** when `T` is a type of integers (the machine integers,
`lever::integer`: `sets::discrete_order<T>`), the **real numbers** otherwise (a rational or
floating-point bound denotes its exact value: `interval<double>(0, 0.1)` is [0, x], x the double
nearest 1/10).

```cpp
namespace sets = lever::sets;
sets::interval<double> const unit(0, 1);                 // [0, 1]
sets::interval<double>(sets::open(0), 1);                // ]0, 1]
sets::interval<double>(0, sets::infinity);               // [0, +∞[: an infinite side is open
sets::interval<int>(sets::open(0), 3);                   // ]0, 3] = [1, 3] in ℤ
sets::interval<lever::rational>(3, 1).is_empty();        // a > b: the empty set
```

| Operation | Result | Cost |
|---|---|---|
| `interval(a, b)`, with `sets::open(a)` or `sets::infinity` on either side; `interval(x)` = [x, x]; `interval()` = ∅ | the interval, normalized (empty when a > b, or a = b with an open side) | O(1) comparisons of `T` |
| `contains(x)` | x ∈ I, of the type of the comparisons of x with the bounds: `bool` for doubles, integers, rationals; `lever::tribool` for `real` and `certified` numbers | two comparisons |
| `subset_of(J)`, `I == J`, `is_empty()` | decided (`bool`) | O(1) comparisons |
| `intersection(I, J)`, `convex_hull(I, J)` | I ∩ J; the smallest interval containing both | O(1) comparisons |
| `difference(I, J)` | I ∖ J: at most two disjoint intervals, a `finite_union` (below) | O(1) comparisons, an allocation |
| `lower()`, `upper()`, `lower_is_open()`, `upper_is_open()`, `bounded_below()`, `bounded_above()` | the bounds and their kind | O(1) |

- **Bounds**: `T` must be totally ordered with `bool` comparisons, so that emptiness, inclusion and
  equality are decided. A value converts to `T` implicitly only when every value converts exactly
  (an `int` bound for `interval<double>`, not for `interval<float>`: write `0.0f`); never from a
  floating-point type to an integer type.
- **Exceptional values**: ±∞ of a floating-point type means an unbounded side, like
  `sets::infinity`; +∞ as a lower bound or −∞ as an upper bound give the empty set. A NaN bound
  violates a precondition (`LEVER_PRE`).
- **Mixing**: a number type that does not mix with the bounds is refused at compile time (a `double`
  in an interval of rationals: convert it exactly, with `rational(x)`).

## `lever::sets::infinity` — `notions/sets/infinity.hpp`

The symbol +∞ (and `-sets::infinity`): no number of any type, it says that a side is unbounded, and
it is the infinite value of a measure (`measure_theory`). A side at ±∞ is always open.

## `lever::sets::discrete_order<T>` — `notions/sets/discrete.hpp`

Whether the values of `T` are the integers. True for the machine integers (not `bool`); a type of
integers declares itself beside its definition (`lever::integer` does).

## The product — `notions/sets/product.hpp`

`product(A, B, …)` is the cartesian product A × B × …, the set of the points (x, y, …) with x ∈ A,
y ∈ B…; `power<n>(A)` is Aⁿ.

```cpp
auto const r = sets::product(sets::interval<int>(0, 2), sets::interval<int>(0, 3));   // [0, 2] × [0, 3]
r.contains(1, 2);                                       // (1, 2) ∈ r
r.contains(std::array{1, 2});  r.contains(std::tuple{1, 2});   // the same point
sets::power<3>(sets::interval<int>(0, 1));              // [0, 1]³
sets::product(sets::interval<rational>(0, 1), sets::interval<int>(0, 5));   // a part of ℚ × ℤ
```

One notion, as in mathematics:

- **The power is a product**: `power<n>(A)` is the product of n sets A, and equal to
  `product(A, …, A)`.
- **The product is associative**: a factor that is itself a product is spliced in, so that
  `product(product(A, B), C)` is `product(A, B, C)`; a product is one flat list of factors, and a
  product of one set is that set.
- **The set does not choose the type of its points**: a point is whatever has n coordinates — the
  coordinates themselves, a tuple, a pair, an array. As an interval takes any number that compares
  with its bounds, and with the same honesty: the membership is the conjunction of those of the
  coordinates, a `bool`, or a `lever::tribool` when one of them may not be decided.

| Operation | Result |
|---|---|
| `product(A, B, …)`, `power<n>(A)` (n ≥ 1) | the product; its type is a `sets::product_set` |
| `P.contains(x, y, …)`, `P.contains(point)` | (x, y, …) ∈ P |
| `P.subset_of(Q)`, `P == Q`, `P.is_empty()` | decided (`bool`); a product with an empty factor is the empty set |
| `intersection(P, Q)` | the product of the intersections of the factors |
| `difference(P, Q)` | P ∖ Q, a `finite_union` of disjoint products: at most two for each factor that is an interval |
| `auto const& [a, b] = P;`, `get<i>(P)` | the factors, as those of a tuple |

The factors are any sets: intervals of different bounds, other families to come. Every operation
asks each factor once.

## The finite unions and the semiring of sets — `notions/sets/finite_union.hpp`, `semiring.hpp`

The difference of two intervals is no interval in general, but it is at most two of them, disjoint:
`difference(I, J)` gives a `sets::finite_union`, a finite union of sets of a family, pairwise
disjoint.

```cpp
auto const rest = difference(sets::interval<int>(0, 10), sets::interval<int>(3, 4));   // [0, 2] ∪ [5, 10]
for (sets::interval<int> const& piece : rest) …         // its pieces: [0, 2], then [5, 10]
rest.contains(7);  rest.is_empty();
```

A family that holds the empty set, the intersection of two of its sets, and in which a difference
is finitely many of its sets, disjoint, is a **semiring of sets** (the concept
`sets::semiring_of_sets<S>`): the intervals are one, and the products of sets of semirings too —
the boxes of ℝⁿ. It is the family on which a measure is given (Carathéodory's extension starts from
a function additive on a semiring).

The finite unions of the sets of a semiring are the **ring** that it generates: they hold the union,
the intersection and the difference of two of them. Each operation has an operator and a name, as
for `combin::subset`:

```cpp
using I = sets::interval<int>;
auto const a = I(0, 3) | I(7, 9);                         // [0, 3] ∪ [7, 9]
a & I(2, 8);  a - I(1, 1);  a ^ I(3, 7);  a | I(4, 6);    // [2, 3] ∪ [7, 8]; …; [0, 9]
complement(a);                                            // ]−∞, −1] ∪ [4, 6] ∪ [10, +∞[
```

| Operation | Result |
|---|---|
| `a \| b`, `union_of(a, b)` | A ∪ B |
| `a & b`, `intersection(a, b)` | A ∩ B (of two sets of the family: a set of the family) |
| `a - b`, `difference(a, b)` | A ∖ B |
| `a ^ b`, `symmetric_difference(a, b)` | A Δ B, the points of exactly one of the two |
| `complement(a)` | the complement in the whole space, for a family that has one (`S::entire()`) |
| `a.subset_of(b)`, `a == b`, `a.is_empty()`, `a.contains(x)` | decided as for the sets of the family |
| `for (S const& piece : a)` | the pieces: sets of S, none empty, pairwise disjoint |

and `|=`, `&=`, `-=`, `^=`. They take sets of the family and finite unions alike: a set of the family
is the union of one piece (of none when it is empty), implicitly.

- **`==` is the equality of sets, whatever the pieces**: two finite unions are equal when neither has
  a point that the other lacks. On the line the pieces are kept in a **normal form** — in increasing
  order, two intervals that touch made one (in ℤ, [0, 3] ∪ [4, 6] is [0, 6]) —; the unions of
  products have none, the same set being cut in several ways.
- **Costs**, for unions of p and q pieces: membership p memberships; the intersection p · q
  intersections; the union, the difference, the inclusion and the equality p · q differences of sets
  at most.

## Conformance — `notions/sets/conformance.hpp`

`lever::conformance::check_set_operations<S>(draw_set, draw_point, options)` checks intersection,
inclusion, equality, emptiness and the convex hull against membership, on samples drawn by index.
With `tribool` memberships, a law is refuted only when both of its sides are decided and differ (the
verdict "certified" of charter §2.2).

`lever::conformance::check_semiring_of_sets<S>(draw_set, draw_point, options)` checks the difference:
its pieces are not empty, in A, apart from B and from each other; x ∈ A ∖ B exactly when x ∈ A and
x ∉ B; A ∖ A = ∅, A ∖ ∅ = A; A ⊆ B exactly when A ∖ B = ∅; and the laws of the finite unions that the
semiring generates (membership of a union and of a symmetric difference, A ∪ B = B ∪ A,
(A ∪ B) ∖ B = A ∖ B, A Δ B = (A ∪ B) ∖ (A ∩ B)…).

## Design

[`design/decisions.md`](../../design/decisions.md): S20 (`sets` and `measure_theory`), S80 (the product,
the finite unions, the semiring of sets), S82 (the ring of the finite unions).
