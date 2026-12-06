# Design decisions

Decisions taken while building the vertical skeleton (charter §6, step 2), each with its reason
and the alternatives set aside. They follow the charter; where the charter is silent, they are
provisional until the user reviews them (nothing is frozen before v1). Newest last.

## S1 — Map of the skeleton's domains (2026-12-06, validated by the user)

| Domain | Header | Level | Stratum | Depends on | Content |
|---|---|---|---|---|---|
| `algebra` | `<lever/algebra.hpp>` | N1 | M1 | — | structures (`ring`, `commutative_ring`, `field`), explicit opt-in, conformance suites |
| `bigint` | `<lever/bigint.hpp>` | N2 | substrate | — | arithmetic of unsigned big integers (64-bit limbs), no public guarantee |
| `integer` | `<lever/integer.hpp>` | N3 | M2 | — | `lever::integer`, closed and exact, opts in to `commutative_ring` |
| `rational` | `<lever/rational.hpp>` | N3 | M2 | `integer` | `lever::rational`, closed and exact, opts in to `field` |
| `linear` | `<lever/linear.hpp>` | N4 | M3 | — | `vector<K, n>` over any `field` K |
| `quantity` | `<lever/quantity.hpp>` | N5 | P0 | — | `quantity<Dimension, K>`, parameterized by the number type |

Set aside: one `numbers` domain (it would not exercise "within a stratum, only through DEPENDS");
`quantity` in N4/M3 (charter §5.2: all of metrology in P0); `algebra` split per structure right
away (Brooks: wait for the need).

## S2 — Explicit opt-in to a structure

A type adheres to a structure by declaring it, never by having the right operators (charter §4.6:
"structures open by explicit opt-in and conformance suite"): `int` has `+` and `*`, yet it is not
a ring (overflow); `double` is not a field (rounding). Two equivalent ways, one declaration each:

- a member alias in the type: `using lever_structure = lever::structures::field;`
- for a type one cannot edit, a specialization: `template <> struct lever::structure_of<T> { using type = lever::structures::field; };`

Structures are tag types ordered by inheritance (`field` derives from `commutative_ring`, which
derives from `ring`): declaring the most specific one gives the others. The concept (`lever::field<T>`)
is the declaration AND the syntactic requirements (operators, identities); the axioms are checked
by the conformance suite, which every opt-in of the library runs in its tests (charter §7.3: "every
opt-in covered by its conformance suite").

Set aside: detection by operators alone (the charter's honesty invariant: `int` would claim to be a
ring); a trait per structure (`is_field<T> = true`, several declarations for one fact).

## S3 — Conformance suites: deterministic samples, exact verdicts first

A conformance suite checks the axioms of a structure on samples of the type: associativity,
commutativity, distributivity, identities, inverses. Samples come from a generator the test gives
(a function of a 64-bit index), indexed by a counter-based mix in `core` (charter R1: same seed,
same samples, whatever the order). The skeleton's types are exact, so the verdict is exact
equality; certified and approximate verdicts (charter §2.2) come with the first such type. A
failure reports the first counterexample found (the indices of its samples, from which the test
regenerates the values: no printing is required of the type); shrinking it comes with the first
type whose counterexamples are large.

Set aside: a test framework dependency (charter §7.3: "home-made framework; an external test
dependency is reconsidered if it grows"); random seeds per run (R1).

## S4 — A domain's header holds its notions; testing tools are included on purpose

`<lever/algebra.hpp>` includes the structures only; the conformance suites are included where they
are used, `<lever/algebra/conformance.hpp>`. Measured (compile budget, GCC 14, instructions): the
structures cost 112 M, the conformance suites 1.06 G (they need `<string>` to report a
counterexample). Every user of a structure would pay for a tool only tests use.

Set aside: the suites in the relay header (an 8-fold cost for every includer); reports without
`std::string` (a fixed buffer would cut messages; the cost belongs to tests anyway).
