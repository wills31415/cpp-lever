# `mdarray` — multidimensional arrays and the index notation

Substrate. Header `<lever/mdarray>`, CMake target `lever::mdarray`.
Example: [`examples/mdarray/index_notation.cpp`](../../examples/mdarray/index_notation.cpp).

An array is an **indexed family**, a function I → T on a product of finite sets: every operation acts
**pointwise**, in the algebra of T^I (`A * B` is the pointwise product; the matrix product is written
with axes). Mathematics as on the blackboard, at the speed of the hand-written loop.

## Arrays, views, index sets

| Type | Meaning |
|---|---|
| `lever::mdarray<T, Extents, Layout = layout_right>` | the owning array (the meaning of the proposed `std::mdarray`): regular — deep copy, assignment, `==` the equality of two arrays; a built-in array when every extent is static (no allocation, entirely `constexpr`: 3 × 3 tensors), the heap otherwise; literals from rank 2 (`{{1, 2}, {3, 4}}`) |
| `lever::mdarray_view<T, Extents, Layout>` | a window on a memory (the meaning of `std::mdspan`): copying it copies the reference; no equality |
| `lever::extents<I, E…>`, `lever::dims<N>` | the index set [0, n₀) × ⋯ × [0, n_{N−1}): each extent static or `lever::dynamic_extent` |
| `layout_right`, `layout_left`, `layout_stride` | row-major (the default), column-major, any strides |
| `lever::mdposition`, `lever::mddisplacement` | positions and displacements, the affine model of `std::chrono` (position − position = displacement) |

```cpp
lever::mdarray<double, lever::dims<2>> a(3, 4);                 // 3 × 4, zeros
lever::mdarray<double, lever::extents<std::size_t, 3, 3>> g;    // 3 × 3, no allocation
a[1, 2] = 7.0;                                                  // narrow contract: the position lies in the index set
```

Operations between arrays of different shapes: static extents that differ are refused at compile time;
dynamic ones throw `lever::shape_mismatch` (one comparison per dimension).

**Other families as arrays** (S51): `lever::as_mdarray(x)` is a view, without copy, of any family
that declares the protocol `lever::contiguous_row_major` of `notions/core/shape.hpp` — a
`lever::matrix`, or a type of the user. Static extents are kept; the view writes into x unless x is
const; a temporary is refused (its elements die with it). No header beyond the two libraries'.

```cpp
lever::matrix<rational, 2, 2> a{{1, -2}, {-3, 4}};
lever::mdarray h = lever::as_mdarray(a) * lever::as_mdarray(a);   // the Hadamard product, 2 × 2
auto v = lever::as_mdarray(a);
v[i, j] = lever::where(v[i, j] < 0, rational(0), v[i, j]);        // writes into a
```

## Whole-array expressions

`a * b + 1` is an **expression**: nothing is computed until something receives it — an array
(`lever::mdarray c = …`, `c = …`), a reduction (`lever::sum(a * b)`) — and then in **one loop**, without
temporaries, at the speed of the hand-written loop (design/decisions.md S19).

- **Named**, `auto e = a + b;` is a live formula: evaluated at each use with the values of that moment,
  an operand like a named array (borrowed), copied with what it holds. `lever::mdarray c = a + b;` is the
  value, computed now (free on small arrays). An expression must not outlive the arrays it borrows:
  Clang warns when one is returned borrowing a local array (`return x + 1.0;`), a temporary being
  owned (`return make(n) + 1.0;` is fine).
- **Aliasing**: `x = x * 2 + y` writes in place; an expression that reads the target elsewhere than at
  the element written is computed into a temporary first (value semantics).
- **Writing** an expression into an array: only when the conversion is exact for every value (ints into
  doubles, not int64 into doubles nor doubles into floats or ints); `lever::cast<T>(…)` converts
  explicitly, in both worlds (`notions/mdarray/cast.hpp`). Positions and counts are bounded by the
  lengths, so they write into doubles: `a[i] = i`, `h[i, j] = 2 * i + j`,
  `c[i] = lever::count[j](m[i, j] > 0)` (their range checked once per statement: within ±2⁵³, ±2²⁴
  for float).
- **Integers of different signedness**: two arrays whose common type would be unsigned (−1 + 0u) are
  refused; a scalar adopts the arrays' integer type when it fits (`counts + 1`), and violates a contract
  otherwise.

## The index notation — `notions/mdarray/indexed.hpp`

