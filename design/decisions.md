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

## S5 — `bigint`: the natural numbers of the substrate, transplanted (2026-12-06)

**Type.** `lever::bigint::natural` in `<lever/bigint.hpp>` (domain `bigint`, N2, substrate): the
natural numbers without bound, as 64-bit words, least significant first, no leading zero word;
regular (copy, assignment, equality), entirely constexpr. The name follows the mathematics (ℕ,
like `integer` and `rational` above it) and the path follows the namespace. Operations: `+ − ×`,
shifts, comparison, Euclidean division (`divide`, `/`, `%`; by a word or by a natural number),
`gcd`, `bit_length`, `bit`, `trailing_zeros`, `words` / `from_words`. Decimal and hexadecimal
writing and reading are in `<lever/bigint/text.hpp>`, outside the domain header (S4: `<string>`
and `<optional>` are paid only by those who write text).

**Compile time** (GCC 14, instructions, `ci/project/compile_budget.yml`): the probe of
`<lever/bigint.hpp>` costs 942 M, of which `<vector>`, the storage, 770 M; it cost 1.44 G with
`<span>` (`words()` now returns `std::vector<word> const&`) and `<algorithm>` (plain loops).
`<lever/bigint/text.hpp>` costs 1.47 G. A storage of its own instead of `std::vector` would be
the next step, if the budget of N2 ever calls for it.

**Portable 128 bits** (`<lever/bigint/word.hpp>`). The 64 × 64 → 128 product and the 128 / 64
division step use `__uint128_t` where `__SIZEOF_INT128__` is defined, except under `_MSC_VER`
(clang-cl would need compiler-rt for the division); MSVC on x86-64 uses `_umul128` and `_udiv128`
at run time and, as they are not constexpr, the portable versions in constant evaluation
(`std::is_constant_evaluated`, more widely available than `if consteval`); every other target uses
the portable versions: products on 32-bit halves, division by Hacker's Delight `divlu` (Warren,
2nd ed., §9-4). The portable versions are tested on every platform, in constant
evaluation and at run time, against the reference vectors. `__uint128_t` rather than
`unsigned __int128`: GCC's -Wpedantic accepts the former, so `__extension__` is not needed.

**Changed from the old code** (class `detail::integers::big` of the old repository, tag v0.6.0):

- 128-bit arithmetic made portable (above); carries and borrows through two-word primitives.
- Algorithm D: the estimate q̂ no longer needs a 128-bit quotient. When u[j+n] = v[n−1], q̂ is
  capped at 2^64 − 1 with r̂ = u[j+n−1] + v[n−1], as Knuth states it; the correction test compares
  the two-word product q̂ · v[n−2] with (r̂, u[j+n−2]) and stops when r̂ overflows.
- Narrow contracts made explicit with `LEVER_PRE` and without `noexcept` (Lakos rule): subtraction
  (b ≤ a), division (divisor ≠ 0), `trailing_zeros` (non-zero). The old `noexcept` on narrow
  in-place operations is gone. Bit positions and shift counts are `std::size_t` (wide contracts),
  no longer `int`.
- Shifts, `+=`, `-=` in place; aliasing (`a += a`, `a *= a`) is correct by construction and tested.
- Decimal conversion: the old `to_string` of `integer` (by 10^19 per step) becomes
  `to_decimal`; reading goes by groups of 19 digits instead of one multiplication per digit. The
  old `decimal.hpp` (format specifications of `std::format` for numbers) belongs to the number
  types, not to the substrate: not transplanted.
- Not transplanted: `signed_big` (signs belong to `integer`, N3), `round_scaled`, `bits_at`,
  `any_below` (correctly rounded conversion to floating point, with the first type that needs it).

**Verification.** `tools/references/bigint.py` writes `tests/bigint/vectors.hpp` from Python's
`int` (independent exact implementation, charter §2.2), deterministically (SplitMix64 of a fixed
seed, a stream and a counter); it selects multi-word divisions that reach each branch of algorithm
D (q̂ capped, corrected, capped then corrected, add back) with a model of the algorithm, and the
References job checks the committed file with `--check`. Property tests (rank 3) and `static_assert`s
complement them; the two preconditions are tested to terminate under `enforce`.

Set aside: `std::uint64_t` operands mixed implicitly (the constructor is explicit: `natural(5)`);
Karatsuba and faster algorithms (measured first, then transplanted or written); an exception for
division by zero in the substrate (the number types check it on entry, charter §4.4, case 3).

## S6 — `integer`: ℤ, closed and exact, transplanted (2026-12-06)

