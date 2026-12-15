# C++ LEVER — documentation

**Library for Exact, Verified and Elegant Reasoning**: a header-only C++23 library for mathematics
and physics. This documentation follows the libraries of LEVER, grouped by domain: one folder per
library, one `README.md` per folder, each with its French translation (`README.fr.md`). The examples
it cites are in [`examples/`](../examples), built and run by the CI as tests; the design of each
library (choices, algorithms, measurements) is in [`design/decisions.md`](../design/decisions.md),
under the charter [`design/charter.md`](../design/charter.md).

## Using the library

```cmake
find_package(lever REQUIRED)
target_link_libraries(app PRIVATE lever::lever)      # every library
target_link_libraries(app PRIVATE lever::rational)   # or one library and what it needs
```

One header per library, without extension, as in the standard library: `#include <lever/rational>`.
It is the only one to include: the files it gathers, the notions (`include/lever/notions/`), are named
in these pages to say where the code is, never to be included. With a bare include path
(`-I include`), without CMake, every header is there. Everything is in the namespace `lever`.

## Common conventions

- **Guarantees** (charter §2.1): no result claims more than its guarantee, and the guarantee is
  carried by a type. Without a tag, an operation gives the reference: exact over exact types
  (`integer`, `rational`), correctly rounded over floating-point types. A weaker guarantee is asked
  for with the tag `lever::approximate` (`notions/core/approximate.hpp`): `lever::erf(x,
  lever::approximate)` is within its published bound, and `lever::erf(x)` is refused at compile time
  while no correctly rounded erf exists. A comparison that cannot be decided says so
  (`lever::tribool`, `lever::undecidable`).
- **Contracts** (charter §4.4): a function with a narrow contract checks its precondition with
  `LEVER_PRE`, according to `LEVER_CONTRACT_SEMANTIC` (ignore, observe, enforce, quick-enforce; by
  default enforce, and ignore under `NDEBUG`), identical in every translation unit. A result absent
  from its type is a reported error (an exception or a result type).
- **Reproducibility** (charter R1–R3): the same bits on every platform and compiler of the CI, for
  any number of threads; randomness is counter-based (`lever::mix`).
- **Compiler options** (charter §4.1): options that break a guarantee are refused at compile time
  when the compiler announces them, and covered by tests otherwise; subnormals flushed to zero are
  refused at run time.
- **`constexpr`** wherever the standard allows it.

## Domains, libraries, notions

Three words (design/decisions.md S61, S62; charter §5):

- A **domain** is a field of mathematics or of physics, as a course names it (linear algebra,
  probability). Domains classify the libraries, in the index below; they stand side by side and use
  one another, and no rule of inclusion bears on them.
- A **library** is the unit of LEVER: its one public header `<lever/<library>>`, its target
  `lever::<library>`, its folder of this documentation, its declared dependencies without a cycle. A
  domain may have several libraries, each placed by what it needs, not by its domain: the complex
  numbers are in `complex`, their functions in `elementary_functions`.
- A **notion** is a header inside a library: a type, or a family of functions. A user includes
  libraries, never a notion; the libraries include one another's notions.

## Strata and the generic mark

Each library has a stratum, and may bear the generic mark (charter §5.1). The letters: M for
mathematics, P for physics.

- **The content stratum** says where the library's notions stand in the order of mathematics, by
  what the definition of its object requires: **M0** Logic and sets (truth values and sets); **M1**
  Mother structures (axioms, with no model: order, general algebra, the core of topology); **M2**
  Numbers (a number system built with no polynomial and no matrix: integers, quotients, fractions,
  the real numbers, pairs, enclosures); **M3** Finite mathematics (finitely many numbers or
  elements, with no limit: polynomials, matrices, finite draws — and the numbers that need them,
  such as finite fields); **M4** Analysis (a limit: convergence, derivative, integral, measure);
  **M5** Branches (beyond analysis, one more notion: differential geometry, probability…; no order
  among them); then **P0** Metrology, **P1** Spacetime, **P2** Theories, **P3** Independent domains.
  A domain may therefore span several strata: the determinant of a matrix is finite mathematics,
  its eigenvalues are analysis. Two kinds of libraries stand outside the strata: the core
  (contracts, compiler options, the protocols), on which everything stands, and the substrate,
  placed by need and not by its object — what the others are built on, the machinery of machine
  computation (big integers, floating-point arithmetic, arrays, generators, constants). The order is a diamond at its base: the
  substrate and the theories (M0, M1) both stand on the core and ignore each other; the numbers (M2)
  stand on both.
- **The generic mark** says what kind of code a library is. A generic library names no concrete
  type of numbers: it is written over the theories (the strata M0 and M1: logic, sets, algebraic
  structures), and so works for a type its user writes — vectors and matrices, polynomials,
  measures, physical quantities. The others are concrete: the number types and the functions on
  them.