```cpp
using namespace lever::axes;                         // i, j, k…: predefined axes
c[i, k] = a[i, j] * b[j, k];                         // j absent on the left: summed (a matrix product)
y[i] = A[i, j] * x[j] + b[i];                        // (Ax)ᵢ + bᵢ
double n2 = x[i] * x[i];                             // Σ xᵢ²
A[i, i] = 1;  d[i] = A[i, i];  c[i, j] = a[i] + b[j];  // the diagonal, broadcasting
h[i, j] = 1.0 / (i + j + 1);                         // axes as values: their positions
```

- **The left-hand side decides**: its axes are loop axes, never summed. An axis absent on the left
  appears **at least twice** on the right (guard 1: a forgotten axis is never summed silently) and is
  summed over the **smallest subexpression that holds all its written occurrences**, whatever the
  operations: `exp(x[j] * y[j])` is exp(Σ xⱼyⱼ), `exp(x[j] * y[j]) * z[j]` is Σ exp(xⱼyⱼ) zⱼ.
- **Equivalences**: for a loop axis, indexing commutes with every pointwise operation:
  `a = exp(x * y)` ≡ `a[i] = exp(x[i] * y[i])` ≡ `a[i] = exp(x * y)[i]`.
- **Axes as values**: an axis is its position, a `std::ptrdiff_t` from 0, and an occurrence like any
  other (`double m = p[k] * k;` is an expectation); its length comes from an array where it labels a
  dimension.
- **A name closes its axes**: `auto dot = x[j] * y[j];` is Σⱼ xⱼyⱼ, computed where it is used, as a
  scalar; `auto e = a[j];` (j once) is refused at its use.
- **From the index notation to an array**: `lever::make_mdarray[i, j](a[i] + b[j])`, the family
  (aᵢ + bⱼ)ᵢⱼ as a new array (the brackets give the order of its dimensions).
- **Refused, each with a message that names the rule** (compile time): an axis once (guard 1), an axis
  bound by a reduction reused outside it (guard 3), an axis that labels no dimension, static lengths that
  differ, a sum of truth values, a whole array mixed with the index notation (`v * x[i]`: index it),
  computed indices (`x[i + 1]`: not yet, design/decisions.md S26).
- Sums are taken in a **fixed order** (row-major, a pairwise tree): the same bits whatever the layout
  (charter §2.3).

## Reductions, comparisons, masks

The reducers are the objects of [`core`](../core/README.md) — between parentheses values, between
brackets axes:

```cpp
lever::sum(x);  lever::max(a, 0.0);  lever::argmax(a);             // whole arrays, elementwise
r[i] = lever::sum[j](a[i, j]);  r[i] = lever::argmax[j](a[i, j]);  // along axes
auto n = lever::count[i](x[i] == y[i]);  bool ok = lever::all(a <= b);
lever::max(i, j);                                                   // the larger of two positions
```

Empty sets: Σ is 0, Π is 1, `all` true, `any` false, `count` 0; `min`, `max`, `argmin`, `argmax` need
an element (narrow contract); a NaN wins. Comparisons of whole arrays give **masks** (`a < b`: the set
{a < b}); `a == b` stays the equality of two arrays, `lever::equal(a, b)` the elementwise one. In a
numeric operation a truth value is an Iverson bracket (`(x > 0) * x`); a sum of truth values is
refused — `count`, `all` and `any` say what is meant. `lever::where(c, x, y)` selects.

## Functions

The elementary and special functions apply to arrays and to the index notation with the headers of
the libraries alone (`lever::exp(x)`, `lever::exp(x[i])`, see [`elementary_functions`](../elementary_functions/README.md)): every
family of `mdarray` defines the protocol `lever_map` of `notions/core/pointwise.hpp` (S53);
a function of the user goes through `lever::vectorize(f)`: `soft[i] = f(x[i]) / lever::sum[j](f(x[j]))`.

**Common subexpressions.** A function of the library repeated in a statement on the same values is
computed once per element: `c = lever::exp(x) / (1.0 + lever::exp(x))` costs one `exp`, as does
`e * e` for a named `e = lever::exp(x)`. Decided once per statement, the values unchanged (the same
bits). A function of the user is called at each occurrence, as written, unless its type declares
itself pure (`using lever_pure = void;`). Whole arrays for now; the index notation follows (S37).

## Design

[`design/decisions.md`](../../design/decisions.md): S19 (arrays, expressions), S21 (positions, axes,
the index notation), S22 (comparisons, masks), S26 (the notation settled), S28 (the reducers), S29
(`make_mdarray`, `cast`, exact conversions), S33 (named expressions), S34 (signedness).
