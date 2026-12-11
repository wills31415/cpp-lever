# `sets` — intervals with honest membership

Level L1, stratum M0. Header `<lever/sets.hpp>`, CMake target `lever::sets` (it uses `logic`).
Namespace `lever::sets`. Example: [`examples/sets/intervals.cpp`](../../examples/sets/intervals.cpp).

## `lever::sets::interval<T>` — `<lever/sets/interval.hpp>`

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

## `lever::sets::infinity` — `<lever/sets/infinity.hpp>`

The symbol +∞ (and `-sets::infinity`): no number of any type, it says that a side is unbounded, and
it is the infinite value of a measure (`measure_theory`). A side at ±∞ is always open.

## `lever::sets::discrete_order<T>` — `<lever/sets/discrete.hpp>`

Whether the values of `T` are the integers. True for the machine integers (not `bool`); a type of
integers declares itself beside its definition (`lever::integer` does).

## Conformance — `<lever/sets/conformance.hpp>`

`lever::conformance::check_set_operations<S>(draw_set, draw_point, options)` checks intersection,
inclusion, equality, emptiness and the convex hull against membership, on samples drawn by index.
With `tribool` memberships, a law is refuted only when both of its sides are decided and differ (the
verdict "certified" of charter §2.2).

## Design

[`design/decisions.md`](../../design/decisions.md): S20 (`sets` and `measure_theory`).
