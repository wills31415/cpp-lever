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

## Domains

Each domain has a technical level (N0 core to N5 physics) and a content stratum (M0 logic and sets
to M6 randomness, P0 metrology), checked on the include graph (charter §5.1).

| Domain | Level, stratum | Content |
|---|---|---|
| [`core`](core/README.md) | N0 | contracts, compiler options, counter-based mixing, version |
| [`logic`](logic/README.md) | N1, M0 | three-valued truth values, `undecidable` |
| [`sets`](sets/README.md) | N1, M0 | intervals with honest membership |
| [`algebra`](algebra/README.md) | N1, M1 | structures by explicit opt-in, conformance suites |
| [`bigint`](bigint/README.md) | N2, substrate | natural numbers on 64-bit words |
| [`fpa`](fpa/README.md) | N2, substrate | floating-point arithmetic: error-free transformations, rounding, sums |
| [`numbers`](numbers/README.md) | N2, substrate | named constants: π, e, ln 2… in every type of numbers |
| [`generators`](generators/README.md) | N2, substrate | bit generators: Philox4x64, SplitMix64, xoshiro256++, PCG64 |
| [`mdarray`](mdarray/README.md) | N2, substrate | multidimensional arrays, the index notation, reductions |
| [`integer`](integer/README.md) | N3, M2 | ℤ, closed and exact |
| [`rational`](rational/README.md) | N3, M2 | ℚ, closed and exact; compile-time ratios |
| [`modular`](modular/README.md) | N3, M2 | ℤ/nℤ and the prime fields; primality; Chinese remainders |
| [`complex`](complex/README.md) | N3, M2 | K[i] over a ring; complex<double> correctly rounded |
| [`certified`](certified/README.md) | N3, M2 | real numbers known by an enclosure |
| [`real`](real/README.md) | N3, M2 | computable real numbers |
| [`elementary`](elementary/README.md) | N3, M4 | correctly rounded elementary functions |
| [`special`](special/README.md) | N3, M4 | special functions with published bounds |
| [`random`](random/README.md) | N3, M6 | draws with an exact law |
| [`probability`](probability/README.md) | N3, M6 | laws as objects, random variables |
| [`linear`](linear/README.md) | N4, M3 | Kⁿ and the matrices over any field; exact elimination |
| [`polynomial`](polynomial/README.md) | N4, M3 | K[X] over any ring; division and gcd over a field |
| [`measure_theory`](measure_theory/README.md) | N4, M4 | measures on the line with exact masses |
| [`quantity`](quantity/README.md) | N5, P0 | physical quantities: the number type first, the unit in the type, exact conversions; the SI |

A domain without a link is not documented yet: its headers describe it meanwhile
(`ci/project/documentation_pending.txt` lists them; the CI checks that every domain has its
documentation, its translation and an example).
