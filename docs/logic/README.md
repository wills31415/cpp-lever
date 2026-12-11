# `logic` — truth that may not be decided

Level L1, stratum M0. Header `<lever/logic.hpp>`, CMake target `lever::logic`.
Example: [`examples/logic/three_valued.cpp`](../../examples/logic/three_valued.cpp).

A comparison that cannot be decided says so (charter §2.1). Two enclosures [1, 3] and [2, 4] of real
numbers do not decide whether the first number is less than the second; [1, 2] and [3, 4] do.

## `lever::tribool` — `<lever/logic/tribool.hpp>`

The result of a question that may not be decided: `true`, `false` or `lever::undecided`.

| Operation | Meaning | Cost |
|---|---|---|
| `tribool t = true;` · `t = lever::undecided;` | from a `bool`, or the third value; `tribool()` is `false` | O(1), `constexpr` |
| `t.is_true()`, `t.is_false()`, `t.is_undecided()` | which value it is | O(1), `noexcept` |
| `!t`, `a && b`, `a \|\| b` | the strong three-valued logic of Kleene (1952, §64): false ∧ undecided = false, true ∨ undecided = true, ¬undecided = undecided; with `bool` operands too | O(1), `noexcept` |
| `if (t)` | explicit conversion to `bool`: the value when decided, **throws `lever::undecidable`** when undecided | O(1) |
| `a == b` | compares the values themselves (`t == lever::undecided`), not their truth: `tribool` is regular | O(1), `noexcept` |

The overloaded `&&` and `||` evaluate both operands (no short circuit). The conversion to `bool` is
explicit, so it happens in a condition and only there, and it never chooses a branch for an
undecided value.

A tribool is the verdict of a rigorous computation: true is proven, false is refuted, undecided is
undecided at the precision of the computation.

## `lever::undecidable` — `<lever/logic/undecidable.hpp>`

The exception thrown when a result that was not decided is used as if it were: an undecided tribool
read as a `bool`, an operation whose argument may lie outside its domain (the square root of a number
known to lie in [−1, 4]), the correct rounding of a number known too loosely. It reports a limit of
the computation, neither a bug of the caller nor a value absent from a type.

It derives from `std::exception` directly, not from `lever::outside_domain`: a result absent from the
domain of an operation and a result not decided are distinct, and one `catch` must not take one for
the other.

## Design

[`design/decisions.md`](../../design/decisions.md): S14 (`logic` and `certified`).
