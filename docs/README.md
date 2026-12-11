# C++ LEVER — documentation

**Library for Exact, Verified and Elegant Reasoning**: a header-only C++23 library for mathematics
and physics. This documentation follows the domains of the library: one folder per domain, one
`README.md` per folder, each with its French translation (`README.fr.md`). The examples it cites are
in [`examples/`](../examples), built and run by the CI as tests; the design of each domain (choices,
algorithms, measurements) is in [`design/decisions.md`](../design/decisions.md), under the charter
[`design/charter.md`](../design/charter.md).

## Using the library

```cmake
find_package(lever REQUIRED)
target_link_libraries(app PRIVATE lever::lever)      # every domain
target_link_libraries(app PRIVATE lever::rational)   # or one domain and what it needs
```

Headers follow the namespace: `#include <lever/rational.hpp>` for a domain, `#include
<lever/rational/rational.hpp>` for one notion of it. Everything is in the namespace `lever`.

## Common conventions

- **Guarantees** (charter §2.1): no result claims more than its guarantee, and the guarantee is
  carried by a type. Without a tag, an operation gives the reference: exact over exact types
  (`integer`, `rational`), correctly rounded over floating-point types. A weaker guarantee is asked
  for with the tag `lever::approximate` (`<lever/core/approximate.hpp>`): `lever::erf(x,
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

## Levels and strata

Each domain has two coordinates (charter §5.1). The letters: L for level, M for mathematics, P for
physics.

- **The technical level** says what kind of code a domain is: **L0** Core (contracts, compiler
  options, the protocols); **L1** Theories (concepts and axioms: logic, sets, algebraic structures);
  **L2** Substrate (the machinery the others are built on: big integers, floating-point arithmetic,
  arrays, generators, constants); **L3** Realizations (the number types and the functions on them);
  **L4** Constructions (generic over the theories: vectors and matrices, polynomials, measures);
  **L5** Physics.
- **The content stratum** says where the domain's notion stands in the order of mathematics: **M0**
  Logic and sets; **M1** Mother structures (order, general algebra, the core of topology); **M2**
  Numbers; **M3** Composite structures; **M4** Analysis; **M5** Geometry; **M6** Randomness; **M7**
  Independent branches; then **P0** Metrology, **P1** Spacetime, **P2** Theories, **P3** Independent
  domains. The substrate (L2) and the core (L0) stand outside the strata.

**The double rule**, checked on the include graph by the CI's Architecture job on every pull request:

1. A domain never includes a domain of a higher stratum: `complex` (M2) cannot include `elementary`
   (M4), whatever it would gain; within a stratum, the includes are declared and acyclic.
2. Theories (L1) and the substrate (L2) ignore each other.
3. Theories (L1), constructions (L4) and physics (L5) include no concrete number type (L3), except
   through a named specialization.

**What it means for a user.** Including a domain brings only what lies below it, so a header costs
what its notion needs. And when two domains must work together — the functions of `elementary` on
the complex numbers of `complex`, on the arrays of `mdarray`, on the enclosures of `certified` — each
reads a protocol defined below both (in `core`), found by argument-dependent lookup or declared by the
type: with the headers of the two domains, in any order, `lever::exp(z, lever::approximate)` works on
a `lever::complex<double>`, and never needs a third header to include by hand (charter §5.2).

Each domain declares its coordinates where it is built, `lever_add_library(<name> LEVEL L3 STRATUM
M2)` in `include/lever/<name>/CMakeLists.txt`, the single source of the checks.

## Domains

Each domain with its coordinates; the rule above is checked on the include graph.

| Domain | Level, stratum | Content |
|---|---|---|
| [`core`](core/README.md) | L0 | contracts, compiler options, counter-based mixing, version |
| [`logic`](logic/README.md) | L1, M0 | three-valued truth values, `undecidable` |
| [`sets`](sets/README.md) | L1, M0 | intervals with honest membership |
| [`algebra`](algebra/README.md) | L1, M1 | structures by explicit opt-in, conformance suites |
| [`bigint`](bigint/README.md) | L2, substrate | natural numbers on 64-bit words |
| [`fpa`](fpa/README.md) | L2, substrate | floating-point arithmetic: error-free transformations, rounding, sums |
| [`numbers`](numbers/README.md) | L2, substrate | named constants: π, e, ln 2… in every type of numbers |
| [`generators`](generators/README.md) | L2, substrate | bit generators: Philox4x64, SplitMix64, xoshiro256++, PCG64 |
| [`mdarray`](mdarray/README.md) | L2, substrate | multidimensional arrays, the index notation, reductions |
| [`integer`](integer/README.md) | L3, M2 | ℤ, closed and exact |
| [`rational`](rational/README.md) | L3, M2 | ℚ, closed and exact; compile-time ratios |
| [`modular`](modular/README.md) | L3, M2 | ℤ/nℤ and the prime fields; primality; Chinese remainders |
| [`complex`](complex/README.md) | L3, M2 | K[i] over a ring; complex<double> correctly rounded |
| [`certified`](certified/README.md) | L3, M2 | real numbers known by an enclosure |
| [`real`](real/README.md) | L3, M2 | computable real numbers |
| [`elementary`](elementary/README.md) | L3, M4 | correctly rounded elementary functions |
| [`special`](special/README.md) | L3, M4 | special functions with published bounds |
| [`random`](random/README.md) | L3, M6 | draws with an exact law |
| [`probability`](probability/README.md) | L3, M6 | laws as objects, random variables |
| [`linear`](linear/README.md) | L4, M3 | Kⁿ and the matrices over any field; exact elimination |
| [`polynomial`](polynomial/README.md) | L4, M3 | K[X] over any ring; division and gcd over a field |
| [`measure_theory`](measure_theory/README.md) | L4, M4 | measures on the line with exact masses |
| [`quantity`](quantity/README.md) | L5, P0 | physical quantities: the number type first, the unit in the type, exact conversions; the SI |

A domain without a link is not documented yet: its headers describe it meanwhile
(`ci/project/documentation_pending.txt` lists them; the CI checks that every domain has its
documentation, its translation and an example).