**Type.** `lever::integer` in `<lever/integer.hpp>` (domain `integer`, N3, M2, no `DEPENDS`: the
substrate and `algebra`, a lower stratum, need none): sign and magnitude (`bigint::natural`), zero
never negative, so the defaulted equality is the equality of ℤ. Closed (charter §4.6), regular,
constexpr wherever the substrate is (a value cannot outlive a constant evaluation: it owns an
allocation). It opts in to `structures::commutative_ring` and runs its conformance suite on
samples of both signs, 0, ±1 and up to five words. ℤ is a Euclidean domain: the structure does not
exist yet; it comes, with its suite (division identity, 0 ≤ r < |b|), with the first algorithm
that needs it (gcd, Bézout), and `integer` then declares it.

**No `/` and no `%` between integers.** ℤ is not closed under division: `a / b` is a rational, and
`operator/(integer, integer)` will be defined by the `rational` domain, returning a
`lever::rational` (`rational` depends on `integer`, not the reverse). The Euclidean division is
`div_euclid(a, b)` and `rem_euclid(a, b)`, a = q · b + r with 0 ≤ r < |b| for every sign (the
mathematical definition; C++'s `/` and `%` truncate). b ≠ 0 is a narrow contract (`LEVER_PRE`,
not `noexcept`, tested to terminate under `enforce`), as is k ≥ 0 for `pow(n, k)`: a call that
breaks them is a bug of the caller, not a value to report (charter §4.4, case 1).

**Floating point.** A floating-point value never mixes with an integer in `+ − × /`, compound
assignment, `==` and `<=>`: deleted overloads, so that concepts see the refusal too (a
`static_assert` in a body would make `requires { n + 0.5; }` true); the name of their template
parameter, `floating_point_values_do_not_mix_with_exact_integers`, is the reason, printed by every
compiler (C++26 `= delete("reason")` replaces it once the CI compilers accept it in their
standard mode). Conversions are explicit:

- `integer(x)`: exact, or `std::domain_error` for ±∞, NaN or a fractional part (charter §4.4,
  case 3: the result is absent from ℤ, checked on entry). Any binary type that holds 2^64 (float,
  double, every long double), read in 64-bit words by exact scalings.
- `static_cast<double>(n)`, `static_cast<float>(n)`: correctly rounded, to nearest, ties to even.
  Beyond the largest finite value, ±∞: double represents it and IEEE 754 defines it as the
  correctly rounded result of an overflow (charter §4.4, case 2); the result claims no more than
  double's guarantee (§2.1). A `domain_error` was set aside: ±∞ is a value of the type, and Python's
  `OverflowError` is Python's choice, not IEEE's (the vectors record it as ±∞). Zero gives +0. Other
  floating-point types are refused rather than reached through double (no double rounding).

**Text** is in `<lever/integer/text.hpp>` (S4): `to_decimal(n)` and `from_decimal(text)` (an
optional sign, then digits; `std::optional`), the names of the substrate's.

**Changed from the old code** (`wsl::integer`, tag v0.6.0):

- Division by zero: a narrow contract instead of `std::domain_error`; `pow(n, k)`, a function
  instead of a member, takes any machine integer, with k ≥ 0 a precondition, instead of `unsigned`
  (a negative `int` converted silently).
- Construction from every machine integer, 128-bit ones included where they are integral types;
  from a floating-point value, any width (the old code went through double).
- Conversion to floating point written for integers only (no subnormal can arise): the significand
  and the rounding read on the words, assembled bit by bit (`std::bit_cast`), constexpr; the old
  `round_scaled` (shared with rationals) stays for `rational`.
- `+=`, `-=`, `*=` in place (the old ones rebuilt a value); aliasing (`a += a`, `a -= a`) tested.
- The floating-point refusal: deleted overloads instead of a `static_assert` in a body.
- Not transplanted: the constructor from a decimal string (it threw; `from_decimal` returns an
  optional), conversion to machine integers, `std::format` and `<<` (with the formatting of every
  number type), `operator/` (above).

**Compile time** (GCC 14, `ci/project/compile_budget.yml`): the probe costs 1.43 G instructions, of
which `<stdexcept>`, for `std::domain_error`, 413 M (it includes `<string>`); without it, about
1.02 G.
Open: an exception of the library deriving from `std::exception` (`<exception>` is already paid)
would save it, at the price of a type of our own instead of the standard one.

**Verification.** `tools/references/integer.py` writes `tests/integer/vectors.hpp` from Python's
`int` (rank 1): sums, differences, products, order, Euclidean division (each pair with its four
sign combinations, and exact multiples), gcd, powers, decimal text, and conversion to binary64
(`float(int)`) and back. Binary32, which Python lacks, is chosen by exact distance among the
neighbours of struct's rounding (rank 2: a different algorithm), with the double-rounding traps
(2^128 − 2^103 − 1). `static_assert`s check every operation in constant evaluation.

Set aside: implicit conversion from `bool` and character types (not numbers); `abs`, `sign`, `gcd`
as hidden friends only (`lever::gcd(a, b)` must work: they are namespace functions).