**The double rule**, checked on the include graph by the CI's Architecture job on every pull request:

1. A library never includes against the order of the strata: `complex` (M2) cannot include `elementary_functions`
   (M4), whatever it would gain; and the substrate and the theories ignore each other.
2. A generic library includes no concrete library of the strata, except through a named
   specialization.
3. Every dependency between libraries is declared where the library is built, and every declaration
   is used; the declared dependencies have no cycle.
4. Every generic library is tested with types written as a user would write them — a finite field,
   a ring that is no field, an ordered field of fractions — that the library has never seen
   (`tests/support/foreign.hpp`).

**What it means for a user.** Including a library brings only what lies below it, so a header costs
what its notions need. And when two libraries must work together — the functions of `elementary_functions` on
the complex numbers of `complex`, on the arrays of `mdarray`, on the enclosures of `certified` —
each reads a protocol defined below both (in `core`), found by argument-dependent lookup or declared
by the type: with the headers of the two libraries, in any order, `lever::exp(z,
lever::approximate)` works on a `lever::complex<double>`, and never needs a third header to include
by hand (charter §5.2).

Each library declares its domain, its stratum, the generic mark and its dependencies where it is
built, `lever_add_library(<name> DOMAIN linear_algebra STRATUM M3 GENERIC DEPENDS algebra)` in
`include/lever/notions/<name>/CMakeLists.txt`, the single source of the checks.

## Libraries, by domain

Each library with its coordinates, under its domain; the rule above is checked on the include graph.
This index is written from the libraries' declarations and from the title of each page
(`python3 ci/project/documentation.py --write-index`; the CI checks it).

<!-- index: begin -->
### Foundations

| Library | Stratum | Alias | What it gives |
|---|---|---|---|
| [`logic`](logic/README.md) | M0, generic | — | truth that may not be decided |
| [`sets`](sets/README.md) | M0, generic | — | intervals, their products, honest membership |

### Numbers

| Library | Stratum | Alias | What it gives |
|---|---|---|---|
| [`big_integers`](big_integers/README.md) | substrate | `bigint` | natural numbers without bound |
| [`floating_point_arithmetic`](floating_point_arithmetic/README.md) | substrate | `fpa` | floating-point arithmetic |
| [`numbers`](numbers/README.md) | substrate | — | named mathematical constants |
| [`certified`](certified/README.md) | M2 | — | real numbers known by an enclosure |
| [`complex`](complex/README.md) | M2 | — | K[i] over a ring or a number type |
| [`integer`](integer/README.md) | M2 | — | ℤ, closed and exact |
| [`modular`](modular/README.md) | M2 | — | ℤ/nℤ and the prime fields |
| [`rational`](rational/README.md) | M2 | — | ℚ, closed and exact |
| [`real`](real/README.md) | M2 | — | computable real numbers |

### Algebra

| Library | Stratum | Alias | What it gives |
|---|---|---|---|
| [`algebra`](algebra/README.md) | M1, generic | — | structures by explicit opt-in |
| [`polynomial`](polynomial/README.md) | M3, generic | — | K[X] over a ring |

### Linear algebra

| Library | Stratum | Alias | What it gives |
|---|---|---|---|
| [`mdarray`](mdarray/README.md) | substrate | — | multidimensional arrays and the index notation |
| [`linear_algebra`](linear_algebra/README.md) | M3, generic | — | Kⁿ and the matrices over any field |

### Combinatorics

| Library | Stratum | Alias | What it gives |
|---|---|---|---|
| [`combinatorics`](combinatorics/README.md) | M3, generic | `combin` | the finite objects that are counted, listed and drawn |

### Analysis

| Library | Stratum | Alias | What it gives |
|---|---|---|---|
| [`elementary_functions`](elementary_functions/README.md) | M4 | — | correctly rounded elementary functions |
| [`measure_theory`](measure_theory/README.md) | M4, generic | `meas` | measures with exact masses, on the line and on products |
| [`special_functions`](special_functions/README.md) | M4 | — | special functions with published bounds |

### Probability

| Library | Stratum | Alias | What it gives |
|---|---|---|---|
| [`generators`](generators/README.md) | substrate | — | sources of random bits |
| [`random`](random/README.md) | M3 | `rnd` | draws with an exact law |
| [`probability`](probability/README.md) | M5 | `proba` | laws and random variables |

### Metrology

| Library | Stratum | Alias | What it gives |
|---|---|---|---|
| [`quantity`](quantity/README.md) | P0, generic | — | physical quantities |

### Infrastructure

| Library | Stratum | Alias | What it gives |
|---|---|---|---|
| [`core`](core/README.md) | — | — | what every library relies on |
| [`version`](version/README.md) | — | — | the version of C++ LEVER |
<!-- index: end -->

A library without a link is not documented yet: its headers describe it meanwhile
(`ci/project/documentation_pending.txt` lists them; the CI checks that every library has its
documentation, its translation and an example).
