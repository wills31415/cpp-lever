# `algebra` — structures by explicit opt-in

Level L1, stratum M1. Header `<lever/algebra>`, CMake target `lever::algebra`.
Example: [`examples/algebra/finite_field.cpp`](../../examples/algebra/finite_field.cpp).

## Declaring a structure — `notions/algebra/structures.hpp`

A type adheres to a structure **by declaring it**, never by merely having the operators: `int` has
`+` and `*` but overflows, so it is no ring; `double` rounds, so it is no field (charter §4.6). One
declaration per type, in the type or, for a type one cannot edit, beside it:

```cpp
struct gf7 { using lever_structure = lever::structures::field; … };
template <> struct lever::structure_of<other> { using type = lever::structures::field; };
struct plane { using lever_structure = lever::structures::vector_space<gf7>; … };
```

Structures are ordered by inheritance: declaring the most specific one gives the others.

| Tag (`lever::structures::`) | Concept (`lever::`) | Syntax required besides the declaration |
|---|---|---|
| `ring` | `ring<T>` | regular, `+`, `−`, unary `−`, `·`, `T(0)`, `T(1)` from `int` |
| `commutative_ring` | `commutative_ring<T>` | as `ring` |
| `field` | `field<T>` | and `/` by a nonzero element |
| `vector_space<K>` | `vector_space<V, K>` | regular, `+`, `−`, unary `−`, `k * v` and `v * k`, the zero vector `V()`; K a field |
| `algebra_over<K>` (a `ring` and a `vector_space<K>`) | `algebra_over<A, K>` | both: the square matrices Kⁿˣⁿ |

`lever::adheres_to<T, S>` says whether T declares S or a more specific structure. A concept checks the
declaration and the syntax, all at compile time; the **axioms** are checked by the conformance
suites, which every opt-in of the library runs in its tests. The results of the operations may be
lazy expressions that convert to T.

A property of a field that constructions read: `lever::minus_one_is_square<K>::value`, declared by
the fields that know it (`rational`: no; `modular<p>`: p = 2 or p ≡ 1 mod 4), and the concept
`lever::minus_one_not_square<K>`. K[i] is a field exactly when −1 is not a square in K
([`complex`](../complex/README.md)).

## Conformance suites — `notions/algebra/conformance.hpp`

| Function (`lever::conformance::`) | Checks |
|---|---|
| `check_ring<T>(draw)`, `check_commutative_ring<T>(draw)`, `check_field<T>(draw)` | the axioms on triples of samples |
| `check_vector_space<V, K>(draw_vector, draw_scalar)` | the axioms on vectors and scalars |
| `check_algebra_over<A, K>(draw_element, draw_scalar)` | the ring and vector space axioms, and k(ab) = (ka)b = a(kb) |
| `check_encloses_field<T>(draw)` | for enclosures of real numbers (`lever::certified<F>`): each axiom's two sides must not be certainly different (the verdict "certified", charter §2.2) |

`draw` is a function of a 64-bit index; samples are drawn at `lever::mix(seed, index)`, so the same
seed gives the same samples in any order (charter R1). `options` sets the number of cases (256) and
the seed (0). The result is a `report`: `passed`, the number of cases, and on failure `axiom`, the
first axiom that failed, and `counterexample`, the indices of its samples — data, not a text: whoever
shows it composes the message (S62). The verdict is exact equality for exact types. The suites come
with `<lever/algebra>`: a structure and what checks it are one thing (charter §4.6).

## Design

[`design/decisions.md`](../../design/decisions.md): S2 (explicit opt-in), S3 (conformance suites),
S8 (the vector space as a template tag), S62 (the suites in the library, the report as data).
