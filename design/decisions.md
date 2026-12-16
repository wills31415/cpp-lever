# Design decisions

Decisions taken while building the vertical skeleton (charter §6, step 2), each with its reason
and the alternatives set aside. They follow the charter; where the charter is silent, they are
provisional until the user reviews them (nothing is frozen before v1). Newest last.

**Words (S61).** Until S60, "domain" names what is called a *library* since S61: the unit that
`lever_add_library` declares (`integer`, `linear`…). Since S61 a *domain* is a field of mathematics or
of physics, which classifies the libraries, and a *notion* is a header inside a library. The entries
S1 to S60 are kept as they were written.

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

## S8 — `linear`: Kⁿ over any field, the vector space structure as a template tag



**The structure** (charter §4.7: needed to state Kⁿ). A vector space is a structure *over a field*:
(Z/7Z)² and Q² are vector spaces over different fields, and a type is one over the field of its
scalars only. The tag is therefore a template, `lever::structures::vector_space<K>`, formed only for
a field K (`vector_space<int>` is ill-formed: there is no vector space over `int`). The opt-in is
unchanged (S2): `using lever_structure = lever::structures::vector_space<K>;`, and
`adheres_to<V, structures::vector_space<K>>` holds when the declared tag derives from that one. The
concept `lever::vector_space<V, K>` is `field<K>`, the declaration, and the syntax (`+`, binary and
unary `-`, `k * v` and `v * k`, `==`, `V()` as the zero vector). Its conformance suite,
`check_vector_space<V, K>(sample_vector, sample_scalar)`, checks the abelian group, the two
distributivities, (ab)u = a(bu), 1u = u and ua = au, on vectors and scalars drawn at independent
indices of the same counter-based stream (S3); a counterexample names both sets of indices.

**`lever::vector<K, n>`** is regular, built from exactly n components (a constraint, so the traits
say so too; explicit for n = 1, so that a scalar never silently becomes a vector), or `vector()` for
zero. `v[i]` has the narrow contract `i < n` (`LEVER_PRE`, never `noexcept`: Lakos rule). Every
operation is `constexpr`; division by a scalar delegates to K's division and its precondition.
`dot(u, v)` is the standard bilinear form Σ uᵢvᵢ, documented as symmetric and bilinear, not an inner
product (over Z/7Z, (1, 2, 3) is orthogonal to itself). `linear` (N4) includes `core` and `algebra`
only (double rule), and its tests use a toy Z/7Z with explicit opt-in until `rational` exists.

**Eager evaluation for now.** Each operation returns a new vector at once: `x = a + b + c` makes two
loops and a temporary. Lazy expressions (charter §4.2: "to be measured") come as a later step, measured
on this domain against this eager baseline; the concepts already accept results that only convert to
V (S2), so the change will not alter them.

**Storage: a built-in array, not `std::array`.** Measured (compile budget, GCC 14, pinned container):
the probe `#include <lever/linear.hpp>` costs 420.8 M instructions with `<array>` (which alone costs
343 M above the baseline), 168.9 M with `K[n]`. Nothing is lost at run time (same code, see below).
K⁰ keeps one slot, never exposed and always K(), so that the zero space is still a regular type. The
N4 budget is 340 M (about twice the measurement, ci/project/compile_budget.yml).

**Pit of success, measured** (charter §4.5):

- *Length*: `auto w = u + v;` against the hand-written loop
  `std::array<K, 3> w; for (std::size_t i = 0; i < 3; ++i) w[i] = u[i] + v[i];`, one expression
  against a declaration, a loop and an index that can go wrong.
- *Speed*: for K = Z/7Z and n = 3, Apple Clang 21 at `-O2` on x86-64 emits the same 54 instructions
  for both, identical line by line.
- *Error message*: `lever::vector<int, 3> v{1, 2, 3};` gives, with Apple Clang 21 (source excerpts
  omitted):

  ```
  int_vector.cpp:4:12: error: constraints not satisfied for class template 'vector' [with K = int, n = 3]
  include/lever/linear/vector.hpp:20:11: note: because 'int' does not satisfy 'field'
  include/lever/algebra/structures.hpp:90:17: note: because 'adheres_to<int, structures::field>' evaluated to false
  include/lever/algebra/structures.hpp:70:22: note: because 'std::derived_from<declared_structure_t<int>, lever::structures::field>' evaluated to false
  <libc++>/__concepts/derived_from.h:27:24: note: because 'is_base_of_v<lever::structures::field, void>' evaluated to false
  ```

  The first two lines say what is wrong (`int` is no field); the next ones say why (no declaration),
  which is the honest reason: `int` has the operators but not the laws. The hand-written loop over
  `int` compiles and overflows silently.

Set aside: one non-template tag `vector_space` with the field as a separate trait (the field is part
of the structure; with template tags, a type that is a vector space over two fields, as ℂ over ℝ and
over ℂ, can declare a tag deriving from both); `std::array` storage (cost above); a static_assert in an unconstrained constructor for the number
of components (a clearer message, but `std::constructible_from` would lie, charter §2.1).

## S7 — `rational`: ℚ, closed and exact, transplanted (2026-12-06)

**Type.** `lever::rational` in `<lever/rational/rational.hpp>`, which `<lever/rational.hpp>`
includes with the compile-time `ratio` (S7a); the domain `rational` (N3, M2) now declares
`DEPENDS integer`. A numerator and a denominator, `lever::integer`, always normalized (gcd 1,
denominator > 0), so that the defaulted equality is the equality of ℚ. Closed (charter §4.6),
regular, constexpr wherever `integer` is. It opts in to `structures::field` and runs `check_field`
on 512 cases: 0, ±1, small fractions, and up to 4 words over up to 3, of both signs. `quantity`
still includes `<lever/rational/ratio.hpp>` only: it does not pull `integer` (its probe stays at
162 M instructions instead of about 1.5 G).

**Errors are signaled, not narrow contracts.** Charter §4.4 names this very case
(`rational(1)/0`, case 3: a result absent from the type, reported, checked on entry). A zero
denominator in `rational(p, q)`, a division by zero (between rationals, or `integer / integer`),
`inverse(0)` and `pow(0, k)` for k < 0 throw `std::domain_error`; every contract of the type is
wide. The check is one test against zero, negligible beside the operation (cost rule of §4.4). The
Euclidean division of `integer` keeps its narrow contract (S6): there the caller asks for a
quotient and remainder that exist for no b = 0, whereas a / b is the operation of the field and
its result is simply absent from ℚ. The `field` concept only requires that dividing by zero not be
relied upon; a signal is stronger than a precondition, so `rational` satisfies it. Set aside: a
result type (`std::expected`; `a / b` would no longer be a rational, nor read like mathematics,
nor satisfy `field`); a narrow contract (the charter names the case); a library exception type
(the open question of S6 applies unchanged: `std::domain_error` for now, as `integer`).

**Construction and conversions.** Implicit and exact from machine integers, from `integer` and
from a `ratio` (ℤ ⊂ ℚ; the conversion announced by S7a and charter §5.5: `rational x = 1/3_q;`).
`rational(p, q)` normalizes. Explicit from a floating-point value of any binary type that holds
2^64 (float, double, every long double): its exact value, a dyadic rational, by doublings that are
exact; ±∞ and NaN throw `std::domain_error`. A floating-point value never mixes in `+ − × /`,
compound assignment, `==` and `<=>`: deleted overloads whose parameter is named
`floating_point_values_do_not_mix_with_exact_rationals` (as S6). `static_cast<double>(x)` and
`static_cast<float>(x)` are correctly rounded (to nearest, ties to even), subnormals included;
beyond the largest finite value, ±∞ (IEEE 754 overflow, as S6); a nonzero value that rounds to
zero keeps its sign (−0 for a negative one, as IEEE 754 and Python's `float(Fraction)`). No
conversion to `long double` (as `integer`), and none to `integer`: `floor`, `ceil` and `trunc` say
how to round.

**Operations.** `+ − × /` by the reduced formulas of Knuth (*The Art of Computer Programming*,
vol. 2, §4.5.1): for a/b + c/d, g = gcd(b, d), t = a(d/g) + c(b/g), and only gcd(t, g) remains to
divide out; for a product, the cross gcds first, so the result is coprime without a final gcd.
Comparison: signs, then equal denominators, then the cross products. `abs`, `sign`, `inverse`;
`pow(x, k)` for every machine integer k up to 64 bits (|k| computed without overflow for the most
negative one; already normalized, gcd(p^k, q^k) = 1); `floor`, `ceil`, `trunc` returning
`integer`. **`operator/(integer, integer)` returns a `rational`** (announced by S6), a namespace
function of this domain, so `integer(1) / 3` and `6 / integer(4)` are rationals; with
`<lever/integer.hpp>` alone there is still no `/` between integers.

**Text** (`<lever/rational/text.hpp>`, S4): `to_decimal(x)` writes `"p/q"`, or `"p"` when q = 1.
Reading is `from_decimal<rational>(text)`: an integer as `from_decimal` reads it, optionally
followed by `/` and a non-zero denominator of digits; `"2/4"` is 1/2. The template argument names
the type read, because `from_decimal(text)` already returns an integer and a return type does not
overload; the integer's reading is unchanged. Set aside: a name per type
(`rational_from_decimal`), a static member (`rational::from_decimal`).

**Changed from the old code** (`wsl::rational`, tag v0.6.0):

- `+ − ×`: Knuth's reduced formulas instead of a gcd of the full cross products; `<=>` by signs and
  equal denominators before cross-multiplying.
- `pow(x, k)` a function taking any machine integer instead of a member taking `int` (whose
  negation overflowed for the most negative value).
- From floating point: any binary type, exactly (the old code went through double and decoded its
  bits); to floating point: written on the substrate, the exponent from the bit lengths and one
  comparison, one division at the scale of the result, the rounding read on its remainder; the old
  `round_scaled` with sticky bits is not needed. Values beyond the range or below half the least
  subnormal return at once (no shift by a huge count).
- `trunc` and `inverse` added; refusals of floating point by deleted overloads (S6) instead of a
  `static_assert` in a body.
- Not transplanted: `std::format`, `<<`, decimal rounding (`to_string(q, digits)`,
  `round_decimal`, `decided`): with the formatting of every number type and the certified types.

**Compile time** (GCC 14, `ci/project/compile_budget.yml`): the probe of `<lever/rational.hpp>`
costs 1479.5 M instructions, 45 M above `integer`'s 1434.5 M; the N3 budget, 2.9 G, holds both
(51 %) and is kept.

**Verification.** `tools/references/rational.py` writes `tests/rational/vectors.hpp` (130 KB) from
Python's `fractions.Fraction` (rank 1): sums, differences, products and quotients (with x − x,
x / x and division by zero), order, `floor`, `ceil`, `trunc`, conversion to binary64
(`float(Fraction)`, its overflow checked against the exact threshold) and to binary32 (rank 2:
exact distance among the neighbours of struct's rounding) at the boundaries (ties, subnormals,
underflow to ±0, overflow), the exact value of binary64 patterns, powers with negative exponents,
and decimal text (`str(Fraction)`). `static_assert`s check every operation in constant
evaluation. `lever::vector<rational, 3>` (the first concrete field of `linear`) and quantities over
`rational` run their vector space conformance suites.

**Open, for the user: a default number type for `3 * si::metre`.** S9 expected an integer scalar
to give a `quantity<D, rational>`. Not done: `quantity` (N5, P0) would name a concrete N3 type and
include `<lever/rational/rational.hpp>` (a second named specialization, which pulls `integer` and
the substrate: about 1.5 G instructions instead of 162 M for every user of quantities). The rule of
S9 stands: `rational(3) * si::metre` names its number type, and `3 * si::metre` is refused.

## S7a — `rational`, first part: the compile-time `ratio` and the literal `_q`

The domain `rational` (N3, M2) starts with the fixed-size compile-time rational of charter §5.5;
`lever::rational`, unbounded over `lever::integer`, joins it later (S7), with `DEPENDS integer`.

**`lever::ratio`**: the name of the notion (a ratio of two integers), short in signatures
(`template <ratio y>`), and distinct from the number type `lever::rational`. Two `std::int64_t`,
`num` and `den`, always normalized (gcd 1, `den > 0`), so that equal values are equal template
arguments (`tag<2/4_q>` is `tag<1/2_q>`). It is a structural type, hence public members: they are
read-only by convention, the constructors normalize and assigning a member does not (declared
risk; no structural type can hide its members). Range: ±(2⁶³ − 1); −2⁶³ is excluded, so that
negation and absolute value never overflow.

**Consteval, everything**: construction, `+ - * /`, unary `+ -`, `< <= > >=` (defaulted `==` is
constexpr). During constant evaluation, a result out of range or a division by zero calls a
non-constexpr function named after the cause (`ratio_overflows_std_int64`,
`ratio_division_by_zero`): a compile error that names the cause, never a wrong value (charter
§2.1). Intermediates are reduced first (`(max/2)·(2/max)` = 1 compiles); the order is exact over
the whole range (continued fractions, no cross-multiplication). **At run time, arithmetic is
refused** (a consteval call with run-time operands does not compile): a ratio is a constant that
can be copied and read at run time, nothing more. Arithmetic on rationals at run time is the job of
`lever::rational` (unbounded); a narrow contract here would either cost a check per operation or
let a wrong value through in release builds.

**Conversions**: from every integer type except `bool`, implicit (ℤ ⊂ ℚ), so that one template
parameter `ratio y` takes `pow<2>` and `pow<1/3_q>` alike; nothing converts from a floating-point
type. `ratio` does not opt in to `field`: a field needs its arithmetic at run time
(`lever::rational` will). The conversion to `lever::rational` comes with it (charter §5.5:
"converted to `rational` elsewhere").

**The literal**: `n_q` (in `lever::literals`) is n/1, so `1/3_q` is an `int` divided by a ratio,
and `-1/3_q` is (−1)/3. Declared trap: integer operations before the first ratio stay integer
operations (`1/2/3_q` is `(1/2)/3` = 0); write `1/(2*3_q)` or `1/6_q`.

Compile budget: the probe `<lever/rational.hpp>` costs 123.2 M instructions (GCC 14, mostly
`<concepts>`); the N3 budget is 250 M, to be raised if `integer` and `lever::rational` need it.

Set aside: `std::ratio` (a type, not a value: no `pow<1/3_q>`, no readable arithmetic);
`__int128` intermediates (absent from MSVC); constexpr operations with a narrow contract at run
time (see above); an aggregate (unnormalized values would be distinct template arguments).

## S9 — `quantity`: dimensions as values, quantities over any field, coherent SI units

**Dimensions are values** of a structural type, `lever::dimension`: seven `ratio` exponents of the
base quantities (L, M, T, I, Θ, N, J, in the order of the SI Brochure), multiplied, divided,
raised to `pow<y>` and `root<y>` at compile time, exactly (charter §5.5). The dimensions form a
vector space over ℚ written multiplicatively; as values they read like physics:
`quantity<dimensions::length / dimensions::time, K>`, `pow<1/2_q>(dimensions::area) ==
dimensions::length`, `(voltage / root<2>(frequency)).time == -5/2_q`. Named constants in
`lever::dimensions`: the seven base quantities, `dimensionless`, and a few derived ones (area,
volume, frequency, velocity, acceleration, momentum, force, pressure, energy, power, electric
charge, voltage, resistance). Set aside: a type per dimension (`dimension<ratio...>`), which
needs `decltype` to combine and gives no shorter messages.

**`lever::quantity<D, K>`**: a value of K in the coherent SI unit of D. **K is a `field`**
(charter §5.2 point 5): today `lever::test::modular<p>`, soon `lever::rational`. A floating-point
type is no field (charter §2.1); it needs the approximate structures that come with `fpa`, and
quantities will accept them then. One dimension gives a vector space of dimension 1 over K, by
explicit opt-in (`structures::vector_space<K>`), covered by its conformance suite in the tests.
Operations: `+`, `-` and `==` between quantities of one dimension only (a constraint,
`same_dimension<A, B>`: `requires { l + t; }` is false, the traits do not lie); `*` and `/`
combine dimensions; scalar multiplication on both sides and division by a scalar (an `int`
converts to K there, as in K); order (`< <= > >=`) only when K has one (`std::totally_ordered`;
Z/pZ has none). The value is private: `.value()` exists for a dimensionless quantity only, so a
length is read through a unit, `(d / si::metre).value()`. Every operation is constexpr and costs
O(1) operations of K.

**Units**: `lever::unit<D>`, an empty constant; units multiply and divide like their dimensions.
`lever::si` (`<lever/quantity/si.hpp>`) names the seven base units and the coherent derived units
hertz, newton, pascal, joule, watt, coulomb, volt and ohm, from their definitions; the content is
dated: SI Brochure, 9th edition, 2019 (`si::brochure_edition`, `si::brochure_year`). Only coherent
units for now: a unit with a factor (kilometre, minute) needs an exact factor in K, with
`lever::rational`.

**How the number type is chosen**: K is the type of the scalar, `k * unit` with K deduced from k:
`auto v = K(3) * si::metre / si::second`. A plain `3 * si::metre` is refused (an `int` is no
field: it would overflow and truncate silently) — the shortest *safe* writing wins (charter
§4.5). When `lever::rational` exists, an integer scalar is to give a `quantity<D, rational>`
(ℤ ⊂ ℚ, exact), so that `3 * si::metre` becomes the shortest writing and stays safe; until then
the scalar names its field.

**Powers and roots** (charter §5.5, compile-time forms only for quantities): `pow<y>(q)` has
dimension D^y and value x^y. For an integer y the value lies in K (repeated squaring; for y < 0,
1/x^|y| through K's division and its precondition). For any other y it does not in general
(√2 ∉ ℚ, and over Z/pZ half the elements have no square root), so `pow<1/2_q>(q)` is refused at
compile time (`requires (y.is_integer())`), and `root<y>` is not offered on quantities; a number
type that offers roots (`real`, certified or approximate types) will lift the refusal for itself.
The dimension of a root is computed on dimensions themselves, exactly.

**Double rule**: `quantity` (N5, P0) includes `core`, `algebra` and `<lever/rational/ratio.hpp>`
(N3), the last as a named specialization (`// lever: specialization`, rule 3): the exponents of a
dimension are rationals by definition, not a parameter of the theory.

**Compile budget**: the probe `<lever/quantity.hpp>` costs 158.9 M instructions (GCC 14); the N5
budget is 320 M.

**Pit of success, measured** (charter §4.5):

- *Length*: `auto v = (d + e) / t;` with `d, e` lengths and `t` a time, against the bare field
  `gf7 v = (d + e) / t; // m/s`, the same expression, where the units become a comment no compiler
  checks.
- *Speed*: for K = Z/7Z, Apple Clang 21 at `-O2` on x86-64 emits the same 112 instructions for
  both, identical line by line.
- *Error message*: adding a length to a time, `auto s = d + t;`, gives with Apple Clang 21:

  ```
  error: invalid operands to binary expression ('quantity<dimension{{1, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 1}}, lever::test::modular<7>>' and 'quantity<dimension{{0, 1}, {0, 1}, {1, 1}, {0, 1}, {0, 1}, {0, 1}, {0, 1}}, lever::test::modular<7>>')
  include/lever/quantity/quantity.hpp:140:26: note: candidate template ignored: constraints not satisfied [with A = dimension{{1, 1}, …}, B = dimension{{0, 1}, {0, 1}, {1, 1}, …}, K = lever::test::modular<7>]
  include/lever/quantity/quantity.hpp:139:14: note: because 'same_dimension<dimension{{1, 1}, …}, dimension{{0, 1}, {0, 1}, {1, 1}, …}>' evaluated to false
  ```

  and with GCC 16, `no match for 'operator+'`, then `required for the satisfaction of
  'same_dimension<A, B>'` with the same values. The cause is named (`same_dimension`); the
  dimensions are printed as their seven exponents (L M T I Θ N J, each `{num, den}`), which
  compilers print as members, not as `L` and `T`. A clearer text needs `= delete("reason")`
  (C++26), once every compiler of the CI offers it.

Set aside: `static_assert` in an unconstrained `operator+` (a clearer message, but the traits
would lie, as in S8); a default number type today (`int` overflows; `double` is no field; the
default waits for `lever::rational`); a public constructor from K (the unit would be implicit; `k *
unit` says it); refusing quantities over Z/pZ (a field is a field; physics over a finite field is
odd but exact, and it is the only exact field of the skeleton today).

## S10 — `fpa`: floating-point arithmetic, transplanted (2026-12-06)

**Domain.** `lever::fpa` in `<lever/fpa.hpp>` (N2, substrate, `DEPENDS bigint`: the double-word
product of `<lever/bigint/word.hpp>`, portable to MSVC, rather than a 128-bit integer of its own),
the theory of binary floating-point numbers (Muller et al., *Handbook of Floating-Point
Arithmetic*, 2nd ed., 2018) for `float` (binary32) and `double` (binary64), `binary_format<T>`:

- representation (`<lever/fpa/representation.hpp>`): `exponent`, `ulp` (Goldberg), `successor`,
  `predecessor` (nextUp, nextDown), written on the bit patterns;
- error-free transformations (`error_free.hpp`): `two_sum` (Knuth), `fast_two_sum` (Dekker),
  `two_product` (hardware fma, or Dekker's product with Veltkamp's splitting: the same bits),
  `unfused_mul`, results as `rounded_with_error<T>`;
- directed rounding without touching the rounding mode (`rounding.hpp`, charter §4.8): `add`,
  `subtract`, `multiply`, `divide`, `sqrt`, `round<T>` in the directions `to_nearest`,
  `toward_zero`, `toward_positive`, `toward_negative`: the result to nearest, then the sign of its
  exact error (an error-free transformation, or a long accumulator near the subnormals) chooses
  the neighbour; everything constexpr (an integer square root in constant evaluation);
- correctly rounded sums (`sum.hpp`): `sum(range, direction)` over Kulisch's long accumulator in
  Neal's small superaccumulator form, his large superaccumulator beyond 16384 terms of a range of
  known size (the same bits); the accumulators are means, in `detail` (`accumulator.hpp`).

**Contracts.** `fast_two_sum` (|a| ≥ |b| or a = 0) and `two_product` (a finite product and, unless
a factor is zero, exponent(a) + exponent(b) ≥ −969 in binary64, −101 in binary32, so that the
error is a floating-point number) have narrow contracts: `LEVER_PRE`, not `noexcept` (Lakos rule),
both tested to terminate under `enforce`. Every other function has a wide contract and is
`noexcept`, except `sum`, which may allocate the large accumulator. `two_sum` is wide: for a sum
that overflows or a non-finite operand, `rounded` is the IEEE 754 sum and `error` is NaN.

**Charter §4.1, per compiler** (`<lever/fpa/environment.hpp>`, included by every fpa header):

| | Detectable options | Clang's undetectable options | Contraction into an fma |
|---|---|---|---|
| GCC | refused (`<lever/core/floating.hpp>`, which fpa includes) | none: GCC announces them | `unfused_mul` |
| Clang, Apple Clang | `-ffast-math`, `-ffinite-math-only` refused | protected regions | `unfused_mul` |
| MSVC | `/fp:fast` refused | none | `fp_contract(off)` in the regions |

- *Protected regions.* Every fpa header is enclosed in `LEVER_FPA_PROTECTED_BEGIN` / `_END`. Clang:
  `#pragma float_control(precise, on, push)`, which clears the fast-math flags of every operation
  written in the region (LLVM keeps them per instruction, so they stay cleared once inlined into
  code compiled with the options; the inliner also clears the caller's function-level flags), then
  `#pragma clang fp contract(off)`, since `float_control` re-enables contraction within an
  expression; `float_control(pop)` restores the includer's settings, contraction included
  (checked on the IR: `a * b + c` after the pop is still an `fmuladd` under `-ffp-contract=on`).
  MSVC: `float_control(precise, on, push)` and `fp_contract(off)`; its float_control stack does not
  hold `fp_contract`, which the end restores from `_M_FP_CONTRACT` (defined under `/fp:contract`).
  `fenv_access` is not needed: fpa neither reads nor changes the floating-point environment (the
  subnormal check reads volatile values). GCC has no pragma that keeps inlining
  (`#pragma GCC optimize` prevents it); its options are all detectable, and refused.
- *Contraction.* Under `-ffp-contract=fast`, LLVM's code generator fuses a product and a sum
  whatever the pragma says (measured with Apple Clang 21: `a * b + c` written under
  `fp contract(off)` becomes `vfmadd213sd` with `-march=x86-64-v3`), and so does GCC. Every product
  whose rounded value an algorithm relies on (Veltkamp's splitting, the products of Dekker's
  product and of the directed operations) goes through `detail::unfused_mul`, an empty asm
  statement that hides the product from the optimizer, at no cost in instructions. MSVC has no
  inline assembly on x86-64: there the `fp_contract(off)` of the region is what holds (checked by
  the MSVC FMA job, `/fp:contract`, not locally).
- *Excess precision* (x87): `__FLT_EVAL_METHOD__ != 0` is refused; `float` and `double` must be
  IEEE 754 binary32 and binary64 (`static_assert`).

**Undetectable-options variant** (charter §4.1: "a CI job compiling the `fpa` tests under the
undetectable options"). `tests/CMakeLists.txt` builds every test of the domains listed in
`LEVER_UNDETECTABLE_OPTIONS_DOMAINS` (`fpa`) a second time, as `<name>.undetectable_options`, with
`-fassociative-math -freciprocal-math -fno-signed-zeros -fno-trapping-math -ffp-contract=fast`,
with Clang and Apple Clang only, labelled `floating-options`: they run in the Release jobs of the
latest versions, with the refusal tests, and must pass; `build.sh` does not even build them
elsewhere (`-DLEVER_UNDETECTABLE_OPTIONS_TESTS=OFF`). No new job: the inventory is unchanged. The
variant was checked to catch a missing protection: with the regions emptied, `error_free`,
`rounding` and `rounding_modes` fail under the options at `-O2` (Apple Clang 21), while
`representation` and `sum`, written on bits, pass. The refusal tests of the detectable options now
include `<lever/fpa.hpp>` too (`fpa.floating_refused.*`). GCC with the same options is refused at
compile time and needs no variant.

**Subnormals** (charter §4.1: "a single check, before any exact or certified function, that
refuses"). Every public function of fpa calls `detail::require_subnormals()`: the environment is
examined once per program, at the first call (`lever::subnormals_preserved()` in a function-local
static), and when it flushes subnormals to zero (FTZ/DAZ), fpa refuses to run: the program prints
why and terminates. Later calls cost a load and a branch; constant evaluation skips the check;
internal calls go through unchecked functions of `detail`. `unfused_mul` alone does not check: it
claims nothing but the absence of fusion. The functions written on bit patterns check too, although
their algorithm needs no arithmetic: the compiler assumes gradual underflow and LLVM turns a test
of the bits (|x| = 0) into a floating-point comparison, which a processor that reads subnormals as
zero gets wrong (measured with Apple Clang 21 at `-O2`: `ucomisd` against zero; under DAZ,
`successor(2⁻¹⁰⁷⁴)` gave 2⁻¹⁰⁷⁴). Declared limit: a mode set after the first call (in that thread or
in another) is not seen. Tested: `fpa.subnormals_refused.{two_sum,add,successor,sum}` switch the
processor to FTZ/DAZ and must terminate with the message (x86-64 and ARM64; the mode switch moved
from the core test to `tests/support/flush.hpp`). The rounding mode is assumed to be the default one
(to nearest, ties to even) and is not checked: fpa never changes it.

**Changed from the old code** (`wsl::floating_point_arithmetic`, tag v0.6.0):

- MSVC is supported (the old code refused every compiler but GCC and Clang): the protected regions
  above; no `__int128` (bigint's portable double-word product for the accumulator; `add_at` on
  64-bit words; the constant-evaluation square root on 64-bit words, its remainder staying below
  2^56); `std::sqrt` and Dekker's product instead of `__builtin_sqrt` and `__builtin_fma`.
- The local protections of charter §4.1 (the old code refused `-ffast-math` and
  `-ffinite-math-only` only, and relied on the asm barrier).
- A bug: `two_product` with a zero factor and the other beyond 2^995 gave a NaN error on the path
  without fma (Veltkamp's splitting overflowed: x86-64 without FMA, and constant evaluation); a
  zero factor now gives (a·b, +0). Found by the reference vectors.
- Narrow contracts made explicit (`fast_two_sum`, `two_product`), the old `noexcept` removed; the
  directed operations check the product is finite before calling `two_product`.
- Representation and the classifications of the directed operations read bit patterns (`exponent`
  no longer compares with 0).
- `sum` takes any range with member `begin()` and `end()`, and arrays, braced lists included
  (`fpa::sum({a, b, c})`), without `<ranges>` (`std::ranges::input_range`) and `<memory>`
  (`std::make_unique`): alone they cost 1.69 G and 3.33 G instructions of compile time (GCC 14),
  each beyond the N2 budget; the large accumulator is owned by a local object that deletes it.
- The exponent bounds of `two_product` (−969, −101) are kept; the exact ones are emin + p − 1
  (−970, −103).
- Not transplanted: Ziv's multiprecision fixed point (`detail/fixed_point.hpp`), used only by the
  elementary functions, and the parts of `detail/primitives.hpp` shared with the special functions
  (double-double, scaling by powers of two, Payne–Hanek's 128-bit integers, mixed arguments): they
  come with the domains that use them.

**Verification.** `tools/references/fpa.py` writes `tests/fpa/vectors.hpp` (210 KB, bit patterns)
from exact values (`fractions.Fraction`, `math.isqrt` for √) rounded by the script in the four
directions, overflow and signed zeros included (rank 1): representation, `two_sum`,
`two_product`, the five directed operations on 160 pairs per format (special values, ties,
cancellations, subnormals, overflow), `round<float>`, and sums of up to 13 terms. The script's
rounding is itself checked against Python's (`float(Fraction)`, `math.fsum`, `math.nextafter`,
`math.ulp`, `math.frexp`). The tests check the tables at run time and in constant evaluation (by
chunks: each a constant evaluation of its own, as compilers bound the steps of one); the old tests
are transplanted as rank 2 and 3 checks: representation against `<cmath>`, directed rounding
against the processor set to each rounding mode (`fesetround`, `#pragma fenv_access(on)` for
MSVC), error-free transformations and sums checked exactly by the long accumulator, the
accumulators against `lever::integer` (instead of `__int128`). They pass under GCC 16 (`-O1`,
sanitizers, `enforce`; and `-O2 -march=x86-64-v3 -ffp-contract=fast`, the FMA variant: the same
bits) and Apple Clang 21 (Release with the undetectable-options variant, FMA, and both together).

**Compile time** (GCC 14, `ci/project/compile_budget.yml`): the probe of `<lever/fpa.hpp>` costs
309.0 M instructions, 16 % of the N2 budget, which is kept; it cost 380.8 M with `<utility>`
(for `std::declval` alone, replaced by a declared function in `detail`).

Set aside: checking only the functions computed by the processor (the bit-level ones are not
immune, above); `lever::subnormals_preserved()` at every call (producing a subnormal costs a
microcode assist of the order of a hundred cycles on x86-64, more than the operations themselves);
a narrow contract on the environment (`LEVER_PRE` is ignored in release builds: a flushing
environment would go unnoticed, where the charter says "refuses"); an exception (the functions are
`noexcept`, and the environment is not a value); `#pragma GCC optimize("fp-contract=off")`
(prevents inlining).

## S11 — Precompiled headers: measured, not adopted yet (2026-12-06)

Charter §7.3: "precompiled headers: measured on the skeleton; if adopted, only stable ones, added
to the include closure of each test". Measured (Apple Clang 21, `-j4`, cold build of the 43 test
executables, Release): 8.6 s without, 3.2 s with one shared PCH of `<lever/rational.hpp>`,
`<lever/linear.hpp>`, `<lever/quantity.hpp>`, `<lever/algebra/conformance.hpp>` (−63 %).

But a shared PCH changes what a test means: `tests/integer/floating.cpp` checks that `integer /
integer` does not exist without `<lever/rational.hpp>`; with the PCH it exists and the test fails.
This is the charter's condition made concrete: a PCH may only hold headers already in the include
closure of every test that uses it. Not adopted now: in the CI a job spends about a minute
installing its toolchain and seconds compiling, so the gain is small today; to revisit when
compilation dominates, with one PCH per group of tests sharing a closure (computable from the
include graph that the test selection already reads).

## S12 — Lazy expressions: measured on Kⁿ, decision deferred to the first dynamic array (2026-12-06)

Charter §4.2: lazy expressions are "to be measured" on the skeleton. Measured (Apple Clang 21,
`-O2`, x86-64, 200 000 iterations, three runs):

| K | `r = a + b + c` (eager) | hand-written loop | gap |
|---|---|---|---|
| Z/7Z (no allocation) | same 54 instructions for `u + v` | | 0 (S8) |
| `lever::rational` (heap) | about 3 070 ns | about 2 650 ns | +16 % |

With a heap-backed K the eager form pays for its whole temporary vectors. The pit of success
(charter §4.5: "at the speed of the hand-written code") is not met there yet. Two remedies, to
measure before choosing: operators that reuse an rvalue operand's storage (`(a + b) + c` adds `c`
into the temporary), the smaller change; or lazy expressions owning their operands (§4.2), which
also fuse loops and matter most for large dynamic arrays (mdarray). Deferred to the first dynamic
array, where the difference is largest; Kⁿ stays eager.

## S13 — `elementary`: correctly rounded elementary functions, transplanted (2026-12-06)

**Placement** (charter §5.1–§5.2). The domain `elementary` (`<lever/elementary.hpp>`, N3
Realizations, M4 Analysis): the functions realize the elementary functions of analysis on the
number types float and double, so they are realizers of ef at N3, in the stratum of their
mathematics, M4 (exp and log are defined by series and their inverses, sin and cos as well). It
includes only the substrate (`fpa`, `bigint`, outside the strata: no `DEPENDS`); the double rule
holds (`ci/project/double_rule.py`: 0 violation). The shorter name `elementary` clashes with
nothing. Its means, by what they are:

- Ziv's multiprecision fixed point, `fixed<L>` with `round_nearest<T>` (`<lever/fpa/fixed_point.hpp>`,
  namespace `lever::fpa::detail`): multiple-precision arithmetic that rounds to binary formats is
  floating-point arithmetic in the Handbook's sense (Muller et al., 2018), so it is a means of the
  substrate `fpa`, as in the old code; `<lever/fpa.hpp>` does not include it (S4), so fpa's probe
  does not change.
- Double-double values, the rounding test and the narrowing to binary32 stay in
  `lever::elementary::detail` (`detail/primitives.hpp`): only this domain uses them. They move to
  the substrate when a second domain needs them (the special functions, a domain of M4 that will
  declare `DEPENDS elementary` or take them from fpa).

**Interface.** `lever::exp`, `exp2`, `expm1`, `log`, `log2`, `log10`, `log1p`, `pow`, `sin`,
`cos`, `tan`, `atan`, `atan2`, in namespace `lever` with the names and argument order of `<cmath>`,
so that the future overloads for `real`, certified numbers or matrices share the notation. Two plain
overloads per function, `double` and `float` (`pow` and `atan2`: two arguments of one type): an
integer or a `long double` argument alone is ambiguous, hence refused (the image of an integer is a
real number, charter §5.5; long double has no correctly rounded version), and `using namespace
lever` makes `exp(2.0)` ambiguous with `::exp` of `<math.h>` instead of silently calling a function
that is not correctly rounded. Wide contracts, `noexcept`, `constexpr`.

**Guarantee** (charter §2.1, §2.3 R3): every result is the exact value rounded to nearest, ties to
even (IEEE 754-2019 §9.2, recommended operations): unique, hence the same bits on every compiler,
platform, option set and in constant evaluation; the guarantee "exact" of §2.2 (bit for bit). The
exact cases are exact (exp2(n), log2(2^n), log10(10^n), every pow that is a floating-point number,
and its exact midpoints, ties to even). Exceptional values follow IEEE 754 §9.2.1 and Annex F of C
(documented in each header); a NaN argument gives a NaN. Floating-point exception flags are not part
of the guarantee. The headers document guarantee, domain, cost and exceptional values (§4.9).

**Method** (Ziv, 1991). A fast phase computes the value in double-double with a proven relative
error ε (2^−64 to 2^−61 by function, the old analyses kept with their margins) and returns h when
h + (l ± ε|h|) both round to h; otherwise an accurate phase encloses the value in fixed point
(L = 2, 4, 6, 12, 16 words of 64 bits, up to 1008 fraction bits) with a rigorous bound and raises
the precision until both ends round alike; pow first detects exact midpoints, where Ziv's loop
would not stop. binary32: the correct rounding in binary64 rounded to binary32 is correct unless
that binary64 is exactly a binary32 midpoint; then the accurate phase rounds to binary32 directly.
Measured cost (Apple Clang 21, `-O2`, x86-64 without FMA, Dekker's products): exp 22 ns, log 17 ns,
sin 32 ns, atan 30 ns, pow 69 ns per call, against 4 to 16 ns for Apple's libm (not correctly
rounded); the accurate phase, rare, 0.4 to 2.2 µs.

**§4.1 protections**: every header computing in floating point is a protected region
(`LEVER_FPA_PROTECTED_BEGIN`/`_END`), the products whose rounded value an algorithm uses go through
`unfused_mul`, and the error bounds of the fast phases hold with or without contraction (they are
established operation by operation). `elementary` joins `LEVER_UNDETECTABLE_OPTIONS_DOMAINS`: its
tests run a second time under Clang's undetectable options and pass; with the regions emptied, the
three tests fail under those options at `-O2` (Apple Clang 21: pow, exp2, log1p and atan2 wrong),
which shows that the variant sees a missing protection. The detectable options are refused through
`<lever/elementary.hpp>` (`elementary.floating_refused.*`), and every public function calls
`require_subnormals()`: under FTZ/DAZ it refuses to run (`elementary.subnormals_refused.{exp,sin,pow}`).

**Changed from the old code** (`wsl::elementary_functions`, tag v0.6.0, its `wsl::exact` paths):

- Only the correctly rounded functions are public. The old untagged functions (approximate, below
  0.51 ulp, 1.5 to 4 times faster) are not transplanted: the charter carries the guarantee in the
  type (§2.1), and an approximate variant needs a design of its own (a tag, a namespace, or an
  approximate number type), the user's decision. The kernels used only by the approximate paths
  (`scale_exp`, `exp_finish`, `log_kernel`…) are not transplanted.
- 128-bit integers made portable: Payne–Hanek's product, the reduction of the accurate phase and
  the exact midpoints of pow use bigint's double-word product; `std::array` became built-in arrays;
  the two tables of the bits of 2/π became one (`two_over_pi_words`, 2560 bits).
- A bug, found by the reference vectors: the accurate phase dropped the sign of a negative result
  that underflows to zero (`atan2(−2^−1074, 2^900)` gave +0 instead of −0; IEEE 754 gives an inexact
  zero the sign of the exact value).
- The binary32 midpoint test is written on bits and covers the overflow threshold 0x1.ffffffp127
  (the old one computed with the neighbours and missed it); the narrowing to binary32 maps values
  beyond its range to ±∞ explicitly (C++ leaves that conversion undefined).
- NaN propagation is valid in constant evaluation (an operation producing a NaN is no constant
  expression for Clang): the NaN argument itself there, `x + x` at run time.
- Not transplanted: `sqrt` (it is `fpa::sqrt`, correctly rounded by IEEE 754; the notation `root<2>`
  of charter §5.5 comes with the notation of powers), `cbrt` and `hypot` (charter §5.5: no `cbrt`,
  `root<3>` instead; both wait for that notation), the overloads on `wsl::real` and
  `wsl::certified` (with those types), the mixed overloads of `<cmath>` (an integer computed as a
  double).

**References** (charter §2.2, rank 1). `tools/references/elementary.py` computes with mpmath 1.4.1
(the current release on PyPI, 2026-03-15), pinned by inline script metadata (PEP 723), so that
`uv run` installs it: the tables of the implementation (identical to the old ones, value for value)
and `tests/elementary/vectors.hpp` (604 KB, 13 562 cases, bit patterns): for each function and
format a deterministic spread over its domain (special values, subnormals, overflow and underflow
thresholds, table boundaries, near multiples of π/2, the worst case of trigonometric reduction
6381956970095103 · 2^797), and the hard cases, the binary64 arguments nearest to a midpoint among
100 000 draws (within about 2^−11 ulp, where the fast phase leaves the decision to the accurate
one). Each value is decided as in Ziv's method, at a precision P and 2P (both must round alike and
the value lie farther than 2^(24 − 2P) from a midpoint, otherwise P doubles); exact values are
rounded from integers; exceptional values by rules written in the script. 39 s on a laptop. The
References job runs the generators that declare requirements under `uv run --no-project` (uv
pinned), the others with `python3`. The durable content-addressed reference store of charter §7.6
needs a dedicated GitHub release, the user's decision: not created; the committed vectors stand in
for it until then.

**Tests.** The vectors at run time, and every 23rd one in constant evaluation, one case per
constant evaluation (each fits within 30 000 of Clang's steps, below MSVC's default limit); rank 2:
the fast phase against the accurate phase called directly on random arguments of every function and
format (about 150 000 comparisons), and the fixed point's rounding against the processor's
conversions; rank 3: exp2(n) and log2(2^n) for every n of both formats, log10(10^n), integer powers,
the symmetries of sin, cos, tan, atan and atan2, the exceptional values and signs of zero. They pass
with Apple Clang 21 (local build with `-DLEVER_WERROR=ON`, `build.sh release` with the
undetectable-options variant, `build.sh fma`) and GCC 16 (`-O1`, AddressSanitizer and UBSan,
contracts enforced, `-Werror`; and `-O2 -march=x86-64-v3 -ffp-contract=fast`: the same bits with
fused multiply-adds). MSVC is checked by the CI only.

**Compile time** (GCC 14, `ci/project/compile_budget.yml`): the probe of `<lever/elementary.hpp>`
costs 811.1 M instructions (library cost 791.8 M, of which fpa's headers about 290 M), 28 % of the
N3 budget, which is kept.

Set aside: `lever::elementary::exp` (a namespace the notation does not need; the future overloads
on other number types belong to `lever::exp`); constrained templates `template <binary_format T> T
exp(T)` (`using namespace lever` would then prefer `::exp(double)`, a non-template, silently);
binary32 algorithms of their own (faster, but a second implementation to prove; the binary64 path
and the midpoint test give the correct rounding at once); references computed at build time (the
old way, not versioned): every job would need mpmath, and charter §7.6 asks for stored references.

## S14 — `logic` and `certified`: the undecided comparison and certified enclosures, transplanted (2026-12-06)

**Placement of `tribool`** (charter §5.1–§5.2). A domain `logic` (`<lever/logic.hpp>`, N1 Theories,
M0 Logic and sets): its content is mathematics, the truth values of Kleene's strong three-valued
logic, hence the stratum M0; its level is N1 because it is the vocabulary of the verdicts that
theories, conformance suites and comparisons return, and N1 is the one level every future includer
reaches without a named specialization: N1 itself (the conformance suites of `algebra`, M1), N3
(`certified` and the future `real`, M2), N4 and N5 (generic code that branches on an undecided
comparison). The double rule holds (`ci/project/double_rule.py`: 0 violation): `certified` (N3, M2)
includes `logic` (N1, M0), a lower stratum, and no level rule relates N3 to N1. Declared limit: the
substrate (N2) cannot include it (N1 and N2 ignore each other); it returns exact bits and has no
undecided result today; if it ever needs one, `logic` moves to the core. Set aside: the core (N0,
outside the strata: it holds infrastructure — contracts, refused options —, not mathematics with a
stratum); N3 at M0 (N1, N4 and N5 would need a named specialization at every use).

**Name and outcomes.** `lever::tribool`, third value `lever::undecided`, as in the old code (Boost's
name; `verdict` is kept for the four outcomes of charter §1; `truth`, `kleene_bool`, `unknown` and
`indeterminate` were set aside there). Relation to charter §1: a tribool is the verdict of a question
decided by a rigorous computation, so true is *proven*, false is *refuted* (the computation is the
witness: two disjoint enclosures), undecided is *undecided* at the precision of the computation;
*probable* never arises from enclosures. The four-outcome verdict of identities joins `logic` later,
with the conversion from tribool; it is not designed here. **`lever::undecidable`** derives from
`std::exception`, not from `std::domain_error` as in the old code: a result certainly outside a
domain (charter §4.4, case 3) and a result not decided are distinct outcomes, and catching one must
not catch the other; it also keeps `<stdexcept>` out of `logic`.

**`lever::certified<F>`** (charter §4.6: closed, guaranteed). Domain `certified` (N3, M2, `DEPENDS
integer rational`; it includes `logic`, `fpa` and `core` too), F = float or double:

- *Guarantee "certified"* (charter §2.2): every operation returns an enclosure of the exact result on
  every point of its operands' enclosures; `+ − × ÷`, `sqrt`, `abs`, `min`, `max` return the
  *tightest* one (each bound rounded once, outward, by `fpa`'s directed rounding: never the
  processor's mode, the same bits everywhere and in constant evaluation, charter R3), hence a point
  when the exact result is a floating-point number. Division by the signs of the bounds (never
  ∞ / ∞), products of bounds with 0 · ∞ = 0 (IEEE 1788).
- *Birth from exact values only* (charter §2.1): machine integers, `integer`, `rational` and `ratio`
  implicitly (ℤ ⊂ ℚ ⊂ ℝ; `1/10_q` is the tenth, enclosed), a float or a double explicitly (the point;
  outward into a narrower format; ±∞ and NaN: `std::domain_error`), or a computation. No constructor
  takes bounds: `detail::certified_access::from_bounds` serves the library's computations (the
  elementary functions) and the tests, with a narrow contract (`LEVER_PRE`, not `noexcept`, tested
  to terminate under `enforce`). A floating-point value never mixes in an operation or a comparison
  (deleted overloads whose parameter, `floating_point_values_do_not_mix_with_certified_numbers`,
  names the reason, as S6). `certified<float>` converts implicitly to `certified<double>` (exactly),
  the converse is explicit (outward).
- *Comparisons* return `lever::tribool`: decided when the enclosures are disjoint (or two equal points
  for `==`), undecided otherwise; against an exact value (`x < 1/3_q`, `x == 2`) the bounds are
  compared with it exactly, so a point that is not 1/3 is decided even inside the enclosure of 1/3.
- *Correct rounding*: `static_cast<double>(x)` (or float) is the rounding to nearest of the number
  when every point of the enclosure rounds alike (rounding is monotone: both bounds suffice),
  otherwise `lever::undecidable`; beyond the range, ±∞ (IEEE overflow, as S6); a zero result is −0
  only for a number certainly negative.
- *Domains* (charter §4.4 case 3, §2.1): an enclosure entirely outside the domain throws
  `std::domain_error` (1/[0, 0], √[−2, −1]); one that straddles its edge throws `lever::undecidable`
  (1/[−1, 1], √[−1, 4]); the caller writes the hypothesis when known: `sqrt(max(x, 0))`.
- *Infinite bounds* only after an overflow (the number is finite, unbounded on that side); zero bounds
  are +0. Under Clang's `-fno-signed-zeros`, LLVM folded `x is zero ? +0 : x` into `x` although the
  code is in a protected region (measured, Apple Clang 21 at `-O2`: a −0 bound stayed; found by the
  undetectable-options variant of the tests): the +0 goes through `fpa::detail::opaque`.
- *Dependency is not tracked*: x − x of [1, 2] is [−1, 1], and x · x of [−1, 1] is [−1, 1].
  Documented in the header, tested.
- *Costs*: O(1) floating-point operations; a birth from a rational or from an integer beyond 2^p, and
  a comparison with an exact value, compare in `lever::rational` (the size of the value).

**Structures: no field.** `certified<F>` declares no structure: the axioms of a field fail as
identities of enclosures (x − x is not [0, 0]; a(b + c) ⊆ ab + ac only; x · (1/x) contains 1 without
being 1), and its equality is three-valued, so it is not `std::regular` and fails the syntax of the
concepts as well (charter §2.1: the type claims no more than its guarantee). Tension with charter
§4.2 ("every returned object is regular"): copies and assignment are regular, but `==` answers the
question about the real numbers, which a `bool` could only answer by lying; the invariants win
(charter §3). What it does guarantee is checked by a new suite with the verdict "certified" of
charter §2.2, `lever::conformance::check_encloses_field<T>`: each axiom of a field, evaluated on
enclosures, has two sides that enclose the same real number, so they must never be disjoint (an
inverse only for a sample certainly nonzero). It is generic (an equality whose result has
`is_false()` and `is_true()`), so `algebra` includes neither `logic` nor `certified`; it holds for
`certified<double>` and `certified<float>` (1024 cases each: points, neighbours, drawn and computed
enclosures), and it refutes a type that rounds to nearest and claims decided equalities (the test of
the suite itself). `lever::vector<certified<double>, n>` is therefore refused: linear algebra over
enclosures needs a structure of its own, to be designed with its first algorithm.

**Elementary functions on certified numbers** (`<lever/elementary/certified.hpp>`, domain
`elementary`, N3/M4, which may include `certified`, M2, a lower stratum, without `DEPENDS`): `exp`,
`exp2`, `expm1`, `log`, `log2`, `log10`, `log1p`, `pow`, `sin`, `cos`, `tan`, `atan`, `atan2`,
overloads in namespace `lever` beside those on float and double (S13). Each bound comes from the
correctly rounded value r at a bound of the argument: the exact value lies between the neighbours of
r, so each bound is within one ulp of the tightest; r itself where a theorem makes the value a
floating-point number (exp(0), log(1), exp2(n), log2(2^n), log10(10^n), sin(0), cos(0), tan(0),
atan(0), atan2(0, x > 0), pow at 1, at the exponents 0 and 1, and at integer exponents |n| ≤ 64 when
x^n is a floating-point number, checked in rationals; by Lindemann–Weierstrass the transcendental
functions take no other floating-point value at a floating-point argument), so the image of such a
point is a point; ranges are kept (exp ≥ 0, expm1 ≥ −1, sin and cos in [−1, 1]); at an infinite
bound, the limit when it is 0, −1 or ±∞. sin and cos locate the quarter periods with π/2 enclosed in
two doubles (±1 when an extremum may lie inside; [−1, 1] beyond 2^50 or over a full period), tan
throws `lever::undecidable` when a pole may lie inside (never for a point: no floating-point number
is a pole), `pow(x, y)` has a real exponent (x ≥ 0, and x > 0 unless y > 0, charter §5.5; extremes at
the corners), `atan2` is undecidable over a box that may contain the origin or meet the cut (y = 0,
x < 0) and throws `std::domain_error` at the point (0, 0). Not included by `<lever/elementary.hpp>`
(S4): it pulls `rational` and `integer`, which the functions on float and double do not need.

**Changed from the old code** (`wsl::tribool`, `wsl::certified`, the certified overloads of
`wsl::elementary_functions`, tag v0.6.0):

- tribool: built only from `bool` (a template; the old constructor took any integer or pointer
  through the conversion to bool); default-constructible (false), hence `std::regular`; `&&` and `||`
  with a bool on either side (the built-in `&&` also took the tribool's explicit conversion:
  ambiguous); defaulted equality.
- certified: division by the signs of the bounds instead of four corners (the old one formed ∞ / ∞,
  a NaN, for infinite bounds such as [1, ∞] / [1, ∞]); exact comparisons with integers and
  rationals; `from_bounds` a narrow contract instead of a `std::logic_error`; machine integers of
  every width; the overflow of the conversion to float handled explicitly (C++ leaves it undefined);
  `<algorithm>` replaced by two comparisons; `radius()` replaced by `width()` (an upper bound of
  upper − lower); `certified<float>` widens implicitly.
- elementary: exact points by theorem (the old bounds were always the neighbours); the point case of
  sin, cos and tan (the old code gave [−1, 1] or `undecidable` for a point beyond 2^50); the
  correctly rounded functions called directly (`wsl::exact` is gone, S13).
- Not transplanted: text and `std::format` (with the formatting of every number type), the named
  constants (π, e: with the constants), the enclosure of a `real` (with `real`), `hypot` and `cbrt`
  (not in `elementary` yet, S13), integer and rational exponents of certified numbers (`pow(x, n)`
  with a negative base, `root<n>`: with the notation of charter §5.5).

**Verification** (charter §2.2). Rank 1: `tools/references/certified.py` writes
`tests/certified/vectors.hpp` (279 KB) from Python's `Fraction` over the extended reals, the image of
each operation taken at the corners of the box (another algorithm than the library's case analysis)
and rounded outward by `tools/references/fpa.py`'s rounding: 500 pairs of enclosures per format
(zero, subnormal, huge and infinite bounds, points and neighbours), + − × ÷ √, the operations that
must throw, the correct rounding of binary64 enclosures in binary32, 200 rationals p · 2^k / q per
format (from the subnormals to beyond the overflow); compared bit for bit at run time and, for
moderate operands, in constant evaluation; the References job checks the file (`--check`, standard
library only). Rank 1 again, against `lever::rational` (an independent exact implementation of this
repository): 3000 pairs of drawn enclosures per format, each operation's result equal to the
tightest enclosure of the exact image, the six comparisons and the comparisons with a rational equal
to the verdicts of the exact bounds, the correct rounding to F and to float, `width`, `midpoint`.
Rank 3: the conformance suite above; exact points (`C(6) / C(3)` is [2, 2]); the dependency cases;
the domains. The elementary functions: inclusion of both neighbours of the correct rounding at the
bounds, at 32 drawn points and next to the extrema (2000 enclosures, 13 functions), tightness of the
monotone ones, exact points, domains and poles, float. They pass with Apple Clang 21 (local build
with `-DLEVER_WERROR=ON -DLEVER_CHECK_HEADERS=ON`, `build.sh release` with the undetectable-options
variant, `build.sh fma`) and GCC 16 (`-O1`, AddressSanitizer and UBSan, contracts enforced,
`-Werror`). GCC refuses an overflow in constant evaluation: the cases with infinite bounds are
checked at run time. MSVC is checked by the CI only. `certified` joins
`LEVER_UNDETECTABLE_OPTIONS_DOMAINS` and the refusal tests of the detectable options
(`certified.floating_refused.*`); under FTZ/DAZ it refuses to run
(`certified.subnormals_refused.{add,less,rational}`).

**Compile time** (GCC 14, `ci/project/compile_budget.yml`, pinned container): the probe of
`<lever/logic.hpp>` costs 153.0 M instructions, 70 % of the N1 budget (220 M), which is kept: it would
be 413 M more with `<stdexcept>`, beyond it, hence `undecidable` on `std::exception`. The probe of
`<lever/certified.hpp>` costs 1542.4 M, 63 M above `rational`'s 1479.5 M (53 % of N3, kept);
`<lever/elementary/certified.hpp>`, measured by hand (not a domain probe), 2109.0 M (73 % of N3): the
reason it is not part of `<lever/elementary.hpp>` (811.5 M).

Set aside: bounds given by the user (a pair of numbers proves nothing; decision 76 of the old
repository); an implicit conversion from double (0.1 would silently be the double nearest 1/10); an
`interval` type here (an interval is a set, M0, and belongs to the sets: a certified number is a
number); `std::domain_error` as the base of `undecidable` (above); a `bool` equality on bounds
(`identical`: the old code removed it, and the regularity it would give is the representation's, not
the number's); the image of the enclosure intersected with the domain (IEEE 1788: it assumes in
silence that the number is in the domain).

**Remaining**: integer and rational exponents of certified numbers (with `pow<y>`, `root<y>`, charter
§5.5), text and formatting, named constants, the enclosure of `real`, `hypot` and `cbrt`, the
four-outcome verdict of identities, a structure for linear algebra over enclosures.

## S15 — `special`: special functions with published bounds, transplanted (2026-12-06)

**Placement** (charter §5.1–§5.2). The domain `special` (`<lever/special.hpp>`, N3 Realizations, M4
Analysis): the realizers of the special functions (charter §5.1, "realizers of ef and sf") for the
number types float and double, in the stratum of their mathematics, M4, like `elementary`. It
builds on the double-double kernels of the elementary functions (the reduction of exp, the logarithm,
the sine and cosine kernels): the same stratum, hence `DEPENDS elementary` (the double rule holds: 0
violation). `special` rather than the old `special_functions`: shorter, the usual name of the
subject (Abramowitz and Stegun, the DLMF), and it clashes with nothing. Its means stay in
`lever::special::detail` (`detail/primitives.hpp`): the kernels of exp with a double-double argument
and a single rounding (`exp_parts_of`, `scale_exp`, from the old approximate exponential, which only
these functions use) and `scaled_once`.

**Interface.** `lever::erf`, `erfc`, `erf_inv`, `erfc_inv` (DLMF 7), `lever::tgamma`, `lgamma`,
`digamma` (DLMF 5), in namespace `lever` with the names of `<cmath>` where it has them and of
Boost.Math otherwise (`erf_inv`, `erfc_inv`, `digamma`), for the reasons of S13 (the future overloads
on `real` or certified numbers share the notation). Two plain overloads, `double` and `float`,
`noexcept`, `constexpr`, wide contracts; an integer or a `long double` argument alone is ambiguous,
hence refused (the old code computed integers and mixed arguments as double, and deleted
`long double`).

**Guarantees, unchanged from the old code and now published in each header** (charter §2.1: a
forward bound, on the result, in ulps of the exact value v, Goldberg's ulp of a real number):

| Function | double | float |
|---|---|---|
| `erf`, `erfc`, `erf_inv`, `erfc_inv`, `tgamma`; `lgamma` and `digamma` for x > 0 | \|y − v\| < 0.51 ulp(v) | \|y − v\| < (1/2 + 2⁻²⁸) ulp(v) |
| `lgamma`, `digamma` for x < 0 | \|y − v\| < 0.51 ulp(v), or \|y − v\| < 2⁻⁵⁸ | \|y − v\| < (1/2 + 2⁻²⁸) ulp(v) + 2⁻⁵⁸ |

The double bound is **measured, not proven**: the kernels have error analyses (about 2⁻⁶⁰ relatively
before the final rounding), but no proof covers every argument; it is the bound the old tests checked
(0.51 ulp), tested now on the reference vectors and on a random campaign (below). The float bound
follows from it (the double result rounded once: correctly rounded unless v lies within 2⁻²⁸ ulp of a
midpoint of two floats); for x < 0, the float bound of lgamma and digamma is the double one plus that
rounding (the old code published none). Near the zeros of lgamma and ψ on the negative axis, the
reflection formula subtracts nearly equal terms: the result is accurate in absolute value only, and
may be wrong in most of its bits; a local expansion around each zero would remove the limit (about
thirty zeros a double can approach), not done. Reproducibility: the same bits for the same build
(R1); from one compiler, platform or option set to another, the same result up to the bound (R3),
not the same bits: contraction into fused multiply-adds is allowed where the bound survives it (GCC
fuses within the headers under `-ffp-contract=fast`; the bounds hold, measured below). Exceptional
values follow Annex F of C where it defines the function (erf, erfc, lgamma, tgamma), and the old
rules elsewhere (the poles of ψ: digamma(±0) = ∓∞, NaN at the negative integers; erf_inv(±1) = ±∞,
erfc_inv(0) = +∞, erfc_inv(2) = −∞, NaN outside the domains); a NaN argument gives a NaN.

**§4.1 protections**: every header computing in floating point is a protected region, and `special`
joins `LEVER_UNDETECTABLE_OPTIONS_DOMAINS`: its tests run a second time under Clang's undetectable
options and pass. The variant sees a missing protection: with the three regions of `special` emptied,
erf, erfc, erf_inv, erfc_inv, tgamma and digamma fail under those options at `-O2` (Apple Clang 21:
5 to 403 binary64 results outside the bound per function). The detectable options are refused through
`<lever/special.hpp>` (`special.floating_refused.*`), and every public function calls
`require_subnormals()`: under FTZ/DAZ it refuses to run (`special.subnormals_refused.{erfc,tgamma}`).

**Changed from the old code** (`wsl::special_functions`, `error_functions.hpp` and `gamma.hpp`, tag
v0.6.0):

- The tables (the expansions of F(x) = e^(x²) erfc(x) by pieces, of lgamma by pieces, Stirling's
  series, ψ near its positive zero and its asymptotic series, the initial approximations of erf⁻¹)
  are identical, value for value; their generator asserts each truncation bound before writing.
- The old approximate `log`, `exp`, `log1p` and `sqrt` that the algorithms called become the
  correctly rounded ones of `elementary` and `fpa`: an error no larger, at most other bits within the
  bound.
- Two defects found by the reference vectors, both present in the old code (the same results):
  - digamma of x < 0 formed cos(π r) as sin(π (1/2 − |r|)), exact for |r| ≥ 1/4 only (Sterbenz):
    below, 1/2 − |r| was rounded, up to 0.67 ulp of the result (x = −0x1.68a84ed63759dp−3); the
    cosine kernel is now used there (`cos_pi`);
  - erf and erf_inv of tiny arguments scaled a double-double sum back by 2⁻²⁰⁰ after rounding it,
    which rounds twice when the result is subnormal (erf_inv(2⁻¹⁰²²) was one subnormal ulp off);
    `scaled_once` rounds once.
- Constant evaluation: an overflow is no constant expression for GCC (Clang accepts ±∞): 1/x for
  |x| ≤ 2⁻¹⁰²⁴ in tgamma and digamma is written out as ±∞, and the asymptotic series of ψ no longer
  squares y beyond 2⁵⁰⁰.
- Not transplanted, the next step: the incomplete gamma functions (`gamma_p`, `gamma_q` and their
  inverses, with Temme's uniform expansion), `beta` and `lbeta`, the incomplete beta functions
  (`ibeta`, `ibetac` and their inverses), the modified Bessel function `cyl_bessel_i`, and the means
  they share (`detail/extended.hpp`, double-double with a separate exponent; `detail/loader.hpp`,
  Loader's saddle-point decomposition): about 2 500 lines and three generated tables (done: S18).
  The overloads on `wsl::real` and `wsl::certified` (`numbers.hpp`) wait for those types.

**References** (charter §2.2, rank 1). `tools/references/special.py` computes with mpmath 1.4.1,
pinned by inline script metadata (PEP 723), and reuses the formats, the exact rounding and the
counter-based streams of `tools/references/elementary.py`: the two tables and
`tests/special/vectors.hpp` (658 KB, 13 314 cases; 28 s on a laptop). The vectors of an approximate
function cannot be single bit patterns: each case holds the argument, the correct rounding of the
value and how many floating-point numbers below and above it the published bound accepts (0 and 0
for exceptional values and exact cases), computed with exact rationals; the tests compare ordered
bit patterns only, so that no floating-point operation of the test is involved. Each value is
evaluated at 192 and 384 bits, and both must give the same answer (otherwise the precision doubles).
Points: a deterministic spread over each domain (the piece boundaries of the tables, around 1 and 2,
the zeros of lgamma and ψ on the negative axis and the positive zero of ψ, near the poles, subnormal
arguments and results, the overflow thresholds, the factorials), chosen with exact or correctly
rounded operations only (`ldexp` and mpmath, never Python's float `**`: the incident of the
elementary branch).

**Tests.** The vectors at run time, and every 23rd case in constant evaluation; rank 3: exceptional
values and signs of zero (`static_assert`), the oddness of erf, erf + erfc = 1 and erfc(x) + erfc(−x)
= 2, round trips through the inverses, the exact factorials Γ(n) = (n − 1)! up to 22!, the sign of Γ
on the negative axis, and the recurrences of Γ, ψ and lgamma. On the vectors (Apple Clang 21,
`-O2`), every binary32 result is the correct rounding; in binary64, all but 1 of erfc's, 2 of
erf_inv's, 52 of lgamma's and 55 of digamma's (those near the negative zeros), all within the bound.
A random campaign beyond the vectors (5 000 arguments per range, against mpmath) measured the largest
errors: erf 0.5002 ulp, erfc 0.5051, erf_inv and erfc_inv 0.5042, lgamma 0.5004 (x in [0, 12]),
tgamma 0.5068 (x in [0, 171]) and 0.5037 (x in [−170, 0]), digamma 0.5046 (x in [0, 30]); for x < 0,
nothing beyond the bounds of lgamma and digamma. They pass with Apple Clang 21 (local build with
`-DLEVER_WERROR=ON`, `build.sh release` with the undetectable-options variant, `build.sh fma`) and GCC
16 (`-O1`, AddressSanitizer and UBSan, contracts enforced, `-Werror`; and `-O2 -march=x86-64-v3
-ffp-contract=fast`, fused multiply-adds within the bounds). MSVC is checked by the CI only.

**Cost** (Apple Clang 21, `-O2`, x86-64 without FMA, per call): erf and erfc 55 ns, erf_inv and
erfc_inv 160 ns, lgamma 39 ns, tgamma 53 ns, digamma 46 ns for x > 0; 110 to 125 ns for x < 0 (the
reflection).

**Compile time** (GCC 14, `ci/project/compile_budget.yml`): the probe of `<lever/special.hpp>` costs
942.8 M instructions (library cost 923.6 M, of which `elementary`'s about 792 M), 33 % of the N3
budget, which is kept.

**Open, for the user.** S13 left the design of approximate variants to the user (a tag, a namespace
or an approximate number type), for functions that have a correctly rounded version. The special
functions have only an approximate one: they are published in `lever` with their bound in each
header, so that `lever::erf` reads like `lever::exp`. When a correctly rounded version comes (Ziv's
method, as in S13), it replaces the approximate one under the same name: the guarantee only grows.

Set aside: correctly rounded special functions now (an accurate phase per function: a larger step);
the old error measure in ulps of the rounded result (it differs from ulp(v) just below a power of two
only, and the definition on the real value is the Handbook's); vectors holding the offset of v as a
double (the tests would compute in floating point, under the very options they check); constrained
templates and integer overloads (the reasons of S13).

## S16 — `generators` and `random`: the sources of bits and the draws with an exact law, transplanted (2026-12-06)

**Placement** (charter §5.1). Two domains, by the nature of their code:

| Domain | Header | Level | Stratum | Depends on | Content |
|---|---|---|---|---|---|
| `generators` | `<lever/generators.hpp>` | N2 | substrate | `bigint` | the bit sources: `philox4x64`, `splitmix64`, `xoshiro256pp`, `pcg64`; the concept `bit_generator` |
| `random` | `<lever/random.hpp>` | N3 | M6 | — | the draws with an exact law: uniform integers, reals, Bernoulli trials, shuffles; over `integer` and `rational` in `<lever/random/integer.hpp>` and `<lever/random/rational.hpp>` |

A generator is a means (charter §5.1 names generators in the substrate): it claims no law, only
words, and no mathematical object of a stratum. A draw realizes a law of probability on a number
type, hence N3 in M6 (Randomness). `generators` declares `DEPENDS bigint` for the portable
64 × 64 → 128-bit product (Philox's rounds, PCG64's congruence), as `fpa` does. `random` includes
the substrate and the number types of M2 (a lower stratum), so it needs no `DEPENDS`; the double
rule holds (`ci/project/double_rule.py`: 0 violation, 11 domains). The probability laws as objects
(densities, distribution functions, quantiles, moments: the old `wsl::probability`) are another
domain of M6, to come, which will depend on `random`.

**Generators.** Each returns 64-bit words, satisfies `lever::generators::bit_generator` (the
requirements of the standard's `uniform_random_bit_generator`, written without `<random>`; the
standard engines satisfy it too), is regular, constexpr, and entirely specified: the same words on
every platform, compiler and option set, and in constant evaluation.

- `philox4x64` (Philox4x64-10, Salmon et al., SC 2011): counter-based. Key = (seed, stream); the
  256-bit counter is (block, i, j, k): word 0 numbers the blocks of a substream, words 1 to 3 are
  its coordinates. `g.substream(i, j, k)` is the generator of the variable (i, j, k), at its
  first word, whatever the position of g; `seek` and `discard` cost O(1). The block number wraps
  modulo 2^64 instead of carrying into the coordinates, so two substreams never share a word (a
  substream holds 2^66 words); Random123 and NumPy carry, and differ only after 2^64 blocks.
- `splitmix64`: its i-th word is `lever::mix(seed, i)` (core), so it is counter-based too.
- `xoshiro256pp` (jumps of 2^128 and 2^192) and `pcg64` (`advance` in O(log n), 2^127 streams):
  fast and sequential, for code that does not need R2.

**Guarantees.**

- *R1* (same seed, same draws, whatever the scheduling): every draw is a function of the words it
  reads, and every generator is specified to the bit.
- *R2* (draws indexed by the identity of the variables, charter §2.3): every draw takes its
  generator as a forwarding reference, so `uniform_below(6, g.substream(i))` reads the substream of
  variable i alone. The value of variable i depends on (seed, stream, i) only, whatever the order,
  the threads, the nodes, and whatever the other draws consume (rejection consumes a variable
  number of words: with one sequential stream, a rejection would shift every later variable).
  Tested: 2000 variables of four draws each (a rejection sampler included), forward, backward and
  on four threads, the same values.
- *R3*: every draw is written on integers and bit patterns (no floating-point operation decides
  anything; `uniform_real` assembles its bits, `uniform_dyadic` scales an integer below 2^53 by a
  power of two, exactly): the same bits everywhere, in constant evaluation too. The floating-point
  draws therefore have the R3 of the exact ones.
- *Consumption* (charter §4.9): each function documents the words it reads, and the reference
  vectors check the number read, case by case.

**The draws** (`lever::random`): `random_bits` (64 bits from any generator: concatenation, and
rejection for a range that is not a power of two), `uniform_below(n)` (Lemire's method),
`uniform_int(a, b)` (every integer type up to 64 bits), `uniform_real<T>` (U rounded down to T:
every x of [0, 1) with probability x⁺ − x, subnormals included), `uniform_dyadic<T>` (uniform on
the multiples of 2^−p, one word), `bernoulli_trial(num, den)` and `bernoulli_trial(p)` for a
binary64 p (U's words against p's binary expansion), `shuffle` (Fisher and Yates), and, in their
own headers, `uniform_below(n)` and `uniform_int(a, b)` over `lever::integer` (rejection of
bit_length(n) bits) and `bernoulli_trial(p)` over `lever::rational`. "Exact law": when the words
are independent and uniform, each probability is exactly the stated one.

**Verification of the laws** (charter §2.2): exactly wherever possible.

- *By enumeration* (`tests/random/laws.cpp`): Lemire's method is generic in the word width; on
  8-bit words, every word for every bound 1 to 255, and on 16-bit words, every word for 465
  bounds, each outcome has exactly ⌊2^w / n⌋ accepted preimages. The rejection over `integer`:
  every candidate below 2^k for 362 bounds below 2^12, under random high bits that must be masked.
  Fisher and Yates: the n! sequences of choices give the n! permutations once each, n ≤ 6.
  The offsets of `uniform_int` and `random_bits`' concatenation and rejection on chosen words.
- *Against an independent specification* (`tools/references/random_draws.py`, standard library,
  `--check` in the References job; 941 cases): `uniform_real<T>` is checked against the largest T
  ≤ U computed from exact fractions (not from LEVER's bit assembly), the script also checking that
  the words not read cannot change it; `bernoulli_trial(p)` against the decision "the prefix of U
  settles U < p or U ≥ p", with p's exact value; Lemire and the integer rejection from their
  specifications. Each case checks the result and the number of words read; a sample runs in
  constant evaluation.
- *Generators* (`tools/references/generators.py`, numpy 2.5.5 pinned, run under uv): Philox and
  PCG64 against NumPy's bit generators; xoshiro256++'s jumps against the 2^128-th and 2^192-th
  powers of its transition matrix over GF(2); splitmix64 against Vigna's published first word.
- *Statistically* (rank 4), what only statistics can see: that the generators' words behave as
  uniform independent words, and the draws fed by them (below).

**R5 — the written rule for statistical tests** (charter §2.3, §7.3):

1. A statistical hypothesis is stated as a law ("the frequencies of these k categories follow
   these probabilities") and tested by Pearson's chi-square, every expected count at least 5
   (Cochran), otherwise the hypothesis is refused as ill-posed. Verdicts use the charter's words:
   "rejected" or "not rejected at level α", with the test, n, the statistic and p; never "equal".
2. The session is counted: `tests/CMakeLists.txt` lists every statistical test executable with its
   number of hypotheses (`LEVER_STATISTICAL_TESTS`); the session's family-wise level α = 0.001 is
   shared among them in proportion to their hypotheses (Bonferroni between executables), Holm's
   step-down procedure within each. The probability that a session rejects any true hypothesis is
   at most α. An executable that tests another number of hypotheses than it declares fails, so the
   count cannot drift. The total counts every declared test, selected or not.
3. Pull requests: fixed seeds (one counter-based stream per hypothesis, `philox4x64(seed, index)`,
   so adding a hypothesis changes no other): deterministic, the same verdicts everywhere, fast
   (21 hypotheses in under a second).
4. Background runs (a dispatch of the CI on main, `.github/workflows/ci.yml`): the run's number is
   the seed (`LEVER_STATISTICAL_SEED`). A rejected hypothesis is tested again on a disjoint suite
   (substream 1 instead of 0), at the first step of Holm's level; rejected again, the session fails,
   non-blocking, and the background workflow opens an issue.
5. The helper is itself tested (§2.2: "the level 4 checks are tested too"): its p-values against
   mpmath (`tools/references/statistics.py`, 250 cases, df 1 to 1000; relative error below 1e-11,
   3.9e-12 measured), Holm's procedure and Pearson's statistic on cases worked by hand, and its power
   on the bias it is meant to see (a modulo by 3 · 2^62: p < 10^−100 at the session's sample size).

The p-values are those of the chi-square law, Q(df/2, x/2) by its series and continued fraction
(Numerical Recipes, §6.2) over `lever::exp` and `lever::log` (correctly rounded): the same bits
everywhere, so the verdicts are deterministic. The helper lives in `tests/support/statistics.hpp`:
statistics as a domain of the library (tests, estimators, their own guarantees) comes later; the
helper moves there then.

**Changed from the old code** (`wsl::random`, tag v0.6.0):

- Two domains instead of one namespace; the engines' `RandomNumberEngine` interface (seed
  sequences, `seed()`, `<<` and `>>` on streams) is not transplanted (charter §1: interoperability
  with the standard library is not a topic before maturity; it cost `<array>` and `<iosfwd>`): a
  generator is constructed from its seed, and the standard concept still holds.
- Philox: keys (seed, stream) and substreams (i, j, k) that wrap instead of carrying; `seek` and
  `position`; built-in arrays instead of `std::array`.
- 128-bit arithmetic made portable (bigint's double-word product): no `__int128`, MSVC included.
- `uniform_real`: when the first nonzero word leaves too few digits after its leading 1, the
  missing digits now continue from the next word (the old code took a whole new word for the
  fraction): the result is exactly U rounded down, a claim the reference checks with exact fractions,
  where the old one held in law only. Its bits differ from the old code in those cases (probability
  2^−12 per draw for double).
- The draws take the generator as a forwarding reference (a substream can be a temporary).
- Errors: preconditions with `LEVER_PRE`, not `noexcept` (Lakos rule), instead of
  `std::domain_error`: n ≠ 0, a ≤ b, 0 ≤ num ≤ den ≠ 0, 0 ≤ p ≤ 1, a nonzero xoshiro state and an
  odd PCG increment; each tested to terminate under `enforce`.
- The approximate/exact tag (`wsl::exact`) is gone: both reals are exact laws, named by their law
  (`uniform_real`, `uniform_dyadic`, the old fast one); `shuffle` takes arrays and ranges without
  `<ranges>` and refuses proxies (`std::vector<bool>`).
- Added: draws over `lever::integer` and `lever::rational` (the old exact draws used the big
  integers of `detail` internally).
- Not transplanted: the thread-local generator (`thread_generator`, `seed(n)`): a global state
  (charter §4.8), and its draws depended on which thread came first (no R2); `uniform_real` with
  tags; the machinery of the probability laws (`detail/lazy.hpp`, exact exponential and normal,
  ziggurat, Walker's alias, choices of floating-point weights), which belongs to the domain of the
  laws.

**Compile time** (GCC 14, `ci/project/compile_budget.yml`): the probe of `<lever/generators.hpp>` costs
227.7 M instructions (12 % of N2), that of `<lever/random.hpp>`, which includes the generators,
293.6 M (10 % of N3); both budgets are kept. Measured besides: `<lever/generators/bit_generator.hpp>`
111.2 M (mostly `<concepts>`), `<lever/generators/philox4x64.hpp>` 211.9 M,
`<lever/random/uniform.hpp>` 258.8 M; the draws over the number types, `<lever/random/integer.hpp>`
1441.4 M and `<lever/random/rational.hpp>` 1485.5 M, cost what `integer` and `rational` cost (S6,
S7): that is why the relay does not include them (as `quantity` avoids pulling `integer`, S7). No
`<array>`, `<random>`, `<ranges>`, `<algorithm>`, `<utility>` or iostream in the domain headers
(the old engines needed `<array>` and `<iosfwd>`, the old draws `<random>`, `<ranges>` and
`<stdexcept>`).

Set aside: one domain for both (a generator claims no law; N2 versus N3); random seeds per run in
pull requests (charter R5: fixed); the Kolmogorov–Smirnov test (its exact p-values need Marsaglia,
Tsang and Wang's algorithm; the asymptotic one is too coarse to state a level): chi-square on bins
sees what the draws need; recursive splitting by hashing keys (JAX's `split`: collisions are
improbable, not impossible) instead of the substream coordinates (distinct by construction).

## S17 — `real`: computable real numbers, transplanted (2026-12-06)

**Placement** (charter §5.1–§5.2). The domain `real` (`<lever/real.hpp>`, N3 Realizations, M2
Numbers: "ℝ by completion", after `rational`) declares `DEPENDS integer rational certified`: a real is
born from the exact numbers of its stratum and read as its enclosure in `certified`; it includes
`logic` (M0) and the substrate (`bigint`, `fpa`). Its engine, ball arithmetic in arbitrary precision
in the manner of Arb (Johansson, IEEE Trans. Computers, 2017), is a means of the domain
(`<lever/real/detail/ball.hpp>`, `lever::detail::reals`). The elementary functions on reals and the
named constants join `elementary` (M4), as S14 did for certified numbers: `<lever/elementary/real.hpp>`
(the functions, and the constants as reals), `<lever/elementary/constants.hpp>` (the constants in
float, double and certified), the series in `lever::elementary::detail::balls` (`detail/balls.hpp`):
exp, log, sin and π belong to analysis, and M4 may include M2. The double rule holds
(`ci/project/double_rule.py`: 0 violation). Set aside: the functions in `real` (M2 would hold
analysis); a domain of constants (π is defined by analysis; its float, double and certified forms are
tables of the same domain).

**Representation.** A real is a pointer to a node of an immutable graph shared by every real that
refers to it: an exact dyadic value (an integer, a floating-point value, a rational whose denominator
is a power of 2), a rational n/d, an operation (+ − × ÷, negation, abs, √, an integer power, a
function of `elementary`) whose children are counted references, or a constant of the library. No
operation computes: `x = a + b` makes a node. A read evaluates the node as a ball [c ± r], c an exact
dyadic number (`bigint::natural` mantissa, 64-bit exponent), r an upper bound with a 64-bit mantissa or
+∞, at the precision p = 64 · 2^k of a level k < 9 (ceiling 16 384 bits, about 4 900 digits; the
constants have two more levels for the reduction of large arguments). Every ball contains the exact
value for every point of its operands' balls: centers rounded to p bits, and the rounding errors, the
operands' radii and the series' remainders added to the radius.

**Reads** (charter §2.1, §2.2 "exact"). `static_cast<double>(x)` (or float) is Ziv's strategy on the
whole graph: the first level whose ball rounds to a single value gives the correct rounding (to
nearest, ties to even, ±∞ beyond the range as IEEE 754 overflow, subnormals included) of the exact
value of the whole expression; `lever::undecidable` when the ceiling does not decide (Richardson,
J. Symbolic Logic 33, 1968: a value exactly halfway between two floating-point numbers and known only
by balls, a divisor or an argument that may lie outside its domain). An exact zero, and a value whose
sign is undecided but which rounds to zero, read +0; −0 only for a value certainly negative (the
convention of S14). A dyadic bound is rounded by `lever::rational`'s correct conversion, on its 127
leading bits and a sticky bit. `certified<F>(x)` (an explicit conversion of `real`, since `certified`
does not know `real`) is the tightest enclosure the ceiling proves: two consecutive floating-point
numbers around the value, the point when the value is a floating-point number known exactly, two ulps
around a floating-point number equal to the real without proof (√2 · √2); `lever::undecidable` if no
level bounds the real.

**Comparisons** return `lever::tribool`, from the balls of both sides at each level: decided as soon
as they separate, or when both are exact (the equality of two exact balls is decided); undecided at
the ceiling. Exact graphs therefore decide their identities: integers, dyadic values, their sums,
differences and products, exact quotients, exact square roots (√4 == 2, √(1/4) == 1/2), integer powers,
and exp(0) == 1, log(1) == 0, sin(0) == 0 (a series of an exactly zero argument has a zero remainder).
Equal reals known only by balls stay undecided (√2 · √2 == 2, sin(π) == 0, exp(log 7) == 7), and
distinct ones are decided at the level that separates them (√2² + 2^−10 000 > 2 at 16 384 bits;
2^−20 000 is beyond the ceiling). No `less(x, y, bits)` with a ceiling of its own (decision 64 of the
old library): to add when a measured use needs to stop before the ceiling.

**Mixing** (S6, S7, S14). Machine integers, `integer`, `rational` and `ratio` (`1/10_q`) convert
implicitly and exactly (ℤ ⊂ ℚ ⊂ ℝ); a floating-point value never mixes in `+ − × /`, compound
assignment or a comparison (deleted overloads, parameter
`floating_point_values_do_not_mix_with_real_numbers`); `real(x)` takes the exact value of a finite x of
any binary type that holds 2^64, ±∞ and NaN throw `std::domain_error`. A `certified<F>` operand gives a
`certified<F>` result (the real enclosed at its tightest, then the certified operation). The functions
of `elementary` accept exact numbers through the conversion, so `lever::exp(rational(1, 2))` is a real
(ℚ is not closed under exp), while `lever::exp(2)` stays ambiguous (S13: `int` converts to double and
to float by standard conversions, both better than to `real`).

**Domains** (charter §4.4 case 3, as S14): an argument certainly outside the domain throws
`std::domain_error` when read (a division by a real that is exactly 0, √ of a real certainly
negative, log of a real certainly ≤ 0, atan2(0, 0), a negative power of 0, pow(x, y) with x certainly
negative or x = 0 and y ≤ 0); an argument whose balls straddle the edge of the domain makes the ball
unbounded at that level, hence `lever::undecidable` at the ceiling.

**Structures: no field.** ℝ is a field and `real` computes in it exactly, but its equality is not
decidable: `==` returns a tribool, so `real` is neither `std::regular` nor able to satisfy `field`
honestly (charter §2.1; the reasoning of S14: copies and assignment are regular, `==` answers the
question about the numbers). What it guarantees is S14's verdict "certified":
`check_encloses_field<real>` never refutes an axiom (48 cases: integers, fractions, doubles, square
roots, multiples of π), and for exact graphs the identities are proven (`tests/real/arithmetic.cpp`).
`lever::vector<real, n>` is refused, as for certified numbers.

**Thread safety** (decision 70 of the old library; charter R1). As the standard library's types:
concurrent const operations need no synchronization, even on reals that share nodes. Counts are
atomic (relaxed increments, acquire-release decrements); each node's ball at a level is computed
outside any lock and published once by a compare-and-swap of a pointer (the old code: a mutex per
node and a cache of optionals): two threads may compute the same level, both get the same ball (a
node's ball depends only on the graph and the level), one is kept. A read gives the same bits whatever
the threads or the order of reads. Destruction is iterative (a chain of 200 000 nodes is destroyed
without recursion); evaluation is recursive along the graph (declared limit: a graph millions of nodes
deep may exhaust the stack when read). Another: the exponents of the balls stay within ±2^60, so that
no sum of two overflows; a sum, product, quotient or integer power beyond that scale (3 squared 70
times) is unbounded and its read undecidable, never wrong (found by UBSan: 2^(−2^63) overflowed). The
constants are static nodes, immortal and not counted,
constant-initialized (`constinit`): no dynamic initialization, no allocation, their balls kept for the
program's lifetime and shared by every thread.

**Functions** (`<lever/elementary/real.hpp>`): `exp`, `exp2`, `expm1`, `log`, `log2`, `log10`,
`log1p`, `pow`, `sin`, `cos`, `tan`, `atan`, `atan2`, overloads in `lever` beside those on float,
double and certified numbers. The old algorithms: exp by x = k ln 2 + t, t / 2^s, Taylor and s
squarings; log by j square roots and atanh; sin and cos by quadrant after an exact reduction by π/2
(π with as many more bits as x has before the point: every double up to 2^1100); atan by j halvings and
the series; atan2 by quadrant; pow = exp(y log x) with a real exponent (x ≥ 0, x > 0 unless y > 0:
charter §5.5), and `pow(x, k)` for a machine integer k and any sign of x by squaring, in `real` (an
integer power is arithmetic). exp2, expm1, log2, log10, log1p and tan are graphs (exp(x ln 2),
exp(x) − 1, …): one rounding of the whole. Unbounded beyond |x| = 2^60 for exp and 2^1100 for sin and
cos (the read is then undecidable).

**Constants** (`<lever/elementary/constants.hpp>`): those of `<numbers>` under the same names, as
variable templates that name their type, `lever::numbers::pi_v<T>` for T = float, double (the correct
rounding: the values of `<numbers>`), `certified<float>`, `certified<double>` (the tightest enclosure,
constexpr) and `real` (the number, a constinit immortal node): e, log2e, log10e, pi, inv_pi,
inv_sqrtpi, ln2, ln10, sqrt2, sqrt3, inv_sqrt3, phi; any other type is refused at compile time. π
(Machin), ln 2 (2 atanh(1/3)) and e (Σ 1/n!) are computed in fixed point, one division by a word per
term (O(p²) word operations instead of a ball product per term), and kept for the whole program (the
old code recomputed π at every sin and cos); the others from them and from the kernels. The float,
double and certified forms come from a table generated by `tools/references/real.py` (mpmath), checked
against the reals and against `<numbers>`. In double, 2 · pi_v<double> / 3 is rounded twice;
static_cast<double>(2 * pi_v<real> / 3) once (0x1.0c152382d7366p+1, where double arithmetic gives
…65). Not transplanted: Euler's γ (`egamma`, Brent–McMillan: with the special functions on reals); the
compile-time constant machinery of the old `number/constant.hpp` (a constant evaluated in the type it
meets, operation by operation, with decimal literals `0.1_q`): it does not serve these constants, whose
variable templates name the type (charter §2.1: the guarantee is carried by the type), and `_q` is
already the integer literal of `ratio` (S7a: `1/10_q`).

**Changed from the old code** (`wsl::real`, `real/detail/ball.hpp`, `functions.hpp`, `constants.hpp`,
tag v0.6.0):

- The engine on `bigint::natural` and `bigint`'s double-word primitives: no `unsigned __int128` (MSVC).
- A bug: `add_up` counted the smaller bound as one unit of the larger from an exponent gap of 63, where
  it can reach two units (an upper bound that was not one); the gap is now 64.
- Exactness: a rounding to p bits that drops only zeros is exact, and the root of a perfect square is
  exact (the old engine always added an error), so exact graphs decide their identities; the rounding
  error is half a unit, not one.
- A sum of two centers far apart (beyond p bits) adds the smaller to the radius instead of shifting
  by the gap.
- Every choice of terms and reductions with integers (the old code used `std::log2`, `std::sqrt` and
  `std::ldexp` on doubles: a libm that differs by platform could change the balls, charter R3).
- Domains: a division by an exact 0 throws `std::domain_error` (old: undecidable); √ of a ball that
  straddles 0 is unbounded, hence undecidable at the ceiling (old: [0, √h], the number assumed in the
  domain: the IEEE 1788 rule S14 set aside); pow(x, y) with an exponent that happens to be an exact
  integer no longer squares (the result would depend on how y was written, real(2) or √4): `pow(x, k)`
  takes a machine integer.
- Comparisons from the balls of both operands (no temporary difference node); the certified
  enclosure throws `lever::undecidable` when no level is bounded (old: [−∞, +∞]).
- No `std::shared_ptr`, `std::mutex`, `std::function`, `std::optional`: intrusive counts, a lock-free
  publication, function pointers, a pointer per level (compile time, below).
- π, ln 2 and e in fixed point, kept for the program; the constants immortal and constant-initialized.
- Not transplanted: text and formatting (`to_string`, `std::format`, `<<`: with the formatting of every
  number type); `real::from_digits` (an exact uniform real whose digits come from a stream: with
  `random`); the special functions on reals (`erf`, `erfc`, `erf_inv`, `lgamma`, `tgamma`, the Bernoulli
  numbers, Brent–McMillan's γ) and the special functions on certified numbers computed through balls
  (`certified_evaluator`): the next step, with `special`; `hypot` and `cbrt` (S13: with `root<n>`); the
  hooks `real::apply` (the overloads are found by ADL); `less(x, y, bits)` (above).

**Verification** (charter §2.2). Rank 1: `tools/references/real.py` (mpmath 1.4.1, PEP 723, run by the
References job under uv; 1 s) writes the constant table and `tests/real/vectors.hpp` (112 KB): 240
pairs of doubles (moderate, cancellations, exact ties of x + y, near the overflow, subnormal products,
any binade) with the correct rounding in binary64 and binary32 of x + y, x − y, x · y, x / y, √|x| and
(x + y)/3 − x·y/7, computed with Fractions and an integer square root and rounded by `fpa.py`'s exact
rounding; 30 arguments for each of the 13 functions (`elementary.py`'s references: Ziv's decision at
two precisions); 4 expressions of two arguments rounded once (exp(x) sin(y) + 1/3, log(x² + 1) −
atan(y), √2 π x / 7, cos(x) |y|^(1/3) − e); the convergents p/q < 2^62 of each constant with its side.
Rank 1 again, against `lever::rational`: the certified enclosures of the arithmetic vectors are the
tightest ones of the exact values. Rank 2: sin, cos, atan, exp and log of reals at large and extreme
arguments against the correctly rounded functions on double (S13, another algorithm). Rank 3:
`check_encloses_field<real>`, the decided identities of exact graphs, the undecided ones and the reads
that must throw (`tests/real/undecided.cpp`), the domains, copies and moves. Threads: 8 threads read,
copy and compare one fresh graph whose shared nodes are driven to the ceiling, and read π
concurrently: the same bits as a single thread. They pass with Apple Clang 21 (local build with
`-DLEVER_WERROR=ON -DLEVER_CHECK_HEADERS=ON`; `build.sh release` with the undetectable-options variant:
`real` joins `LEVER_UNDETECTABLE_OPTIONS_DOMAINS`, its headers are a protected region) and GCC 16
(`-O1`, AddressSanitizer and UBSan, contracts enforced, hardened libstdc++, `-Werror`; the thread test
under ThreadSanitizer). The detectable options are refused through `<lever/real.hpp>`
(`real.floating_refused.*`), mixing a double is refused at compile time (`real.floating_mix_refused`),
and under FTZ/DAZ a read or a birth from a double refuses to run (`real.subnormals_refused.{read,floating}`).
MSVC is checked by the CI only.

**Cost** (Apple Clang 21, `-O2`, x86-64, a read decided at the first levels): √2 or x·y + 1/3 about
7 µs, exp 23 µs, sin 29 µs, log 69 µs, atan 96 µs; an undecided comparison evaluates every level:
√2 · √2 == 2 2.4 ms, sin(π) == 0 0.18 s, exp(log 7) == 7 0.42 s.

**Compile time** (GCC 14, `ci/project/compile_budget.yml`, pinned container): the probe of
`<lever/real.hpp>` costs 1861.3 M instructions, 64 % of the N3 budget, which is kept: 319 M over
`certified`'s 1542.0 M, of which `<atomic>` about 230 M (measured over `<lever/certified.hpp>`), the
domain's own code about 90 M. The standard tools of the old code would not fit: `<memory>`
(`std::shared_ptr`) adds 2.18 G (3.72 G, beyond N3), `<mutex>` 166 M; hence the intrusive counts and the
lock-free publication. Measured by hand (not domain probes): `<lever/elementary/real.hpp>` 1917.1 M
(66 %), `<lever/elementary/constants.hpp>` 1545.3 M; `<lever/elementary.hpp>` is unchanged (811.6 M):
the functions on float and double do not pay for reals (S4).

**Remaining** (the next steps, in this order): the special functions on reals and Euler's γ, then the
special functions on certified numbers through balls (`special`); `root<n>`, `pow<y>` with exact
rational exponents, `hypot` and `cbrt` with the notation of charter §5.5; the exact uniform real of a
random stream (with `random`); text and formatting of every number type; a comparison with a ceiling
of its own if a measured use needs it; the constants of Calcium and the symbolic level (charter §5.3,
outside the skeleton).

## S18 — `special`, continued: incomplete gamma and beta functions, I_ν, transplanted (2026-12-06)

**Placement** (charter §5.1–§5.2). The rest of the old special functions joins the domain `special`
of S15 (N3, M4), in three headers that `<lever/special.hpp>` includes: `incomplete_gamma.hpp`,
`beta.hpp` (the complete and the incomplete beta functions) and `bessel.hpp`. Their means stay in
`lever::special::detail`: `detail/extended.hpp` (namespace `extended`: double-double values with an
exponent apart, so that no intermediate result overflows or falls into the subnormals and the
result is rounded once; double-double products and sums; exp and expm1 of a double-double
argument; log and log1p in double-double) and `detail/loader.hpp` (Loader's saddle-point
decomposition, 2000: Stirling's error δ, the deviance bd0, log Γ and log B in double-double). Two
generated tables: `detail/incomplete_gamma_tables.hpp` (lgamma(1 + a) by its series, Temme's
coefficients, four constants) and `detail/bessel_tables.hpp` (Debye's polynomials). The double rule
holds (0 violation). They stay in the domain header rather than in headers included on purpose (S4):
the probe grows by 128.8 M instructions (below), far within N3.

**Interface.** `lever::gamma_p`, `gamma_q`, `gamma_p_inv`, `gamma_q_inv`, `beta`, `lbeta`, `ibeta`,
`ibetac`, `ibeta_inv`, `ibetac_inv`, `cyl_bessel_i`: the names of `<cmath>` where it has them (`beta`
and `cyl_bessel_i`, C++17's mathematical special functions, with their order of arguments) and of
Boost.Math otherwise (`lbeta`: the old name). Two plain overloads per function, every argument of
one type, `double` or `float` (the float result is the double one rounded once); a mix of float and
double, integers or `long double` are ambiguous, hence refused, as `pow` in S13 (the old code
converted mixed and integer arguments to double). Wide contracts, `noexcept`, `constexpr`: outside
the domain the result is NaN, the old rules, as in S15.

**Guarantees, unchanged from the old code and now published in each header** (a forward bound, in
ulps of the exact value v):

| Function | double | float |
|---|---|---|
| every one of them | \|y − v\| < 0.51 ulp(v) | \|y − v\| < (1/2 + 2⁻²⁸) ulp(v) |
| `lbeta` | the same, or \|y − v\| < 2⁻⁷⁰ | \|y − v\| < (1/2 + 2⁻²⁸) ulp(v) + 2⁻⁷⁰ |

As in S15, the double bound is the one the old tests checked against mpmath (0.51 ulp), measured and
not proven; the float bound follows from it. (The old headers said "bit-exact": the old design's
reproducibility, same bits everywhere, which its decision 51 had already reduced to the R1 and R3 of
the charter, as published here.) `lbeta` is accurate in absolute value only near the curve
B(a, b) = 1, where log B vanishes, as the old header said (2⁻⁷⁰); its float bound adds the rounding
to that absolute term, which the old code did not publish. Each incomplete function computes the
smaller of its two sides and takes the other as 1 minus it: P and Q, I and 1 − I are accurate
relatively, even where tiny. A bound is claimed where it was measured, and each header says where:
P and Q for a from 2⁻⁶⁰ to 2²⁰ (their inverses for a up to 2¹² and probabilities down to 2⁻¹⁰⁰⁰);
`beta` and `lbeta` for parameters from 2⁻⁴⁰ to 2⁴⁰; I and 1 − I for parameters from 2⁻³⁰ to 2²⁰
(their inverses up to 2¹², probabilities down to 2⁻⁶⁰⁰); I_ν for ν up to 8192 and results from
e⁻⁷⁰⁰ to e⁷⁰⁰. Beyond, the same algorithms give results that were not measured: P and Q stay in
[0, 1], complementary and monotonic in x up to a = 10³⁰⁰ (tested), while the continued fraction of
the incomplete beta function takes milliseconds for parameters of 2⁴⁰ and overflows (NaN) beyond
about 2⁵⁰⁰, an open point (a uniform expansion would remove it, as Temme's does for P and Q).

**Constant evaluation.** The functions are `constexpr`, but some arguments take many steps (the
most expensive case of every 23rd of the vectors, measured with Clang): P and Q up to 300 000 of
Clang's steps, their inverses a million, I and 1 − I a million, their inverses 16 million (a Newton
iteration over continued fractions), I_ν 100 000; the functions of S15 stay within 30 000. That is
beyond Clang's default limit (2²⁰ steps) for the inverses of the incomplete beta function, and may
be beyond MSVC's for every family (not measured: MSVC counts its steps otherwise); GCC's default
(2³³ operations) suffices. The headers say so, and the tests of these families raise the limits
(`-fconstexpr-steps=100000000`, `/constexpr:steps1000000000`, in `tests/CMakeLists.txt`).

**§4.1 protections**: every new header is a protected region; the tests of the new families run a
second time under Clang's undetectable options and pass. The variant sees a missing protection:
with the regions of the five new headers emptied, under those options at `-O2` (Apple Clang 21), the
tests of the incomplete gamma and beta functions no longer end within two minutes (their continued
fractions miss their stopping test and run to their caps; P(2.5, 1) is 10 ulps off besides), and 546
of the 1 016 binary64 results of I_ν fall outside the bound. The detectable options are refused
through `<lever/special.hpp>` (`special.floating_refused.*`), and every public function calls
`require_subnormals()`: three new cases, `special.subnormals_refused.{gamma_q,ibeta,cyl_bessel_i}`
(results in the subnormals).

**Changed from the old code** (`wsl::special_functions`, `incomplete_gamma.hpp`,
`incomplete_beta.hpp`, `bessel.hpp`, `detail/extended.hpp`, `detail/loader.hpp`, tag v0.6.0):

- The tables and constants are identical, value for value; their generator asserts each truncation
  bound before writing. The constants of the old extended arithmetic that served the laws of
  `random` (entropies, skewnesses…) and its helpers unused here (`divide`, `ratio`, `interpolate`,
  `next_below`, `exact_split`, `times`, `ceiling`, `stirling_error_derivative`) are not
  transplanted; the approximate elementary functions it called become the correctly rounded ones of
  `elementary` and `fpa`, as in S15.
- `log_cyl_bessel_i` (log I_ν in double-double, for the von Mises law) is transplanted in
  `lever::special::detail`, as it was: no public function, no published bound; it becomes public,
  with its bound, when a law needs it.
- Defects found, all present in the old code:
  - `cyl_bessel_i` converted ν to a 64-bit integer to test it, undefined beyond 2⁶³ and for ±∞ (no
    constant expression); for ν above 2⁹⁹⁵ the exact product within x/ν overflowed (a meaningless
    result for ν = x = 10³⁰⁸, where +∞ is due): every double beyond 2⁵² is an integer, by its
    exponent, and for ν ≥ 2¹⁰⁰⁰ the result is 0 or +∞ by the sign of η, x/ν formed on scaled
    operands;
  - the inverses chose the side of the bracket by the sign of the slope, 0 where the density
    underflows while the probability is 0 or 1: for concentrated laws (I_x(10⁵, 10¹⁰), P(a, x) for
    a near the largest double) the search ended at a wrong point (1/2 for `ibeta_inv`, 2⁸⁰ for
    `gamma_q_inv`); the direction now follows from the side alone (P and I increase with x, Q and
    1 − I decrease);
  - three exact products beyond the range of Dekker's product (factors above 2⁹⁹⁵) gave NaN: in
    Stirling's error δ(y) (lbeta and the prefixes for parameters above 2⁹⁹⁵: δ(y) < 2⁻⁹⁰³ is now
    1/(12y) in double), in the last Newton step of the inverses (`gamma_p_inv` near the largest
    double: x scaled first), and the start of Wilson and Hilferty beyond 2¹⁰²³ fell back to the tails
    with lgamma(a) = +∞ (now the largest double);
  - log B(a, b) for a and b both above 2⁸⁰⁰ formed a + b, which may overflow (`lbeta(DBL_MAX, 2)`
    was NaN, `beta` +∞): computed on parameters scaled by 2⁻²⁰⁰, homogeneous of degree 1 up to terms
    below an ulp;
  - Q(a, x) for a below 2⁻⁹⁰⁰ lost the products of a in the subnormals (1.4 ulps off for
    a = x = 2⁻¹⁰⁷⁴): computed for a · 2²⁰⁰ and scaled back exactly (Q is linear in a far below an
    ulp there);
  - I_x(+∞, b) at x = 1 gave 0 instead of 1 (the rule for a = +∞ came before the one for x = 1);
  - `beta(1, b)` for b ≤ 2⁻¹⁰²⁴ overflowed in 1/b (no constant expression for GCC): written out.
- Constant evaluation: `is_finite` tested x − x == 0, a NaN for ±∞ (no constant expression for
  Clang): on the bits now.
- A slip of the transplant, caught by UBSan under GCC 16: `fpa`'s exponent of 0 is INT_MIN (the
  old helper's was −1075), and normalizing a zero (a prefix that underflows, in the slope of an
  inverse) negated it; a zero is now normalized to zero explicitly.
- The old mixed and integer overloads and the deleted `long double` ones are not transplanted (S13).

**References** (charter §2.2, rank 1). `tools/references/special.py` writes the two new tables and
`tests/special/parametric_vectors.hpp` (660 KB, 8 725 cases, as in S15: the arguments, the correct
rounding and the range the bound accepts, as bit patterns; the domain's vectors now weigh 1.3 MB).
mpmath's `gammainc` does not converge for a near 10⁶ and its `betainc` takes minutes for large
parameters: the references sum the series and continued fractions themselves, at the working
precision (P and 2P bits, which must agree), and the inverses are solved by Newton's method in
mpmath, bracketed, on the logarithm of the side asked for; `besseli` is mpmath's (seconds per value
beyond ν = 10⁴, hence ν ≤ 8192). Two traps found on the way, both handled in the generator: log B
from three log Γ cancels without warning (log B(2¹⁰²⁴, 2) came out 0 at both precisions: the terms
are now computed with as many more bits as their magnitude), and a value far below the subnormals
is now rounded to ±0 without forming its exact rational (for exp(−4·10⁸), that took minutes). Points: a spread
over each domain (the switch to Temme's expansion at a = 50 and |η| = 1, the far tails, small
parameters, the means of the beta laws within six standard deviations, the switches of I_ν to
Debye's and Hankel's expansions, integer orders), chosen with exact or correctly rounded operations
only. The whole generator takes 3 min 42 s on a laptop (28 s before).

**Tests.** The vectors at run time, and every 23rd case in constant evaluation; rank 3: exceptional
values, P(1, x) = 1 − e^(−x), Q(1/2, x) = erfc(√x), P + Q = 1, I_x(1, 1) = x exactly, I_x(3, 1) = x³,
I_x(a, b) = 1 − I_(1−x)(b, a) bit for bit, the symmetry of B, lbeta(1, b) = −log b, round trips
through the inverses, I_(−n) = I_n and I_n(−x) = (−1)ⁿ I_n(x) bit for bit, I_(1/2)(x) = √(2/(πx))
sinh x, the recurrence of I_ν across its regimes, and P and Q up to a = 10³⁰⁰. On the vectors (Apple
Clang 21, `-O3`), every result is the correct rounding but one `lbeta` per format (within its
bound), as the old measurements found (0.500 ulp, 100 %). They pass with Apple Clang 21 (local build
with `-DLEVER_WERROR=ON`, `build.sh release` with the undetectable-options variant, `build.sh fma`)
and GCC 16 (`-O1`, AddressSanitizer and UBSan, contracts enforced, `-Werror`; and `-O2
-march=x86-64-v3 -ffp-contract=fast`, fused multiply-adds within the bounds), which evaluates the
strided cases within its default limit. MSVC is checked by the CI only.

**Cost** (Apple Clang 21, `-O2`, x86-64 without FMA, per call): P and Q 2 to 4 µs, their inverses 10
to 13 µs (a from 2.5 to 100); `beta` 1.3 µs, `lbeta` 0.3 µs; I and 1 − I 6 µs (parameters of a few
units) to 16 µs (hundreds), their inverses 55 to 135 µs; I_ν 1 to 2 µs by the series and Hankel's
expansion, 13 µs by Debye's.

**Compile time** (GCC 14, `ci/project/compile_budget.yml`, pinned container): the probe of
`<lever/special.hpp>` costs 1071.6 M instructions (library cost 1052.3 M), 128.8 M more than S15's
942.8 M, 37 % of the N3 budget, which is kept.

Set aside: correctly rounded versions (S15: an accurate phase per function); a uniform expansion for
the incomplete beta function of large parameters (DLMF 8.18); `log_cyl_bessel_i` and the other
Bessel functions (J, Y, K) until a use needs them; the overloads on `real` and certified numbers
(with the special functions on those types, S17).

## S19 — `mdarray`: multidimensional arrays, transplanted; lazy expressions measured and decided (2026-12-06)

**Placement** (charter §5.1). The domain `mdarray` (`<lever/mdarray.hpp>`, N2 Substrate, outside the
strata, no `DEPENDS`): charter §5.1 names it in the substrate, and its requirements on the elements
are syntactic (`+`, `*`, `==`), as in the standard and in the old design (V6: independent of the
structures); it includes `core` only (double rule: 0 violation). Headers: `extents.hpp`,
`layout.hpp`, `view.hpp`, `mdarray.hpp`, `expression.hpp`, `reduce.hpp`; internal means in
`lever::detail::md`. The operators live in `lever::detail::mdops`, which only arrays, views and
expressions associate with (an empty base class), so that argument-dependent lookup never offers them
for the other types of `lever` (`rational + rational` does not see them).

**Interface** (the decisions of the old design document kept unless said below):

- `lever::extents<I, n…>`, `lever::dextents<I, R>`, `lever::dims<R, I = std::size_t>` (C++26, P2389),
  `lever::dynamic_extent`; `layout_right`, `layout_left`, `layout_stride` and their mappings: the names
  and meaning of `<mdspan>` (A5 of the old design: types of our own, because `m[i, j]` with axes needs
  them and GCC 14 has no `<mdspan>`). Addition: `extents::contains(i…)`, always checked.
- `lever::mdarray_view<T, E, L>`: the meaning of `std::mdspan` with its default accessor, named
  "view" (charter §4.2: every returned object is regular or named "view"): a pointer and a mapping;
  copying it copies the reference; no equality.
- `lever::mdarray<T, E, L>`: owning, regular (deep copy, assignment, `==` returning `bool`: the same
  extents and equal elements, whatever the layouts). Storage: a built-in array when every extent is
  static (no allocation, entirely constexpr: 3 × 3 tensors), the heap otherwise (`new T[n]()`,
  constexpr as a transient allocation); layouts `layout_right` (default) and `layout_left` only (an
  owning array is exhaustive). Nested literals from rank 2 (`{{1, 2}, {3, 4}}`; not in rank 1, where
  `{3}` would read as an element or an extent). Views of an array only from an lvalue: `view() &&` and
  the conversion of an rvalue are deleted (a view of a temporary would dangle: excluded by
  construction). A moved-from array with dynamic extents is empty.
- Expressions (`<lever/mdarray/expression.hpp>`): `+ − × /` between arrays, views and expressions of
  one rank, scalars applied at every position, unary `−` and `+`, `+= −= *= /=`, and
  `lever::vectorize(f)` for any function (the old I11; a plain call when no argument is an array).
  `lever::mdarray c = a * b + 1;` deduces the element type and the extents (a static extent wins).
- Reductions (`<lever/mdarray/reduce.hpp>`): `lever::sum`, `prod`, `min`, `max` of arrays, views and
  expressions (`lever::sum(x * y)`: a dot product without a temporary array).

**Contracts and errors** (charter §4.4). Narrow contracts with `LEVER_PRE`, never `noexcept`: element
access (`m[i, j]`: the position lies in the index set; tested to terminate under `enforce`), extents
nonnegative and representable, static extents matching, `extent(r)` with r < rank, rectangular
literals, a nonempty array for `min` and `max`. Shapes: static extents that differ are refused at
compile time (a constraint: `requires { a + b; }` is false, the traits do not lie); dynamic extents
that differ leave the result absent (case 3), and the check, one comparison per dimension, is
negligible beside the operation, hence always made (cost rule): it throws `lever::shape_mismatch`,
derived from `std::exception` like `lever::undecidable` (S14), without `<stdexcept>`. Assigning an
expression gives the array the value and the shape of the expression (`c = a + b` is
`c = mdarray(a + b)`), as the copy assignment of a regular type does (the old I13 refused another
shape). Elements are never narrowed: an expression converts into an array of T only if `T{v}` is
valid (an expression of doubles does not become an array of ints).

**Aliasing** (charter §2.1: excluded or detected). Assigning an expression to an array computes in
place, in one loop, when every operand either lies outside the array's storage or reads it at the
positions written (the same pointer and the same mapping: `x = x * 2 + y`, `x += y`); otherwise (a
transposed or shifted view of the result: `x = t + 0` with t the transposed view of x, `x += t`) it
computes into new storage, then moves it in (I12 of the old design, kept). The check compares address
ranges (`std::uintptr_t`, without `<functional>`); during constant evaluation, where unrelated
pointers cannot be ordered, any other storage counts as overlapping. The fused loop carries an
independence hint (`#pragma clang loop vectorize(assume_safety)`, `GCC ivdep`, MSVC `loop(ivdep)`),
true once the check has passed: without it `x = x + s * y` stays scalar (measured: 2 times the
hand-written loop at 10³ elements).

**Reductions in a fixed order** (charter §2.3, R2 by construction). The values are taken in row-major
order of their positions, whatever the layout, and combined by NumPy's pairwise summation (the old
I9): below 8 terms in order; up to 128, 8 interleaved accumulators combined as a balanced tree; beyond,
two halves, the first a multiple of 8. The tree depends on n only; its leaves are blocks of at most
128 consecutive terms (a constant, never a function of the number of cores), so an execution layer
can compute them in any order on any number of threads and combine them by the same tree:
`detail::md::pairwise_leaves` and `pairwise_combine` give that structure. The library has no
execution layer yet (it comes as its own step, with the parallel paths of the solvers); the test
`mdarray.reproducibility` plays its part with `std::thread`: 1, 2 and 4 threads, each taking every
T-th leaf, give the bits of `lever::sum` for 10³ to 10⁶ terms. Changed from the old code: a sum or a
product starts from its first term instead of 0 (the sum of {−0} is −0, as in IEEE 754 and
`math.fsum`), and sums are not marked `fp contract(fast)` (the old decision 51): the compiler's
contraction setting applies, the same for a given build (R1, R3).

**Lazy expressions: measured; the fallback of charter §4.2 adopted.** S12 deferred the decision to
the first dynamic array. `tools/mdarray/lazy_expressions.cpp` measures `r = a + b + c` and
`x = x + s * y` (the result also an operand) on arrays of 10³ to 10⁷ doubles, and `r = a + b + c` on
10³ to 10⁶ `lever::rational`, in five forms against the hand-written loop: (a) eager operators, (b)
eager operators that add into an rvalue operand's storage (`(a + b) + c`), (c) lazy expressions that
own their operands over copy-on-write storage (atomic count), fused, (d) lazy expressions that borrow
their operands, fused, and `lever::mdarray` as implemented (the form (d)); and writing every element
through `r[i] = a[i]`, uniquely owned against copy on write (the count tested at every write, or a
flag of the handle tested first). Apple Clang 21, `-O2`, i7-9750H, best of three rounds, ns per
element (allocations per statement in parentheses):

| Statement | n | hand | (a) eager | (b) reuse | (c) owning | (d) borrowing | lever |
|---|---|---|---|---|---|---|---|
| `r = a + b + c` | 10³ | 0.36 | 1.04 (2) | 0.82 (1) | 0.37 | 0.33 | 0.34 |
| | 10⁵ | 0.77 | 1.72 (2) | 1.35 (1) | 0.76 | 0.78 | 0.77 |
| | 10⁷ | 2.43 | 6.57 (2) | 4.30 (1) | 2.09 | 2.04 | 2.02 |
| `x = x + s * y` | 10³ | 0.28 | 0.86 (2) | 0.61 (1) | 0.51 | 0.25 | 0.30 |
| | 10⁵ | 0.50 | 1.54 (2) | 1.13 (1) | 0.67 | 0.48 | 0.50 |
| | 10⁷ | 1.22 | 5.54 (2) | 3.98 (1) | 1.43 | 1.32 | 1.34 |

| `r[i] = a[i]`, every element | n | uniquely owned | lever | copy on write (count) | copy on write (flag) |
|---|---|---|---|---|---|
| | 10³ | 0.17 | 0.16 | 3.43 | 1.60 |
| | 10⁵ | 0.40 | 0.42 | 3.61 | 1.66 |
| | 10⁷ | 1.21 | 1.21 | 3.52 | 1.97 |

GCC 16.2 (`-O2`, pinned container, 2 CPUs: noisier, up to 10⁶ elements for its memory) agrees: eager
1.9 to 5.0 times the hand-written loop, reuse 1.6 to 2.3 times, both lazy forms at its speed or
faster, `lever` 0.5 to 0.9 times (the hand-written loop through `owned<T>::operator[]` is not
vectorized by GCC, the independence hint vectorizes `lever`'s); element writes on copy-on-write
storage 3.0 to 8.9 times slower (count), 1.8 to 4.3 times (flag).

With `lever::rational` the arithmetic of the elements dominates: 1 000 to 1 450 ns per element for
every form, the differences within the noise of the runs (±20 %); the eager form makes 19.7
allocations per element against 17.7 for the hand-written loop and both lazy forms (18.7 for the reuse
form), as S12 measured on Kⁿ (+16 %).

What the figures say:

1. Fusion is what matters. The eager form costs 2.2 to 5.2 times the hand-written loop, the reuse form
   1.7 to 3.4 times (fewer allocations, the same extra passes over memory); both lazy forms run at the
   speed of the hand-written loop, without allocation; `lever::mdarray` matches it on every row.
2. Owning costs what the laziness does not repay. For an expression to own its operands without
   copying them, arrays must share their storage and copy it on write, so every write through `m[i]`
   must first check that the storage is not shared: element loops become 3 to 20 times slower (count),
   1.6 to 9 times with a flag of the handle; compilers cannot hoist the check out of the loop (the copy
   it may trigger changes the storage). That loop is the hand-written code of charter §4.5, the
   reference of the pit of success, and the cost falls on every array of every program; the gain, a
   named expression that behaves like an array, is what `lever::mdarray c = a + b;` already gives at
   the same length. The fused loops of (c) and (d) run alike (the gap of (c) on `x = x + s * y` is the
   independence hint missing from its measuring code, not the ownership).
3. Copy on write also brings atomic counts (an array copied to another thread), copies across memory
   spaces once the GPU comes (charter §1: memory space as a parameter), and a subtler aliasing check
   (shared storage would be the normal case).

**Decision: the fallback of charter §4.2.** Expressions borrow the arrays and views they read and are
computed where they are written, by the array that receives them (`lever::mdarray c = …`, `c = …`,
`c += …`) or by a reduction (`lever::sum(x * y)`), in one loop; arrays stay uniquely owned and
regular, with no check on element writes. A temporary array operand (`f() + a`) is moved into the
expression, which owns it. **A named expression is refused at compile time**: every use of an lvalue
expression — as an operand, to construct or assign an array, in a reduction — is a deleted overload
whose template parameter names the rule
(`a_named_expression_is_refused_name_the_array_mdarray_c_equals_expression`, printed by GCC; Clang
shows the deleted declaration, which carries it). Declared limit: C++ cannot refuse the declaration
`auto e = a + b;` itself (guaranteed copy elision materializes the prvalue without a constructor, and a
deleted destructor would refuse the temporaries too); `e` is then unusable, and `std::move(e)` remains
an explicit escape, valid while the arrays `e` reads live (the old L2). The text of charter §4.2
describes the owning form first: settling it on its fallback is the user's decision to confirm. Kⁿ
(S8) stays eager: its vectors allocate nothing over fields of machine words, and S12 measured +16 %
over `rational`.

**Pit of success** (charter §4.5). *Length*: `lever::mdarray c = a * b + 1;` against an allocation,
two nested loops and an index expression per operand. *Speed*: the row `lever` above. *Error message*:
using a named expression, `auto e = a + b; lever::mdarray<double, lever::dims<1>> const c = e;`, gives
with GCC 16 `use of deleted function 'lever::mdarray<…>::mdarray(a_named_expression_is_refused_name_
the_array_mdarray_c_equals_expression&&) [with a_named_expression_is_refused_… = lever::detail::md::
elementwise<lever::detail::md::add_op, …>]'`, and with Apple Clang 21 `conversion function from
'elementwise<…>' to 'const lever::mdarray<double, lever::dims<1>>' invokes a deleted function`, then
the note `has been explicitly marked deleted here` whose excerpt shows the parameter's name. A 2 × 3
array plus a 3 × 2 one (static extents) gives `invalid operands to binary expression`, the constraint
`shapes_agree` named in the notes.

**Changed from the old code** (`wsl::mdarray`, tag v0.6.0):

- Names: `mdspan` becomes `mdarray_view` (charter §4.2), `to_mdspan()` becomes `view()`, of lvalues
  only; no `Container` parameter (P1684): the storage is the domain's own (a built-in array or the
  heap), without `std::array`, `std::vector` and `<memory>`; no `std::mdspan` interoperability yet.
- `==` returns `bool` (a regular type) instead of a mask; elementwise comparisons, masks, `where`,
  `all`, `any`, `count` are not transplanted (they wait for a notation that keeps `==` regular).
- Narrow contracts through `LEVER_PRE` (the old `precondition` was `noexcept` and aborted with a
  message in French); the old `noexcept` on narrow functions is gone (Lakos rule); shapes that differ
  throw instead of violating a precondition; no narrowing into the result.
- Expressions: the old ones held views of every array operand; a temporary array is now owned. The
  old fast mode's `fp contract(fast)` marks and the lanes of the old reproducible mode (removed by the
  old decision 51) are not transplanted.
- Assigning an expression of another shape gives that shape (the old code refused it).

**Compile time** (GCC 14, `ci/project/compile_budget.yml`, pinned container): the probe of
`<lever/mdarray.hpp>` costs 250.5 M instructions (library cost 231.2 M, of which `core` about 113 M),
13 % of the N2 budget (1.9 G), which is kept. The standard headers of the old code would not fit:
`<memory>` alone costs 3.33 G, `<vector>` 770 M, `<array>` 343 M (S8), `<utility>` 200 M (for
`std::move`, `std::forward` and `std::index_sequence`); the domain uses `<type_traits>`,
`<initializer_list>`, `<exception>`, `<cstdint>` and `<cstddef>`, with a minimal tuple of its own for
the operands and its own `move`, `forward` and `declval`.

**Verification** (charter §2.2). Ranks 2 and 3, no reference vectors (the arithmetic is the
elements'): `tests/mdarray/extents.cpp` (the formulas of the three layouts, at compile time),
`array.cpp` (construction, regularity, views of lvalues only, layouts compared position by position,
`lever::rational` elements), `expression.cpp` (every operation against the hand-written loop on
doubles and rationals, scalars, shapes, aliasing with transposed and shifted views, refusal of named
expressions through the traits, constant evaluation), `reduce.cpp` (the error of the pairwise sum
against the exact sum in `lever::rational`, within (32 + ⌈log₂ n⌉) u Σ|xᵢ|; the same bits for every
layout and for a fused expression and the array it computes; the leaves combined by the tree equal the
sum for every n up to 300, then every 97th up to 5 000; NaN, −0, exact sums), `reproducibility.cpp`
(R2 above), `index_enforce.cpp` and the compile-fail test `mdarray.named_expression_refused`. They pass
with Apple Clang 21 (local build with `-DLEVER_WERROR=ON -DLEVER_CHECK_HEADERS=ON`, all tests) and GCC
16 (`-O1`, AddressSanitizer and UBSan, `_GLIBCXX_ASSERTIONS`, contracts enforced, `-Werror`, the
headers on their own). MSVC is checked by the CI only.

**Remaining** (the old code had about 8 700 lines with its tests; about 1 600 are transplanted or
rewritten): positions and displacements (`mdposition`, `mddisplacement`, `wrap`, `clamp`, `concat`,
norms; D1 to D28 of the old design); the world of axes (`m[i, j]`, sums decided by the left-hand side,
broadcasting, `kronecker`, reductions along axes, and the fixed-step plans, lanes and cache blocking
of the old `indexed.hpp`, about 2 300 lines); the functions of `<cmath>` elementwise (through the
correctly rounded functions of `elementary`, N3, which the substrate cannot include: a binding header,
or `vectorize` meanwhile); comparisons, masks, `where`, `all`, `any`, `count`, `argmin`, `argmax`,
elementwise `min` and `max`; `at()` (checked access); slicing views (`submdspan`), `roll`, `shift`;
assigning expressions to views; custom accessors and `std::mdspan` interoperability; exact sums
through `fpa`'s long accumulator; the execution layer (threads, then GPU); faster reductions of
layouts other than row-major (one division per term today).

Set aside: lazy expressions owning their operands (above); eager operators, with or without reuse
(2.2 to 5.2 and 1.7 to 3.4 times the hand-written loop); `std::vector` storage (770 M instructions of
compile time); `lever::mdspan` as the name of the view (not named "view", charter §4.2); `==` as a
mask (not regular); refusing an expression of another shape in an assignment (the copy assignment of
a regular type replaces the shape); a narrow contract for shapes that differ (the check is negligible,
the cost rule of charter §4.4).

**Open, for the user**: confirming the fallback of charter §4.2 (above) and updating its text;
`lever::shape_mismatch`, a second exception type of the library (the open question of S6); the
refusal of narrowing into a result (`lever::mdarray<double, …> c = int_array + 1` is refused; with
deduction, `lever::mdarray c = int_array + 1` is an array of ints).

## S20 — `sets` and `measure_theory`: intervals with honest membership, measures with exact masses, transplanted (2026-12-06)

**Placement** (charter §5.1–§5.2). Two domains:

| Domain | Header | Level | Stratum | Depends on | Content |
|---|---|---|---|---|---|
| `sets` | `<lever/sets.hpp>` | N1 | M0 | `logic` | `sets::interval<T>`, `sets::open`, `sets::infinity`, `sets::discrete_order`; the suite `check_set_operations` |
| `measure_theory` | `<lever/measure_theory.hpp>` | N4 | M4 | — | `extended_nonnegative<K>`, the concept `measure`, Lebesgue's, counting and Dirac's measures, `c * μ`, `μ + ν`, `restriction`, `pushforward` by `affine_map<K>`; the suite `check_measure` |

- `sets` holds the notion of a set of points of the line and its operations: M0. An interval is defined
  by an order, which the charter puts in M1; it uses no structure of M1, only a decidable total order
  on the type of its bounds (`std::totally_ordered`, as Bourbaki defines intervals in the Theory of
  Sets, ch. III §1), so it stays in M0 with the sets it serves; an `order` domain (M1) comes with the
  first order-theoretic algorithm. N1: it is a theory (a notion over any type of bounds), and N1, N4
  and N5 must reach it without a named specialization; the substrate cannot (N1 and N2 ignore each
  other), which nothing needs. It includes `logic` (same stratum: `DEPENDS logic`) for the tribool of
  memberships, and the core.
- No N3 part was needed: membership of a number of N3 (`real`, `certified`) goes through the
  number's own comparisons, generically. The images of intervals with floating-point bounds (rounded
  outward through `fpa`, the old supports of laws) would be the N3 part (stratum M2, the arithmetic of
  numbers); not transplanted until a domain needs them (below).
- `measure_theory` is generic over the theories (masses in any exact ordered ring, Lebesgue's measure
  over any ordered field, constructions over any measure): N4, in M4 (Analysis, charter §5.2). It
  includes `algebra` (M1), `sets` and `logic` (M0), lower strata, and no N3 type; its tests use
  `rational` and `integer`. The double rule holds (`ci/project/double_rule.py`: 0 violation, 18
  domains).
- `lever::integer` declares its order discrete beside its definition (`template <> struct
  sets::discrete_order<integer> : std::true_type {}`, so every user of `interval<integer>` sees it):
  `integer` (N3, M2) includes `<lever/sets/discrete.hpp>` (N1, M0), allowed by the double rule.

**Admission** (charter §4.7). `sets`: statable axioms (membership of an intersection, inclusion,
equality, the convex hull as the smallest interval containing both), a conformance suite
(`check_set_operations`), and admitted notions that need it: the measures below (their measurable sets
are generated by intervals) and, to come, the supports of laws and the domains of functions.
`measure_theory`: statable axioms (μ(∅) = 0, countable additivity), a conformance suite
(`check_measure`), and an admitted notion that needs it to be stated faithfully: the laws that
`random` (M6) claims to realize exactly are probability measures, and the domain of laws to come
states them as measures (the old `probability` was built on `measure_theory`). The restriction of a
measure was waiting for the sets (decision 53, point 6, of the old repository).

**Intervals** (`lever::sets::interval<T>`, the old `wsl::sets::interval`, decision 76 of the old
repository):

- *The set*: {x : a ≤ x ≤ b}, each bound included, excluded (`sets::open(a)`) or infinite
  (`±sets::infinity`, or ±∞ of a floating-point type), an infinite side open. The points are the
  integers when T is a type of integers (`sets::discrete_order<T>`: the machine integers, and
  `lever::integer` by declaration), the real numbers otherwise: a bound denotes its exact value
  (`interval<double>(0, 0.1)` is [0, x] for x the double nearest 1/10). T must have a decidable total
  order (`std::totally_ordered`): emptiness, inclusion and equality are decided (bool); real numbers as
  bounds wait for a notion of their own.
- *Normal form*: in ℤ an excluded bound becomes the included neighbour when T has it; ]INT_MAX, +∞[
  stays (a nonempty set of integers, none of them an int), and so the equality of sets is the equality
  of normal forms. +∞ as a lower bound or −∞ as an upper bound give the empty set ({x : +∞ ≤ x} is
  empty). The default interval is the empty set: the type is regular.
- *Membership is honest* (charter §1, §2.1): `I.contains(x)` compares x with the bounds, so its type
  is that of the comparisons: a bool for a double, an integer or a rational; a `lever::tribool` for a
  `real` or a `certified<F>` (`interval<rational>(0, 1).contains(√2 · √2 / 2)` is undecided, its use as
  a bool throws `lever::undecidable`); a type that does not mix with the bounds is refused (a double
  in an interval of rationals). A NaN or an infinite floating-point value is no point of the line,
  never a member.
- *Bounds*: a value converts to T implicitly; between machine numbers only when every value converts
  exactly (an int into a long or a double, not into an unsigned, a short or a float; a float into a
  double, never a double into a float or an int), never a bool (constraints, so the traits say so: the
  old `static_cast` truncated 0.5 to 0 and rounded silently); a NaN bound
  is a precondition violation (`LEVER_PRE`), as are `lower()` and `upper()` of the empty set or of an
  unbounded side (except for a floating-point T: ∓∞).

**Conformance suites** (charter §4.6, §7.3). `check_set_operations<S>(draw_set, draw_point)` checks, on
sets and points drawn by index, x ∈ A ∩ B ⟺ x ∈ A and x ∈ B, the commutativity, associativity and
idempotence of ∩, A ∩ B ⊆ A, A ⊆ B ⟺ A ∩ B = A, A = B ⟺ A ⊆ B ⊆ A, the empty set, and the laws
of the convex hull; a law on tribool memberships is refuted only when both sides are decided and
differ (the verdict "certified" of charter §2.2). It runs on intervals of doubles, ints, integers and
rationals, with certified points, and refutes a type whose intersection is wrong. The frame of the
suites (report, options, the loop that stops at the first counterexample) moved from
`<lever/algebra/conformance.hpp>` to `<lever/core/conformance.hpp>`, so that M0 can use it without
including M1; `algebra` includes it, its suites unchanged.

**Measures**. A measure on the Borel sets of the line is determined by its values on the intervals
when it is σ-finite: the intervals form a semiring that generates the Borel σ-algebra, and
Carathéodory's extension is unique (Folland, *Real Analysis*, 2nd ed., 1999, §1.4–1.5). Every measure
of the library is σ-finite, so a measure is a type with `value_type` (the type of its points, the
bounds of the intervals it measures), `mass_type` (an exact ordered ring opting in to
`commutative_ring`) and `μ(I)`, the notation of mathematics, returning `extended_nonnegative<K>`:
[0, +∞] over K, with 0 · ∞ = 0 and no subtraction (Rudin, *Real and Complex Analysis*, 3rd ed., §1.22).
No floating-point masses: a double is no ring (§2.1); approximate measures come with the laws, as the
old densities did.

- `lebesgue<K>` (`lebesgue_measure<K>`): length of an interval with bounds in an ordered field
  (`rational`), +∞ when unbounded. `counting_measure<Z, K = Z>`: the number of integers of an interval,
  counted in an exact ring (`counting_measure<int>` is refused: the count overflows;
  `counting_measure<int, integer>` counts exactly). `dirac(x)` (`dirac_measure<T, K = T>`): a unit
  mass at x, its masses in K (`dirac_measure<double, rational>` for a point that is a double).
- Constructions, measures again: `c * μ` for a finite c ≥ 0 (∞ · λ would not be σ-finite), `μ + ν`
  (same points, same masses), `restriction(μ, B)`: A ↦ μ(A ∩ B), `pushforward(μ, f)`: A ↦ μ(f⁻¹(A)) for
  a map that gives the preimage of an interval as an interval, `affine_map<K>(a, b)` (x ↦ ax + b,
  a ≠ 0, exact images and preimages, sides swapped when a < 0). `total_mass(μ)` = μ(ℝ).
- Notation: the operators `+` and `*` on measures revise the old decision 53, which set them aside
  because `0.5 * N1 + 0.5 * N2` could be read as the law of `0.5 X + 0.5 Y`. In measure theory cμ and
  μ + ν are the notation (½P₁ + ½P₂ *is* the mixture), and with laws not being random variables the
  reading is the mathematical one; provisional, for the user to confirm.
- Contracts: a mass is nonnegative and `value()` requires a finite one, a scale factor is nonnegative,
  a slope is nonzero, a Dirac point is a point of the line (not NaN, not ±∞): `LEVER_PRE`, never
  `noexcept`, each tested to terminate under `enforce` (`measure_theory.precondition.*`,
  `sets.precondition.*`).

`check_measure(μ, draw_set, draw_point)` checks μ(∅) = 0, μ ≥ 0, monotony, additivity over an interval
split at a drawn point (both ways: ]−∞, c[ ∪ [c, +∞[ and ]−∞, c] ∪ ]c, +∞[), and modularity
μ(A ∪ B) + μ(A ∩ B) = μ(A) + μ(B) when A ∩ B ≠ ∅; with them μ is finitely additive on the intervals, the
premeasure of Carathéodory's extension. Countable additivity is about limits: it cannot be refuted on
finitely many samples and is proven for each measure (Lebesgue's: Folland, §1.5; the others follow
from it and from the definitions). The suite runs on every measure and construction of the library and
refutes the square of the length and the function equal to 1 on every nonempty interval.

**Changed from the old code** (`wsl::sets`, `wsl::measure_theory`, tag v0.6.0):

- Intervals: membership with tribool; NaN and ±∞ never members (the old `]0, 1[` contained NaN: an
  excluded lower bound was tested as `!(x ≤ a)`); +∞ below or −∞ above give ∅ instead of
  `std::domain_error`; a NaN bound and the bound of an unbounded side are preconditions, not
  exceptions (no `<stdexcept>`: 413 M instructions, beyond N1); ℤ up to the limits of a machine
  integer (]INT_MAX, +∞[ was ∅); the default interval is ∅ (it was private); the empty set is bounded;
  bound conversions that may change the set are refused; no
  `<format>`, `<string>`, `<ranges>`, `<tuple>`, `<utility>`.
- Measures are set functions with exact masses; the old ones carried densities (Radon–Nikodym
  derivatives in double) with respect to declared reference measures, for the laws of `probability`.
- Not transplanted, with the laws or the domains they need: densities, log-densities and reference
  measures (they serve the laws; their check needs integration, M4); `total_mass` in double; the
  product measure and the tensor power (they need cartesian products of sets: boxes); the convolution
  and its identities (laws); `weighted_sum` (replaced by `+` and `*`); images by monotone maps with the
  derivative of the inverse (densities); the surface of the sphere, the simplex, the symmetric and
  hermitian matrices, the Haar measures of O(n) and U(n) (geometry, M5, and groups); the domain
  extensions through which constructions inherited the members of laws; the images of intervals with
  floating-point bounds (Minkowski sum, a·I + b, monotone images, rounded outward); `interval<bool>`,
  the product order on complex numbers, tuples and arrays; `to_string`, `std::format`, `<<`.

**Verification** (charter §2.2). Rank 2: `tools/references/sets.py` (standard library, `--check` in
the References job) never compares sides: it defines each interval by its membership predicate,
evaluates it on witness points (each bound value, midpoints and the points beyond them, as fractions;
in ℤ each bound value and its neighbours, beyond the limits of int), and reads normal forms,
intersections, convex hulls (the smallest convex set containing A ∪ B), inclusion and equality from the
witnesses: 220 pairs of intervals of doubles (zeros of both signs, subnormal, largest, ±∞ as values) and
160 of ints up to their limits, with the membership of 18 and 36 points (NaN and ±∞ included). Checked
at run time, and every fourth case in constant evaluation (NaN points at run time only). Rank 1:
`tools/references/measure_theory.py` (Python's `Fraction` and `int`) computes masses by other formulas:
image measures by the change of variables (f#λ(A) = λ(A)/|a|, f#(λ restricted to B)(A) = λ(A ∩
f(B))/|a|) where the library takes preimages, Dirac masses by membership, counts in ℤ: 240 intervals
with rational bounds for four measures, 160 with integer bounds up to ±2^100 for two, 120 with int
bounds up to the limits of int. Rank 3: the conformance suites above; identities on 3000 intervals
(f#λ = λ/|a|, f#δₓ = δ_f(x), f#(μ + ν) = f#μ + f#ν, g#(f#μ) = (g∘f)#μ); the measures and [0, +∞] in
constant evaluation; the types refused. They pass with Apple Clang 21 (local build with `-DLEVER_WERROR=ON
-DLEVER_CHECK_HEADERS=ON`, all 172 tests) and GCC 16 (`-O1`, AddressSanitizer and UBSan,
`_GLIBCXX_ASSERTIONS`, contracts enforced, `-Werror`, the headers on their own; the 93 tests of the
61 sources the change selects). MSVC is checked by the CI only.

**Compile time** (GCC 14, `ci/project/compile_budget.yml`, pinned container): the probe of `<lever/sets.hpp>`
costs 206.8 M instructions, 94 % of the N1 budget (220 M), which is kept: `logic`'s 153.0 M (the
tribool of memberships, `<exception>`) and the core's contracts (`<cstdio>`, `<cstdlib>`, about 43 M)
are most of it. `<limits>` would add 58 M, beyond the budget: the interval takes +∞ from the compilers'
intrinsic (`__builtin_huge_val`, which their `<limits>` use) and the extremes of an integer type from
its width. The next growth of N1 will call for a decision on its budget. `<lever/measure_theory.hpp>`
costs 218.3 M (64 % of N4, kept). The conformance suites, outside the probes (S4):
`<lever/sets/conformance.hpp>` 1083.1 M and `<lever/measure_theory/conformance.hpp>` 1097.0 M
(`<string>`), `<lever/algebra/conformance.hpp>` 1060.3 M (the frame moved to the core costs nothing
more); `<lever/integer.hpp>` 1434.6 M (its declaration of a discrete order: nothing measurable).

**Open, for the user**: the operators `+` and `*` on measures (above); the stratum of intervals (M0
with the sets, or M1 with the order); masses in exact rings only until the laws bring approximate
ones; the namespace `lever::sets` (`sets::interval`, `sets::open`, `sets::infinity`: a
`lever::infinity` would be shadowed by local variables of that name in several headers, and
`lever::open` is a common word).

**Remaining**: cartesian products of sets and boxes, then the product measure and the tensor power;
densities with respect to a reference measure (with integration and the laws); the images of intervals
with floating-point bounds rounded outward (the N3 part, with the supports of laws); unions of
intervals (the algebra of sets they generate) and the measure of a finite union; σ-algebras as objects,
when an algorithm needs one beyond the Borel sets of the line.

## S21 — `mdarray`, continued: positions and displacements, axes and the index notation, reductions along axes (2026-12-06)

**Placement.** The same domain (`<lever/mdarray.hpp>`, N2, substrate, `core` only; double rule: 0
violation). New headers: `position.hpp` (positions, displacements, the Euclidean division of machine
integers), `axes.hpp` (axes), `indexed.hpp` (the index notation and the reductions along axes);
internal `detail/typelist.hpp` (lists of types for the algebra of axes) and `detail/indexed_fwd.hpp`
(what arrays and views declare of the notation to offer `m[i, j]`, without an include cycle).

**Positions and displacements** (D1 to D28 of the old design, kept unless said below). The affine
model of `std::chrono`: `lever::mdposition<N, IndexType = std::size_t>`, a point of ℕᴺ ⊂ ℤᴺ;
`lever::mddisplacement<N, DiffType = std::ptrdiff_t>`, a vector of the ℤ-module ℤᴺ; position −
position = displacement, position ± displacement = position; `d ± e`, `−d`, and `*`, `/`, `%` by an
integer (truncation towards zero, as `chrono::duration`); everything else is absent (`p + q`, `−p`,
`p + 1`, `++p`, rank mismatches, a displacement taken for a position: refused, tested through the
traits). Exactly N components, of any integer type, explicit in rank 1 (an integer is not a
displacement); from a built-in array of N components; deduction to `std::size_t` and
`std::ptrdiff_t`; implicit conversions between component types only when lossless. `filled(k)`,
`unit(k)`, `p[k]`, `first<K>()`, `last<K>()`, `concat`; `==` and `<=>` lexicographic on the
mathematical values (never the trap −1 < 0u), `all_less` and `all_less_equal` componentwise;
`norm1`, `norm_inf`, `norm2_squared`; `div_euclid`, `rem_euclid` componentwise. Index sets:
`extents::contains(p)`, `contains(p, d)` (p + d ∈ E without forming p + d); `wrap(p, d, E)`,
`wrap(p, E)` (periodic boundary, the torus), `clamp(p, d, E)`, `clamp(p, E)` (replicated boundary);
`m[p]`, `v[p]` and `contains(p)` on arrays and views.

Contracts (charter §4.4): every result that may not be representable has a narrow contract through
`LEVER_PRE` (a component of a position nonnegative and representable, every sum, difference,
product and quotient representable, a divisor nonzero, an extent nonzero for `wrap` and `clamp`),
never `noexcept`; the checks are written without `__builtin_*_overflow` (MSVC has none) and tested
at the limits of `std::ptrdiff_t` (−2⁶³ from a product of magnitude max + 1, from a difference of
positions). Changed from the old code: `div_euclid` and `rem_euclid` of machine integers accept any
k ≠ 0, with 0 ≤ r < |k|, the definition of `lever::integer`'s (S6; the old ones required k > 0);
no `std::array`, `std::span`, `std::format`, `std::hash`, `<<`, tuple protocol, `to_array()` or
`get<K>` (their headers do not fit the probe, and `std::tuple_size` cannot be specialized without
`<utility>`): to add with a binding header if needed.

**Axes.** `lever::mdaxis<Id>`: no value, an identity (its type), neither copied nor moved.
`lever::axis()` and `auto [i, j, k] = lever::axis<3>();` (1 to 6 axes, an aggregate unpacked by a
structured binding, without `<tuple>`) create distinct axes at each call (a lambda as the default
template argument); `lever::axes::i` … `s`, predefined, for `using namespace lever::axes;` in a
function. Labels (`axis<"mu">()`) are not transplanted (they need `std::string_view`; the type of a
predefined axis names it in messages).

**The index notation** (V2 to V4, V8, V9, L1 to L14 of the old design). `m[i, j]`, `m[1, j]` (a
section; an integer out of its dimension violates a narrow contract) on arrays and views: an
expression of its statement. The left-hand side decides: an axis present on the left is never
summed; an axis absent on the left is summed over the smallest subexpression that holds all its
occurrences (`n2[p] = g[p, i, j] * v[p, i] * v[p, j]`: Σⱼ (Σᵢ g v_i) v_j). Broadcasting
(`c[i, j] = a[i] + b[j]`, `y[i] = 0.0`), the diagonal (`A[i, i] = 1.0`, `d[i] = A[i, i]`), compound
assignments as the expanded form (`y[i, j] *= w[i]`), axes as values (positions of type
`std::ptrdiff_t`: `h[i, j] = 1.0 / (i + j + 1)`; `−i` allowed, `+i` reserved), `lever::kronecker(i,
j)` (`int`, or `kronecker<T>`), `lever::vectorize(f)` on indexed operands (its arguments are scopes
for guard 2), scalars (`double s = x[i] * x[i]`, `double t = A[i, i]`). Reductions along axes:
`lever::sum(j)(…)`, `sum(i, j)(…)`, `prod`, `min`, `max`, with the meaning of S19's reductions (sum
0 and product 1 when empty; min and max: a narrow contract, at least one term; a NaN wins); a
reduction whose body has no other axis is computed at once and gives a value (`auto d =
lever::sum(i)(x[i] * y[i]);`, `soft[i] = f(x[i]) / lever::sum(j)(f(x[j]))`), otherwise it is an
expression of its statement.

The two worlds (V8) stay apart: a whole array or a whole-array expression does not mix with the
index notation (`v * x[i]` is refused: index it).

**Rules, refused at compile time** (charter §4.4, level 1: "impossible by construction: index-free
notation, Einstein notation, indices drawn from the array"; level 2 for lengths). Each refusal is the
absence of the operation — a deleted overload whose template parameter names the rule, so the traits
say it (`requires { r[i] = a[i, j]; }` is false) and the message names it (GCC prints the
parameter; Clang shows it in the note on the deleted declaration; MSVC is only required to name the
deleted function): (1) an axis absent on the left appears at least twice on the right
(`an_axis_absent_on_the_left_appears_once_on_the_right_write_it_on_the_left_or_reduce_it`): a
forgotten axis is never summed silently; (2) a summed axis does not have two occurrences in one
argument of a function and others elsewhere (ambiguous scope); (3) an axis bound by a reduction
appears neither on the left nor outside it; every axis labels a dimension of some array (its
length); static extents labelled by one axis agree (`a[i, j] = a[j, i]` on a 2 × 3 array). Dynamic
extents labelled by one axis that differ throw `lever::shape_mismatch` (charter §4.4 case 3, as S19's
shapes; the old design made it a precondition), checked once per statement. As in S19, a value is
written only into elements it converts to without narrowing: `A[i, i] = 1.0` for doubles, not `= 1`
(the open question of S19 applies here too). Declared limit (as the old V9): the reuse of the axis of
an entirely bound reduction elsewhere in the statement is not detected (`y[i] = sum(i)(x[i]) * x[i]`
compiles: the reduction is a value by then).

**Lazy expressions: S19's rule.** An index expression borrows the arrays and views it reads (a
temporary array, `f()[i, j]`, is moved into it) and is computed where it is written: by the
assignment to a target, by the conversion to a scalar, or by a reduction. A named expression is
refused as an operand, a right-hand side, a function argument, a reduction body and in a conversion
to a scalar; a named target (`auto t = c[i, k]; t = …;`) is refused too
(`a_named_target_is_refused_write_m_i_j_equals_the_expression`).

**Order of sums** (charter §2.3, R2 by construction). An implicit sum, `lever::sum(j)` and
`lever::prod(j)` take their terms in row-major order of their axes (in the order of first
appearance, or as written) and combine them by the pairwise tree of S19 (blocks of at most 128
terms, a tree that depends on the number of terms only): `double d = x[i] * y[i]` gives the bits of
`lever::sum(x * y)` (tested on 1 000 terms that are not dyadic). `pairwise_leaf`, the leaf of the
tree, is now a function of its own (inline, no call out of line): the same operations in the same
order.

**Aliasing** (charter §2.1: excluded or detected). Once per statement, each leaf of the right-hand
side is compared with the target: the same first element and the same step along every axis of the
statement (`x[i, j] = x[i, j] * 2 + 1`, compound assignments) is read at the element written,
computed in place; otherwise, if the element ranges overlap (`m[i, j] = m[j, i]`,
`m[i, k] = m[i, j] * b[j, k]`, a shifted view of the same storage), the statement computes into a
temporary, then writes. During constant evaluation, any other storage counts as overlapping (S19).

**Evaluation.** One loop nest per statement: the axes of the left in row-major order, the innermost
along the contiguous dimension of the target (its first axis in `layout_left`, its last otherwise);
each sum computed at its focus by the pairwise tree, each leaf reading `p[o + Σ positions · steps]`.
Three choices, measured (Apple Clang 21, `-O2`, i7-9750H): (a) a statement whose sums all have at
most 128 terms (the product of the lengths of its summed axes) is evaluated without any call: a
functor that reaches the out-of-line half of the pairwise sum escapes, and every position written
through it would live in memory, the operands' steps reloaded at every term (sums of 3 terms: 4.5
times slower); (b) static extents fix the length of the sums and of the innermost loop at compile
time (3 × 3 tensors unrolled); (c) the independence hint of S19 only on statements without sums
(with a sum per element, Clang would vectorize across elements by gathers). Integer operands of a
floating-point operation are converted explicitly in the operations of both worlds (the same value
as the usual arithmetic conversion, without a `-Wconversion` warning on `0.5 * i` in every
instantiation).

**Pit of success** (charter §4.5), `tools/mdarray/index_notation.cpp`, Apple Clang 21, `-O2`,
i7-9750H, nanoseconds per term (best of five, three runs; the machine was shared, ±15 %). *Length*:
`c[i, k] = a[i, j] * b[j, k];` against three nested loops, an accumulator and two index expressions.
*Speed*:

| Statement | size | lever | hand-written loop | ratio |
|---|---|---|---|---|
| matrix product `c[i, k] = a[i, j] * b[j, k]` | 64³ | 0.54–0.59 | 0.75–0.84 (i, k, j) | 0.71–0.72 |
| | 192³ | 0.79–0.92 | 0.90–1.13 (i, k, j) | 0.82–1.00 |
| | 512³ | 1.42–1.48 | 1.39–1.49 (i, k, j) | 1.00–1.02 |
| | 64³ to 512³ | | 0.26–0.36 (i, j, k: rows of b) | 1.7–5.2 |
| matrix × vector `y[i] = a[i, j] * x[j]` | 1000 × 10³ | 0.50–0.72 | 0.96–1.25 | 0.52–0.60 |
| | 1000 × 10⁵ | 0.92–1.00 | 1.16–1.36 | 0.69–0.80 |
| dot product `double s = x[i] * y[i]` | 10³ | 0.50–0.59 | 1.02–1.19 | 0.48–0.49 |
| | 10⁵ | 0.61–0.76 | 0.98–1.22 | 0.62 |
| axpy `y[i] = alpha * x[i] + y[i]` | 10³ | 0.36–0.42 | 0.25–0.30 | 1.41–1.43 |
| | 10⁵ | 0.37–0.45 | 0.35–0.43 | 1.04–1.06 |
| field `n2[p] = g[p, i, j] * v[p, i] * v[p, j]`, static 3 | 10⁵ points | 6.3–6.6 per point | 5.3–5.8 | 1.13–1.24 |
| the same, dynamic extents | 10⁵ points | 34.3 per point | 4.5–5.5 | 6.3–7.6 |

What the figures say: a statement with sums runs at the speed of the loop that writes its formula (a
sum per element, in order), faster where the 8 accumulators of the pairwise sum overlap the latency
of the additions (matrix × vector, dot product); the hand-written loop that reorders the matrix
product into rows of b (each element accumulated along j in the same order, vectorized across k) is
1.7 to 5.2 times faster: the old repository's lanes (8 consecutive elements of the innermost axis at
once) and cache blocking reached 0.2 times the naive loop, not transplanted yet. Small sums of
dynamic length (a field of 3 × 3 tensors with dynamic extents) cost 6 to 8 times the hand-written
loop, where the old fixed-step plans reached 2: also not transplanted yet. axpy at 10³ pays the
statement's fixed cost (lengths, aliasing check: about 100 ns). The results agree with the
hand-written loop to the last bits where the order is the same (relative differences ≤ 4 · 10⁻¹⁴
where it is not). *Error message*: guard (1), `r[i] = a[i, j];`, gives with Apple Clang 21
`overload resolution selected deleted operator '='`, then the note `candidate function [with R = …,
an_axis_absent_on_the_left_appears_once_on_the_right_write_it_on_the_left_or_reduce_it = void] has
been explicitly deleted` (tested by the compile-fail test `mdarray.axis_summed_once_refused`).

**Compile time** (GCC 14, `ci/project/compile_budget.yml`, pinned container): the probe of
`<lever/mdarray.hpp>` costs 375.9 M instructions (library cost 356.6 M), against 250.5 M before
(+125 M: the class templates of the notation, the algebra of axes, positions): 20 % of the N2 budget
(1.9 G), which is kept. `<compare>` (for `<=>`) is the only standard header added.

**Verification** (charter §2.2). `tests/mdarray/position.cpp` (the affine model through the traits,
every operation at compile time, the limits of `std::ptrdiff_t`, the Euclidean division against
a = q · k + r for both signs of k, `contains`, `wrap`, `clamp`), `indexed.cpp` (every example of the
old design's table of sums against the hand-written loop, on dyadic doubles — exact whatever the
order and the contraction — and on `lever::rational`; broadcasting, the diagonal, sections, compound
assignments, axes as values, δ, functions, reductions along axes, the order of sums bit for bit
against `lever::sum`, aliasing in place and through a temporary, temporaries, views, `layout_left`
targets, dynamic lengths that differ, static extents, constant evaluation), `indexed_rules.cpp`
(every rule through the traits: the guards, lengths, the two worlds, named expressions and targets,
narrowing, arithmetic on axes, the identity of axes in a function, a template and constant
evaluation) and the compile-fail test `mdarray.axis_summed_once_refused`. They pass with Apple Clang
21 (local build with `-DLEVER_WERROR=ON -DLEVER_CHECK_HEADERS=ON`, all tests, the headers on their
own) and GCC 16 (`-O1`, AddressSanitizer and UBSan, `_GLIBCXX_ASSERTIONS`, contracts enforced,
`-Werror`, the headers on their own). MSVC is checked by the CI only.

**Changed from the old code** (`wsl::mdarray`, tag v0.6.0): besides the points above, the
evaluation is written anew, smaller (the old `indexed.hpp` had an environment path and a
fixed-step plan path, about 2 300 lines; here one path, about 1 100 lines): positions in registers
and steps per leaf, as the old plans, without their lanes, cache blocking and copies; the modes
(fast, reproducible) and exact sums `sum(j, wsl::exact)` are not transplanted (S19: the
reproducible mode was removed by the old decision 51); `count`, `all`, `any`, `argmin`, `argmax`
along axes wait for comparisons.

**Remaining**: comparisons and masks in both worlds (`a[i] < b[i]`, a sum of booleans refused,
Iverson brackets `(a[i] < b[i]) * x[i]`, `where(c, x, y)`, `all`, `any`, `count`, `argmin`,
`argmax`, elementwise `min` and `max`, `max(x, 0)`; for whole arrays, a notation that keeps `==`
regular, S19); indexing a whole-array expression (`(a + b)[i]`); lanes and cache blocking of the
matrix product, fixed-step plans for small sums of dynamic length (the gaps measured above);
labelled axes (`axis<"mu">()`); the multiple axis (`r[I] = a[I, j]`, deferred by the old L11); the
tuple protocol, `std::format`, `std::hash` and `<<` of positions (a binding header); views of
sections, slices, `roll`, `shift` (with the remaining items of S19: `at()`, `submdspan`, exact sums
through `fpa`, the execution layer, `std::mdspan` interoperability, the functions of `<cmath>`
elementwise).

**Open, for the user**: the identity of axes rests on a lambda in a default template argument, distinct
at each call with Apple Clang 21 and GCC 16 (tested); MSVC is checked by the CI only — should it
conflate two calls, the test fails to compile, never a silent sum; narrowing in index statements
(`A[i, i] = 1` refused for an array of doubles, the rule of S19); the reuse of the axis of an
entirely bound reduction, not detected (the old V9).

## S22 — `mdarray`, continued: comparisons and masks in both worlds, indexing a whole-array expression (2026-12-06)

**Placement.** The same domain (`<lever/mdarray.hpp>`, N2, substrate, `core` only; double rule: 0
violation). New header `mask.hpp` (`equal`, `not_equal`, `where`, the elementwise `min` and `max`, the
whole-array `all`, `any`, `count`, `argmin`, `argmax`); the comparison and connective operators join
those of `expression.hpp` (whole arrays) and `indexed.hpp` (the index notation), the reducers along
axes join `indexed.hpp`, the refusal of sums of truth values `reduce.hpp` and the rules of a
statement.

**The spelling: `<` gives a mask, `==` stays the equality of two arrays.** S19 made `==` of two arrays
a `bool` (charter §4.2: a regular type), so elementwise comparison needs its own spelling. The old
design (I10, I13) made all six operators masks, as `std::valarray`, with `equal(a, b)` for the
`bool`; only `==` and `!=` change:

- Whole arrays: `a < b`, `a <= b`, `a > b`, `a >= b` give a mask, an expression of `bool`
  (`lever::mdarray m = a < b;` is a `mdarray<bool, …>`), as {f < g} in measure theory is the set of
  the points where f < g; `a == b` and `a != b` are one `bool`, the equality of the arrays; the
  elementwise ones are named `lever::equal(a, b)` and `lever::not_equal(a, b)` (the names of NumPy's
  elementwise functions; the old `equal` was the `bool`). Precedents: xtensor (`==` a `bool`,
  `xt::equal` elementwise, `<` elementwise), Eigen (`==` of matrices a `bool`, `cwiseEqual` a mask).
- The index notation: every comparison, `==` included, is the family of truth values at each
  position: `m[i] = x[i] == y[i]` is (xᵢ = yᵢ)ᵢ, never the equality of two arrays (an index
  expression is not a regular type, it belongs to its statement).

Set aside: named functions only (`lever::less(a, b)`: heavier for the common case,
`where(a < 0, 0.0, a)`); comparisons in the index notation only (the whole-array world would lose
`where(a > 0, a, 0.0)`); a wrapper (`lever::elementwise(a) == b`, Eigen's `.array()`): a second
spelling of every comparison; `==` as a mask (not regular, S19); Julia's dotted operators (`.==`: not
C++). The asymmetry (`<` a mask, `==` a `bool`) is the cost; a misuse never passes silently: a mask
is not one truth value (`if (a < b)`, `bool t = a < b` refused), and `a == b` is never accepted where a
mask is expected (`where(a == b, x, y)` refused with a message; `count(a == b)` has no overload).

**A truth value is not a number** (rules, refused at compile time; a deleted overload whose template
parameter names the rule, as in S19 and S21):

- the connectives `&&`, `||`, `!` (elementwise, both operands always evaluated, as `std::valarray`),
  `where`'s condition, `all`, `any` and `count` take truth values (`bool`): `all(a)` of doubles and
  `!a` are refused (compare first, `all(a != 0)`); a truth value compares only with a truth value
  (`m < 1`, `x[i] < true` refused); a mask is not written into numbers (`x[i] = x[i] < 1.0`: the
  narrowing rule of S19);
- a sum or a product of truth values is refused in both worlds (`lever::sum(a > 0)`,
  `lever::sum(i)(x[i] < 0.0)`, and the implicit sums of the index notation: a sixth rule of the
  statement, `a_sum_of_truth_values_is_refused_use_lever_count_all_or_any`, so `bool t = x[i] <
  y[i];` and `if (x[i] < y[i])` are refused: "for all i" or "for some i" is not said);
- in a numeric operation a truth value is an Iverson bracket: `(x > 0) * x`, `double s = (x[i] > 0)
  * x[i]` (Σ of the positive terms), `band[i, j] = (i - j <= 1 && j - i <= 1) * a[i, j]`, for
  machine numbers, which take a `bool` as 0 or 1; `lever::rational` does not mix with `bool`, so its
  arrays use `where`.

**Values** (charter §2.3 and §4.4):

- Integers are compared on their mathematical values, never the trap −1 < 0u (the comparisons of
  `std::cmp_less` and `std::cmp_equal`, written without `<utility>`): `ints < 0u` holds at −1.
- `where(c, x, y)`, `min(a, b)`, `max(a, b)` give the common type of their values, refused when it
  would lose values (integers of different signedness in an unsigned type: `min(ints, 0u)`) or mix a
  truth value with a number: `max(x, 0.0)`, `min(a, b)`, `max(x[i], 0.0)`, `min(a[i], b[j])`.
- NaN (IEEE 754, charter §4.4 case 2): a comparison with a NaN is false except `≠`
  (`not_equal(v, v)` finds the NaNs); `min` and `max` elementwise let a NaN win (the first operand's
  first), as S19's reductions do; `argmin` and `argmax` give the position of the first NaN, so
  `a[argmin(a)]` is `min(a)`, NaN included (NumPy's rule, kept from the old design).
- Ties (R2): `argmin(a)` and `argmax(a)` give the first position in row-major order, whatever the
  layout (a `layout_left` array whose storage meets the tie at (1, 0) first gives (0, 1)), as a
  `lever::mdposition` of the extents' index type; `min` and `max` of equal values give the first
  (`min(+0, −0)` is +0, `argmin({+0, −0})` is 0). Narrow contract: at least one element (`LEVER_PRE`,
  tested to terminate under `enforce`).
- Empty sets: `all` holds, `any` does not, `count` is 0 (`count` of a whole array is
  `make_signed_t<index_type>`, as in the old design, after `std::ranges::count`; along axes a
  `std::ptrdiff_t`, the type of positions).

**The index notation.** The comparisons and connectives at each position (above);
`lever::where(c, x, y)` with axes compared (`L[i, j] = where(i >= j, a[i, j], 0.0)`, the lower
triangle; `where(i == j, 1.0, 0.0)` is δ); the reducers `lever::all(i, …)(…)`, `any`, `count` (one or
more axes, as `sum`), `argmin(j)(…)` and `argmax(j)(…)` along one axis, a `std::ptrdiff_t` (as in the
old design; along several axes, nest them, or a position type later); entirely bound, they are values
at once (`auto n = lever::count(i)(x[i] == y[i]);`), otherwise expressions of their statement
(`r[i] = lever::argmax(j)(a[i, j])`, `above[i] = lever::count(j)(a[i, j] > a[i, i])`). `max(i, j)`
of two axes remains the reduction along them (S21); the larger of two positions is
`where(i < j, j, i)`.

**Indexing a whole-array expression** (S21's next item). An unnamed whole-array expression takes axes
and integers as an array does: `(a + b)[i, j]`, `(a - b)[i] * (a - b)[i]`, `(a * 2)[1, j]` (narrow
contract: every integer lies in its dimension, tested to terminate), `(a < b)[i]`. It is a leaf of
the index notation that owns the expression (S19's rule: the expression borrows its arrays for the
statement) and reads it at the positions of the statement. A named expression is refused (`e[i]`).
Aliasing (charter §2.1): the expression's arrays are compared with the target as address ranges; any
overlap computes the statement into a temporary first (`x[i, j] = (x + 0.0)[j, i]`, a transpose, is
right), even where the expression reads the target at the element written: exact, not the fastest;
finer detection waits for a measured need.

**Pit of success** (charter §4.5). *Length*: `c = lever::where(a > 0, a, 0.0);` and `auto n =
lever::count(a > 0);` against a loop with a branch and an accumulator. *Speed*: the operations are
elementwise nodes of S19 (one fused loop) and reducers of S21 (`all` and `any` stop at the first
decisive term). *Error messages*: GCC prints the template parameter of the deleted overload (the
rule); Clang prints it for function templates (`[with … a_sum_of_truth_values_is_refused_… = void]`),
not for a conversion function template: `if (a < b)` shows the declaration line, which carries the
rule in a comment, and `bool t = x[i] < y[i]` shows only `'operator bool<bool, void>' has been
explicitly marked deleted`, so the compile-fail test of the sixth rule uses an assignment
(`below[j] = x[i] < a[i, j]`), whose note names it.

**Changed from the old code** (`wsl::mdarray`, tag v0.6.0): `==` and `!=` of whole arrays are not
masks (S19); `equal` is the elementwise one (the old one was the `bool`); `all`, `any`, `count`, the
connectives and `where`'s condition take `bool` only (the old ones converted any value); a truth value
compared with a number, integers of different signedness without a lossless common type, a single
`bool` as `where`'s condition are refused; `%` and the functions of `<cmath>` elementwise are not part
of this step; `(a + b)[i]` is new.

**Compile time** (GCC 14, `ci/project/compile_budget.yml`, pinned container): the probe of
`<lever/mdarray.hpp>` costs 402.9 M instructions (library cost 383.6 M), against 375.9 M before
(+27.0 M: the comparison functors and operators, `mask.hpp`, the reducers and the expression leaf),
21 % of the N2 budget (1.9 G), which is kept. No standard header is added.

**Verification** (charter §2.2, ranks 2 and 3: the hand-written loop, exact values).
`tests/mdarray/mask.cpp` (every comparison, connective, `where`, `min`, `max` against the loop on
doubles and `lever::rational`; `==` a `bool`; integers at the limits of their types; `all`, `any`,
`count`, empty arrays; `argmin`, `argmax` in both layouts, of views and expressions, their index type;
NaN and signed zeros; shapes; aliasing; constant evaluation), `mask_indexed.cpp` (the same at each
position, Iverson brackets, axes compared, reducers along axes per row and entirely bound, ties and
NaN, empty lengths, rationals, constant evaluation), `mask_rules.cpp` (every rule through the traits,
in both worlds), `expression_indexed.cpp` (`(a + b)[i, j]` against the loop, sections, sums, masks,
rank, static and dynamic lengths, aliasing, named expressions, constant evaluation),
`argmin_enforce.cpp`, `expression_index_enforce.cpp` and the compile-fail tests
`mdarray.truth_sum_refused` and `mdarray.mask_truth_value_refused`. They pass with Apple Clang 21
(local build with `-DLEVER_WERROR=ON -DLEVER_CHECK_HEADERS=ON`, all tests, the headers on their own)
and GCC 16 (`-O1`, AddressSanitizer and UBSan, `_GLIBCXX_ASSERTIONS`, contracts enforced, `-Werror`,
the headers on their own). MSVC is checked by the CI only. Found on the way: Apple Clang 21 crashes
(segmentation fault) on an assignment, inside a requires-expression, whose right-hand side calls a
deleted function with a deduced return type (`auto f(…) = delete`); the deleted functions of
`mask.hpp` return `void`.

**Remaining**: slices, `roll`, `shift` (the old design's provisional names, `u.slice(a, b)`,
`roll(u, k)`, `shift(u, k, clamp)` or `shift(u, k, fill(0))`, were never implemented: a design
question, one at a time); masks of undecided comparisons (`lever::tribool` elements from `certified`
and `real`, which N2 cannot name: a binding header); Iverson brackets for number types that do not
take a `bool`; `argmin` and `argmax` along several axes (a position); the larger of two axes'
positions without `where`; finer aliasing for indexed expressions; and S21's list (lanes and cache
blocking, fixed-step plans, labelled axes, the multiple axis, the binding header of positions, views of
sections, `at()`, `submdspan`, exact sums, the execution layer, `std::mdspan` interoperability, the
functions of `<cmath>` elementwise).

**Open, for the user**: the spelling (`<` a mask, `==` a `bool`, `lever::equal` elementwise), the
alternatives above; `count` of a whole array as `make_signed_t<index_type>` against `std::ptrdiff_t`
along axes.

**Optimized builds** (found by the CI's Release and FMA jobs, not by the debug builds). A loop that
writes a mask gets no forced-vectorization hint: Clang reports `vectorize(assume_safety)` it cannot
apply (comparisons of integers on their values branch) at the user's call site, where no pragma
reaches, so the hint is kept for numeric results only. GCC 16 at `-O2 -march=x86-64-v3` reports the
dead 8-accumulator version of a pairwise leaf as reading out of bounds when it knows an operand's
storage (6 terms) but not the length that guards the loop: `-Warray-bounds` is silenced around
`pairwise_leaf`, where the false positive arises (GCC honours the pragma along the inlining chain;
without it, the user's `-Werror` build fails).

## S23 — `probability`: the laws as objects and the variables drawn from them, transplanted (2026-12-06)

**Placement** (charter §5.1–§5.2). The domain `probability` (`<lever/probability.hpp>`, N3
Realizations, M6 Randomness, `DEPENDS random`), the other domain of M6 that S16 announced. It realizes
the laws of probability on the number types (double, and an exact ordered field such as
`lever::rational`): N3, like `random`, `special` and `real`. It includes `random` (same stratum:
declared), `special` and `measure_theory` (M4), `sets` (M0) and the substrate (`bigint` for the lazy
reals and the exact moments, `fpa`, `generators`). N3 may include the N4 `measure_theory` (the double
rule forbids N1, N4 and N5 to include N3, not the reverse). It names no concrete number type of N3:
`lever::rational` is only a template argument of the user's (the laws over an exact field are generic
over `exact_real<P>`, a `field` with a total order), so the relay does not pull `rational` (S7: 1.48 G
instructions). The double rule holds (`ci/project/double_rule.py`: 0 violation, 19 domains).

**What a law is** (charter §4.7, admission: the notion of S20's measures, the algorithms of the
draws). A law of probability on the line is a probability measure: masses, a density with respect to
a reference measure (`pmf`: counting; `pdf`: Lebesgue), the distribution function F(x) = P(]−∞, x]),
the survival function, quantiles, moments; no value. A law type names `real_type` (the number type of
its parameters, probabilities and moments), `value_type` (an integer type for a law on ℤ, its real
type for a law on ℝ), `exact_draw`, and `support()`, the smallest closed interval of probability 1
(`sets::interval`). Concepts `probability_law`, `discrete_law`, `continuous_law`, `exact_law`
(`<lever/probability/law.hpp>`). Parameters by designated initializers, as in the old code
(`laws::binomial({.trials = 20, .p = 0.3})`), with a deduction guide to the law over double.

- *The measure view.* Over an exact field, a law **is** a measure of `measure_theory`: `L(I)` returns
  the exact probability of an interval as `extended_nonnegative<P>` (`mass_type = P`), so that it
  satisfies `measure_theory::measure`, has total mass 1, passes `check_measure` (tested on the four
  laws on ℤ, the uniform law and a mixture), and every construction of S20 applies: `½·B + ½·G` is the
  mixture, `pushforward(U, affine_map(2, 1))` the law of 2U + 1 (tested equal to the uniform law on
  the image), and the uniform law equals `(1/(b − a)) · restriction(lebesgue, [a, b])` on 2 000
  intervals. The constructions are found by argument-dependent lookup (`using measure_theory::
  operator*`… in `laws`). Over double, a law is **not** a measure of measure_theory: a double is no
  ring (S20), and a mass P([a, b]) = F(b) − F(a) formed in floating point would lose its bound by
  cancellation. Its masses are reached through `cdf` and `ccdf`, each with its published bound; no
  `L(I)` is offered. Set aside: approximate masses `L(I)` with a bound of their own (the bound of a
  difference depends on its cancellation; it needs an algorithm per law, with the approximate
  measures).
- *Laws are not drawn* (the old decision 72): the algorithm of a law is private, reached by the
  variables only (`detail::law_access`); `requires { law.sample(g); }` is false.

**Random variables** (`<lever/probability/variable.hpp>`). A variable is a measurable map X : Ω → E:
`X(ω)` its value at an outcome, `X(g)` its value at a new outcome of g. Revised from the old decisions
72 and 77, which numbered the variables by a global atomic counter in the order of creation: a global
state (charter §4.8), and a numbering that depends on the scheduling when variables are created by
several threads (R1). Here:

- `lever::probability::space` is Ω, a product of independent factors: `variable X(omega, law)` adds a
  factor; the space numbers its variables in the order of their creation. No global state; the
  identities depend on the program's order only. A space is neither copied nor moved (two copies would
  number distinct variables alike). The old decision 77 had set aside an explicit Ω as "one object
  more for a rare case"; with the global counter gone, it is the faithful notation ("let X, Y be
  random variables on (Ω, F, P)") and costs one line.
- `outcome(omega, g)` reads two words of g, its key; the variable of identity i takes its value from
  the substream i of `philox4x64` keyed by the outcome (substreams distinct by construction, S16;
  the old outcomes hashed the key and the identity into a SplitMix64 seed: collisions improbable, not
  impossible). The value of X at ω is a function of (key, i) alone: every occurrence of X in an
  expression has one value, whatever the order of evaluation or the other variables, so the old
  machinery that drew each base variable once per evaluation (tuples of optional values) is not
  needed: an occurrence is drawn again from the same stream and gives the same value. Monte Carlo is
  R2 by construction: `X(g.substream(i))` depends on (seed, i) only.
- Expressions `X + Y`, `X − Y`, `X · Y`, `−X`, with constants (`2 * X + 1`, `0.5 * X`), on variables
  of one space and one value type; `/` for floating-point values only (ℤ is not closed under
  division). Integer operations have narrow contracts (no overflow); floating-point products are
  unfused, so that an expression of exactly drawn variables has the same bits everywhere (R3).
- Contracts: a variable is evaluated at an outcome of its own space, the operands of an expression
  belong to one space (the address of the space is compared, never dereferenced, and never enters a
  value).

**Exact and approximate: the guarantee in the type** (charter §2.1; the old decision 57; S13, S15,
S16). The old operations took tags (`N.mean(wsl::exact)`, refused by a constraint when no exact
version existed). Here, as S15 for the special functions and S16 for the draws, the guarantee is
carried by the type and published in each header:

- over an exact field P, every function is exact, its result in P (`binomial<rational>.pmf(3)` is
  15360/59049; `cdf`, `quantile` decided exactly);
- over double, each function is correctly rounded or approximate within a published forward bound,
  each header saying which: the moments that are rational functions of the parameters are computed
  exactly (`detail::exact_value`, ± n/d · 2^e over `bigint::natural`) and rounded once, hence correctly
  rounded (the old code computed them in double-double by default, exactly only under the tag); the
  quantiles of the laws on ℤ are decided exactly or on double-double values; masses, densities,
  distribution and survival functions and the quantiles of the laws on ℝ are within 0.51 ulp, the
  logarithms (`log_pmf`, `log_pdf`) and entropies within 1 ulp: the bounds the old tests measured
  against mpmath, stated only where the reference vectors cover them;
- draws: `L::exact_draw` says whether a variable of law L is drawn exactly (its value the correct
  rounding of a value drawn exactly from L, given uniform independent words); otherwise the header
  names the algorithm (BTRS, PTRS, inversion in floating point). An approximate draw is R1 (same bits
  for the same build); elsewhere a rejection decided on a rounded value may differ (the old decision
  51). The old default draw was the fast approximate one (`X(g)`, ziggurat for the normal law) and the
  exact one took a tag; here the exponential and normal laws are drawn exactly, with no fast variant
  yet: the shortest writing is the safe one (charter §4.5); a ziggurat variant would be another map
  Ω → ℝ, whose law is not the rounded normal law, and needs a name of its own (open, below).

**Laws transplanted** (`<lever/probability/laws/…>`), in the order asked: `discrete_uniform`,
`bernoulli`, `binomial`, `geometric`, `poisson`, `uniform`, `exponential`, `normal` (CR: correctly
rounded; 0.51 and 1: forward bounds in ulps of the exact value).

| Law | over double | over an exact field | draw over double | draw over P |
|---|---|---|---|---|
| `discrete_uniform` {a…b} | mean, variance CR; pmf, cdf, ccdf 0.51; log_pmf, entropy 1; quantile, median exact | all exact; a measure | exact (`uniform_int`) | exact |
| `bernoulli` on {0, 1} | mean, pmf, cdf, ccdf, variance, log_pmf CR; entropy 1; quantile exact | all exact; a measure | exact (`bernoulli_trial`) | exact (inversion) |
| `binomial` | mean, variance, excess kurtosis CR; mode exact; skewness, pmf 0.51; log_pmf 1; cdf, ccdf the bound of `ibeta` (0.51, n ≤ 2^20); quantile on double-double | all exact; a measure | approximate: inversion (np′ < 10), BTRS | exact (inversion) |
| `geometric` (failures) | mean, variance, excess kurtosis CR; pmf, cdf, ccdf 0.51; log_pmf, entropy 1; quantile on double-double | all exact; a measure | approximate: ⌊log U / log(1 − p)⌋ | exact (inversion) |
| `poisson` | mean, variance, mode, excess kurtosis CR; pmf 0.51; log_pmf 1; cdf, ccdf the bound of `gamma_q`, `gamma_p`; quantile on double-double | — (masses not rational) | approximate: inversion (μ < 10), PTRS | — |
| `uniform` [a, b] | mean, variance, kurtosis CR; pdf, cdf, ccdf, quantile, cquantile 0.51; log_pdf, entropy 1 | all exact; a measure, λ(I ∩ [a, b])/(b − a) | approximate: a + U(b − a) rounded | not drawn (real values) |
| `exponential` (rate) | mean, variance CR; pdf, cdf, ccdf, quantile, cquantile, median 0.51; log_pdf, entropy 1 | — | exact (von Neumann, lazy) | — |
| `normal` (mean, stddev) | mean, variance CR; pdf, cdf, ccdf, quantile, cquantile 0.51; log_pdf, entropy 1 | — | exact (half-normal by rejection, lazy) | — |

On the 4 182 reference vectors every result is in fact the correct rounding (Apple Clang 21, Debug
and `-O2`; GCC 16, below), as the old measurements found; the published bounds stay those the old
code measured, which the vectors check.

**The machinery S16 left to this domain** (`detail/lazy.hpp`, `detail/discrete.hpp`): lazy uniform
reals (the first word inline, the rest as a `bigint::natural`), von Neumann's exact exponential, the
exact half-normal (an exponential rejection decided by exact interval arithmetic on the words drawn,
with its double fast path), the correct rounding of μ + σV/Q (a fast path in double-double, decided
only when the exact path would decide with the same words, so the results and the words read do not
depend on the path), and the exact inversion of an exact distribution function on a lazy uniform real
(U < a/b decided on the words, refined otherwise: the exact draws of every law over an exact field).
Measured (Apple Clang 21, `-O2`, i7-9750H): a normal draw 220 ns and 12.3 words, an exponential draw
100 ns and 4.3 words; binomial (BTRS) 69 ns, Poisson (PTRS) 52 ns, geometric 28 ns, uniform 19 ns,
discrete uniform 6 ns. Not transplanted: the ziggurat tables (they serve only the fast approximate
normal and exponential draws, not offered) and Walker's alias method (categorical laws, not in this
step).

**Reproducibility** (R1–R5). Exact draws are written on integers, bit patterns and unfused operations
in protected regions: the same values and the same words read on every platform, compiler and option
set, and in constant evaluation (fingerprints in `tests/probability/variables.cpp`, checked at run
time and by `static_assert`). Approximate draws: R1. Functions over double: R1, and R3 up to their
bounds (contraction is allowed where the bounds survive it, as in S15). R2: variables indexed by their
identity in counter-based streams. R4: the fingerprints change only with a recorded change.

**Changed from the old code** (`wsl::probability`, tag v0.6.0):

- Errors: invalid parameters and probabilities outside [0, 1] are narrow contracts (`LEVER_PRE`, never
  `noexcept`) instead of `std::domain_error` (as S16 and S20; no `<stdexcept>`); each kind tested to
  terminate under `enforce` (`probability.precondition.*`).
- `bernoulli` takes its values in {0, 1} ⊂ ℤ (the mathematical definition; so a law on ℤ, a measure,
  the binomial law of one trial) instead of `bool`.
- The laws over an exact field draw exactly by inversion on lazy uniform reals instead of reading
  `wsl::real` values; their quantiles accept [0, 1], quantile(0) being the least point of the support.
- The subnormal environment is checked once when a law over double is constructed, before its
  preconditions (under DAZ, `q.p > 0` read a subnormal p as 0 and failed first: found by
  `probability.subnormals_refused.geometric`).
- NaN arguments give NaN (the old `uniform::pdf(NaN)` gave 0, a NaN swallowed).
- Defects found, all present in the old code: `log_pmf` of a discrete uniform law of one point and
  `log_pdf` of a uniform law of width 1 returned −0 instead of +0 (−log 1 written as −entropy());
  the uniform quantiles were clamped below b where a + p(b − a) rounds to b (one ulp off, found by the
  vectors; only the draw keeps its value below b); PTRS converted ⌊k⌋ to a 64-bit integer for any k
  (undefined beyond 2^64, reached for a huge mean): now saturated.
- Not transplanted in this step: see "Remaining".

**Verification** (charter §2.2). Rank 1: `tools/references/probability.py` (mpmath 1.4.1 pinned by
PEP 723, `--check` in the References job) writes `tests/probability/vectors.hpp` (407 KB, 4 182 cases,
48 tables): each case holds the parameters, the argument, the correct rounding and the range of
doubles the published guarantee accepts (0 and 0 for a correctly rounded or exact function); values
evaluated at 192 and 384 bits (both must agree, otherwise the precision doubles), the rational ones
(uniform masses, moments, small binomial and geometric masses) rounded exactly from `Fraction`; the
incomplete gamma and beta functions of `tools/references/special.py`; points chosen with exact
operations only. Checked at run time and on every 23rd case in constant evaluation
(`vectors_discrete.cpp`, `vectors_continuous.cpp`). Rank 3: the laws over `rational` (masses summing
to 1, F the sum of the masses, quantiles inverting F, moments from the masses), the double laws'
correctly rounded functions equal to the rounding of the rational ones, the measure view (above),
symmetries and ends (`discrete.cpp`, `continuous.cpp`); the exact draws on chosen words (a dyadic
binomial law: the words giving k are exactly those of [F(k − 1) 2^64, F(k) 2^64); von Neumann's
exponential in constant evaluation); the variables (one value per outcome, the order, the substreams,
constant evaluation, fingerprints: `variables.cpp`). Rank 4 (the R5 rule of S16): 17 hypotheses in
`probability/statistics.cpp` (every law's draws through variables, the exact draws over rational,
sums of independent normal variables, the independence of two variables at one outcome), declared in
`LEVER_STATISTICAL_TESTS`. §4.1: the domain joins the floating-option refusals
(`probability.floating_refused.*`), the undetectable-options variant (its tests pass under Clang's
undetectable options) and the subnormal refusals (`probability.subnormals_refused.{normal,geometric}`).
They pass with Apple Clang 21 (Debug and Release, `-DLEVER_WERROR=ON -DLEVER_CHECK_HEADERS=ON`, all
224 tests, the undetectable-options variant and the headers on their own) and GCC 16 (`-O1`,
AddressSanitizer and UBSan, `_GLIBCXX_ASSERTIONS`, contracts enforced, `-Werror`, the headers on their
own; and `-O2 -march=x86-64-v3 -ffp-contract=fast -Werror`: the same fingerprints, every vector within
its bound). MSVC is checked by the CI only: `?:` between exact values is written with `if` (C2131
under its debug runtime), and no library local takes a name of the tests (C4459).

**Compile time** (GCC 14, `ci/project/compile_budget.yml`, pinned container): the probe of
`<lever/probability.hpp>` costs 2012.3 M instructions (library cost 1993.1 M), 69 % of the N3 budget
(2.9 G), which is kept: `special`'s 1071.6 M, and the natural numbers of `bigint` (`<vector>`, about
770 M) for the lazy reals and the exact moments, are most of it; `lever::rational` is not included
(the laws over an exact field are generic). The next growth of the domain (gamma, beta, Student) adds
little (their special functions are already paid); a storage of its own for `bigint::natural` (S5)
would save about 770 M if N3 ever calls for it.

**Open, for the user**: (1) the space as an explicit object (`variable X(omega, law)`) instead of the
old implicit global numbering; (2) no fast approximate variant of the exact draws yet (ziggurat):
its name (a separate law, a draw policy of the variable, a tag), if wanted; (3) `bernoulli` on {0, 1}
rather than `bool`; (4) a law over double is not a measure of measure_theory (no `L(I)`), its masses
through `cdf`/`ccdf`; (5) quantile(0) of a law on ℤ is the least point of its support, and
quantile(1) of a geometric or Poisson law over double the largest value of the integer type (the old
conventions).

**Remaining** (precisely): the laws gamma, beta, χ², Student t (their old code needs the gamma
moments and Marsaglia–Tsang's draw, and the incomplete functions of `special`, which exist); float
laws (`law_real` admits double only); `.scale` and exact ratios for the rate (the old `exact_rate`),
the normal law given by its variance (`lazy_root`), `param()`; the continuous laws over an exact field
with real values (exponential, normal over `rational`: functions in `lever::real`, draws as lazy
reals) and the draws of `uniform<rational>`; Poisson over an exact field; the law of an expression
(cumulants, E, Var, Cov by linearity, the closed families: affine images of normal laws, sums of
Poisson, binomial, normal laws), `apply(f, X…)` and functions of variables (exp(X)); mixed value
types in expressions; truncation, mixtures as laws (normalized measures), products of laws (they need
boxes, S20); the fast approximate draws (ziggurat) and Walker's alias method; the remaining 40 laws,
the multivariate and combinatorial laws, stochastic processes; approximate interval masses with
their own bounds.

## S24 — `probability`, continued: the gamma family of laws — gamma, χ², beta, Student, Fisher (2026-12-06)

**Placement** (charter §5.1–§5.2). Five laws join the domain `probability` of S23 (N3, M6), each in
its header under `<lever/probability/laws/…>`, all included by `<lever/probability.hpp>`: `gamma`,
`chi_squared`, `beta`, `student_t` and `fisher_f`. Their means are two headers of the domain's
`detail`: `detail/gamma.hpp` (the exponent of Loader's generalized Poisson mass, Stirling's error
differentiated δ', the beta law's entropy, Marsaglia and Tsang's draw) and `detail/beta.hpp` (the
incomplete beta function at a double-double argument, the inverse giving x and 1 − x, the logarithm of
the prefix x^a (1 − x)^b / B(a, b), and log(s B(s, t)) accurate relatively to s). They call the
incomplete gamma and beta functions of `special` (S18), which the domain already included: no new
dependency, no new standard header. The double rule holds (0 violation, 19 domains).

**The laws, over double only.** Their distribution functions are real numbers (P(a, x), I_x(a, b)): no
law over an exact field yet (as the exponential and normal laws, S23). Parameters by designated
initializers and a deduction guide to the law over double, as in S23:

| Law | parameters | over double | draw |
|---|---|---|---|
| `gamma` | `{.shape = a, .rate = λ}` | mean, variance, mode, excess kurtosis CR; skewness, pdf, cdf, ccdf, quantile, cquantile 0.51; log_pdf, entropy 1 | approximate: Marsaglia–Tsang, Γ(a + 1) U^(1/a) below 1 |
| `chi_squared` | `{.degrees_of_freedom = k}` | gamma(k/2, 1/2) for every function (bit for bit, `as_gamma()`); mean exact, variance, mode, excess kurtosis CR, skewness 0.51 | approximate: the gamma law's |
| `beta` | `{.alpha, .beta}`, read by `a()`, `b()` | mean, variance, mode, excess kurtosis CR; skewness, pdf, cdf, ccdf, quantile, cquantile 0.51; log_pdf, entropy 1 | approximate: G₁/(G₁ + G₂), in logarithms below 1 |
| `student_t` | `{.degrees_of_freedom = ν}` | mean, median, mode, skewness exact (NaN where they do not exist); variance, excess kurtosis CR (+∞, NaN at their edges); pdf, cdf, ccdf, quantile, cquantile 0.51; log_pdf, entropy 1 | approximate: Z/√(W/h) |
| `fisher_f` | `{.d1, .d2}` | mean, variance, mode, excess kurtosis CR (+∞, NaN at their edges); skewness, pdf, cdf, ccdf, quantile, cquantile 0.51; log_pdf, entropy 1 | approximate: (G₁/a)/(G₂/b), in logarithms below 1 |

(CR: correctly rounded; 0.51 and 1: forward bounds in ulps of the exact value, measured against
mpmath.) The conventions of S23: the moments that are rational functions of the parameters are
computed exactly (`detail::exact_value`) and rounded once, or by one IEEE operation when that is the
same (a/λ, 6/a, 12/k, k − 2); the skewnesses, square roots of rationals, in double-double with one
rounding (the old code computed them, and the beta and Fisher kurtoses, in plain double, without a
bound); each header states the range its vectors cover (gamma: shapes from 10^−300 to 10^6, rates from
10^−200 to 10^100, quantiles for shapes from 2^−30 to 2^12; χ²: k from 2^−59 to 2^21; beta: shapes
from 2^−30 to 10^8, quantiles up to 2^12; Student: ν from 2^−20 to 2^30; Fisher: d₁, d₂ from 2^−20 to
2^30; quantiles of the last three up to 2^13). An entropy that vanishes cannot be bounded relatively
(the beta law of shapes 1 and 1: 2^−75 instead of 0, the sum of its terms in double-double): where it
vanishes, its bound is 2^−70 absolutely, as `lbeta` near B = 1 (S18).

**Draws: approximate, said so.** The old code drew the gamma family approximately (no exact draw:
`sampling = approximate`), by Marsaglia and Tsang's method on ziggurat normal values. Here the
ziggurat is not transplanted (S23): the normal values are the exact draws of the normal law, rounded,
so a gamma value costs about one exact normal draw (0.25 µs for a ≥ 1, 0.33 µs below; beta 0.55 µs,
Student and Fisher 0.5 µs; Apple Clang 21, `-O2`); the old approximate elementary functions of the
draws (`pm::log`, `pm::exp`) are the correctly rounded ones. `L::exact_draw` is false for all five:
the decisions of rejection are taken on rounded values (R1; the draws are written with unfused
products in protected regions, and are tested equal at run time and in constant evaluation, but R3 is
not claimed).

**Erlang not transplanted, Fisher instead.** The old `erlang` is gamma(k, λ) for its functions, but
its draw is exact: a lazy sum of k exact exponential values, correctly rounded (the old
`detail/lazy_sum.hpp`, 592 lines), not a thin wrapper; the gamma law of an integer shape gives all its
functions meanwhile. The next law of S23's remaining list chosen instead is Fisher's F: with χ² and
Student it completes the laws of the classical tests, and it reuses the means built for Student (the
incomplete beta function at a double-double argument and its two-sided inverse).

**Changed from the old code** (`wsl::probability::laws::{gamma, chi_squared, beta, student_t,
fisher_f}`, tag v0.6.0):

- Errors: narrow contracts (`LEVER_PRE`, never `noexcept`) instead of `std::domain_error`; each kind
  tested to terminate under `enforce` (`probability.precondition.{gamma, beta, chi_squared, student_t,
  fisher_f}`). The degrees of freedom of χ², Student and Fisher are at least 2^−1021, so that their
  halves are exact (the old code rounded k/2 silently for an odd subnormal k, and refused χ²(2^−1074)
  with the gamma law's message, its k/2 rounded to 0).
- The gamma law takes its rate only (`.rate`); the old `.scale` and exact ratios (`exact_rate`) stay
  in S23's remaining list.
- Defects found, all present in the old code:
  - P(a, λx) and Q(a, λx) took the incomplete gamma function at the rounded product λx, which is 0
    below the subnormals: P(10^−3, 2^−1080) = 0.47 came out 0. Below λx = 2^−1000, P = (λx)^a/Γ(1 + a)
    within 2^−1000, Q = −expm1 of its logarithm (and for a below 2^−800, the products taken on
    a·2^400, so that they stay exact: Q(10^−300, 10^−305) was one ulp off on the first try).
  - The quantiles of Student's and Fisher's laws in a far tail (the variable below 2^−960) took
    log s + log B(s, t), which cancels for a small s and is accurate to 2^−63 absolutely, then divided
    by s: F(2^−20, 3) was 3 ulps off at q = 3·10^−4. log(s B(s, t)) is now log Γ(1 + s) + log Γ(t) −
    log Γ(t + s), by the series of the first and `log_gamma_ratio`, accurate relatively to s.
  - The beta density took log B(1, t) from three log Γ, accurate only absolutely near 0: log_pdf of
    beta(1, 1) was −2^−75 instead of 0; log B(1, t) = −log t now.
  - The old Student law called `log_gamma_ratio(1/2, h)`, whose comment (S18) promises s ≤ 1/4: the
    method holds for s = 1/2 (the recurrence reaches u ≥ 16 first), measured on the vectors; the call
    is kept and recorded here.
- NaN arguments give NaN; the ends of the supports and the exceptional values are tested.

**Verification** (charter §2.2). Rank 1: `tools/references/probability.py` gains five families (35
tables, 3 617 cases; `tests/probability/vectors.hpp` now 758 KB, 7 799 cases, 83 tables; the generator
takes 1 min 49 s instead of 15 s). The distribution functions and quantiles come from the incomplete
gamma and beta functions of `tools/references/special.py`, each taken on the side that stays small: Q
for a tiny shape is 1 − P there, which cancels, so mpmath's `gammainc` gives it directly; Fisher's in
the variable u or 1 − u that stays below 1/2. A trap found and handled in the generator: a value far
below the subnormals (P(10^6, 23) = e^(−9.7·10^6)) formed its exact rational of a huge exponent (6 GB
and minutes); it is rounded to ±0 directly, as `special.py` does. Every one of the 3 617 results is
the correct rounding (Apple Clang 21, Debug and Release; GCC 16 below); `vectors_gamma.cpp` checks
them at run time and every 23rd case in constant evaluation (its steps raised as for `special`'s
inverses, and those of `gamma_family.cpp`, whose draws and identities are evaluated at compile time).
Rank 3 (`gamma_family.cpp`): the moments against `lever::rational`; χ²(k) = gamma(k/2, 1/2) bit for
bit; I_x(α, β) = 1 − I_(1−x)(β, α) and the reflected densities bit for bit; beta(1, 1) the uniform
law; the symmetry of Student's law bit for bit; 1/X of law F(d₂, d₁), T² of law F(1, ν); gamma(1, λ)
against the exponential law; the round trips through the quantiles; the ends and NaN; the draws in
their supports, the same at run time and in constant evaluation. Rank 4: nine hypotheses more in
`probability/statistics.cpp` (26), one per regime of each draw (a ≥ 1 and a < 1, the logarithms of the
beta and Fisher draws, ν < 2 for Student). §4.1: two subnormal refusals more
(`probability.subnormals_refused.{gamma,beta}`), and the undetectable-options variant of every new
test passes. They pass with Apple Clang 21 (Debug and Release, `-DLEVER_WERROR=ON
-DLEVER_CHECK_HEADERS=ON`, all 250 tests and the headers on their own) and GCC 16 (`-O1`,
AddressSanitizer and UBSan, `_GLIBCXX_ASSERTIONS`, contracts enforced, `-Werror`: the 31 tests of the
domain and the headers on their own; and the new tests with `-O2 -march=x86-64-v3 -ffp-contract=fast
-Werror`: every result of the gamma family still the correct rounding). MSVC is checked by the CI
only: `gamma_family.cpp` raises its constant-evaluation steps with `vectors_gamma.cpp`, no library
local takes a name of the tests.

**Compile time** (GCC 14, `ci/project/compile_budget.yml`, pinned container): the probe of
`<lever/probability.hpp>` costs 2079.1 M instructions (library cost 2059.9 M), 66.8 M more than S23's
2012.3 M, 72 % of the N3 budget (2.9 G), which is kept: the five laws add only their own code (the
incomplete functions of `special` and the natural numbers of `bigint` were already paid).

**Open, for the user**: (1) the gamma law by its rate only (`.rate`; `.scale` and exact ratios of the
old `exact_rate` not yet); (2) the beta law's shapes read by `a()` and `b()` (a member cannot be named
`beta`), as in the old code; (3) degrees of freedom of at least 2^−1021 (halves exact) rather than any
positive double; (4) the draws of the family on exact normal values (about 0.25 µs a gamma value, the
cost of one exact normal draw; the same bits at run time and in constant evaluation) until a fast
normal variant has its name (S23, open point 2); (5) Erlang's exact draw (lazy sums of exact
exponentials) as the next step of this family, or another law first.

**Remaining** (precisely, beyond S23's list): Erlang's law with its exact draw (lazy sums, the old
`detail/lazy_sum.hpp`); `.scale` for the gamma law; the laws of the family over an exact field (their
functions in `lever::real`); a uniform expansion of the incomplete beta function for large shapes
(S18), which would extend the beta, Student and Fisher ranges beyond 10^8 and 2^30; the remaining laws
of the old code (lognormal, Cauchy, Weibull, Laplace, logistic, Pareto, the noncentral and the
discrete families, the multivariate laws…).

**MSVC Release.** Under MSVC's optimizer (Release, VS 18, `cl` 14.52), the beta law stored its second
shape as the first (beta(2, 5) became beta(2, 2), and Fisher's F alike) when its members were
default-constructed, then assigned in the constructor's body, and the constructor was inlined into the
loop over the reference vectors; the debug build, constant evaluation and every other compiler were
right. Bisected on a probe branch (neither the `static_assert`s nor the other laws were involved). The
two laws now build every member in the initializer list, the checks first through the first member's
initializer; the vectors pass on MSVC Release.

## S25 — CI anomalies: captured as issues when they happen, archived at release, gated at the release (2026-12-06, decided by the user)

**The problem.** Until now, the plan job of every CI run scanned 14 days of the provider's history
(`ci/engine/circuit/anomalies.py`) and failed while the run id of an anomaly of the CI itself was not
cited in `design/ci-incidents.md`. A stopgap: a pull request's verdict depended on the history, not on
its commit; the same history was read again by every run, against the rule "each check runs once,
where it is cheapest" (charter §6, fluidity); and an anomaly was captured only when the next pull
request tripped over it.

**Decisions.**

1. **Detect at the event.** When a CI run completes (`workflow_run`), the detector analyses that run
   and its siblings on the same head commit (plus the newer runs of its branch, which tell a
   cancellation by concurrency from a timeout), with the pure signal functions and exemptions already
   tested (timeout, unstable verdict, re-run, duplicate). An open pull request left blocked (green,
   up to date, auto-merge enabled, not merged within 5 minutes) is found by the reconciliation, which
   already reads every open pull request, its head's run and its auto-merge state every 15 minutes:
   no new trigger, and the candidates only cost a read. A **daily sweep** of the detector over the
   last 3 days backs both up: it catches an event that was not delivered, a detector that failed,
   and a pull request blocked then merged between two reconciliations. It is idempotent: each
   occurrence carries a hidden marker (run, kind, subject), and the sweep never reports what an issue
   or a comment already records, nor a run the archive cites.
2. **Capture as issues.** One issue per anomaly, labelled `ci-anomaly` (`anomalies.label`), with
   `## Symptom` prefilled (kind, run link, attempt and event, head commit, pull request, job, detail
   or annotation) and empty `## Cause` and `## Action`; a defect found by reading is opened by hand
   from the issue template "CI anomaly". **No flood**: a new occurrence of the kind of an open issue
   on the same subject (the job; the pull request for a blocked one) is a comment of that issue, with
   its facts and its marker, not a new issue; a recurring timeout of one job stays one conversation.
   **Closing means explained**: an issue closed with an empty Cause or Action is reopened with a
   comment naming what is missing (on the `issues` event, from the default branch's code; the release
   workflow applies the same check before archiving, for a closure that started no workflow).
3. **Archive at release.** The release pull request appends to `design/ci-incidents.md` one entry per
   anomaly issue closed and not yet archived (title, date, link to the issue, Symptom, later
   occurrences, Cause, Action, status with the closing pull request or commit), in the style of the
   entries written by hand, which stay as they are.
4. **Gate at the release, in `Summary`.** The CI of the release pull request (label `release.label`),
   and of it only, fails while an anomaly issue is open, listing them, at the `Release gate` step of
   its last and only required job: the matrix keeps its green verdicts. Closing the last open issue
   dispatches the reconciliation, which re-runs the failed jobs of that run (`gh run rerun --failed`:
   `Summary` alone) as the circuit's writer; the reconciliation also does so on its own schedule, so
   a closure seen while the run was still in progress is not lost. Ordinary pull requests are never
   affected. A gate failure is exempt from the detector's signals (not a verdict of the commit), and
   its re-run is not an anomaly.
5. **Outsiders cannot block a release.** The repository is public, and an issue template applies its
   label for anyone. Only the issues opened by the circuit's bots (`anomalies.bots`: the workflow
   token's bot, which the detector writes as, decision 8 of the brief: issues and comments need not
   start workflows) or by a person with write access (admin, maintain or write, the rule of
   auto-merge, now in `common.py`) count for the gate and the archive; another's is commented once
   and ignored. The markers that silence the detector count only when a counted author wrote them,
   so a forged marker can neither hide an anomaly nor absorb it. An author whose permission cannot
   be read counts for the gate (it fails closed).

**Why issues are the living record and the file the archive.** An anomaly lives: it is noticed,
discussed, recurs, gets a cause, then an action, then a confirmation. An issue holds that life where
it happens (links to runs, comments, the pull request that closes it) and needs no commit for each
step: no pull request, no CI run, no one-at-a-time slot spent to record a fact about the CI. The file
keeps what must outlive the provider: the history in git, versioned with the code it explains and
readable without the provider's API. Assembled from the closed issues at each release, as the
CHANGELOG is from its fragments, it is written once, by a script, with no double entry: the issue is
the only place a person writes.

**Why the gate is at the release.** A pull request's verdict must depend on its commit only: an
unexplained anomaly is a fact about the CI, not about the change under review, and blocking every
pull request on it stalled unrelated work (and depended on the history, read again by each run).
The release is the moment the project vouches for its state: there, and only there, every known
defect of the CI must be explained. It sits in `Summary` rather than the plan so that lifting it
re-runs one cheap job, never the matrix.

**Kept.** `anomalies.py --report` as a local tool over `window_days` (each anomaly with the issue that
records it), and the signals' unit tests. Removed: the plan job's step "CI anomalies logged" and its
`checks: read` permission (`issues: read` stays, for the gate in `Summary`).

## S26 — The notation of arrays, settled: axes, sums, reductions, element types, expressions (2026-12-08, decided by the user)

Decided with the user point by point (2026-12-07 and 2026-12-08), then validated as a whole. It
settles the open question of S19 (charter §4.2, lazy expressions) and revises S19, S21 and S22 where
they differ; the code follows in later steps. A `mdarray` is an indexed family, a function I → T on a
product of finite sets: every operation acts pointwise, in the algebra of T^I (`A * B` is the
pointwise product; the matrix product is written with axes).

**1. The index notation.**

- The left-hand side: its axes are loop axes, never summed, and the line shows the elements it
  writes: `y[i]` (all), `A[i, i]` (the diagonal), `m[1, j]` (row 1; an integer is a narrow
  contract), `c[i, j] = a[i]` (broadcast). Every occurrence names all the dimensions of its array;
  an expression is not a target.
- Implicit sums: an axis absent on the left appears at least twice on the right (guard 1; any
  number of times from two: `double c = x[j] * x[j] * x[j];` is Σ x³) and is summed over the smallest
  subexpression that holds all its written occurrences, whatever the operations, `+` and `−` and
  functions included: `y[i] = A[i, j] * x[j] + b[i]` is (Ax)ᵢ + bᵢ, `lever::exp(x[j] * y[j])` is
  exp(Σ xⱼyⱼ), `lever::exp(x[j] * y[j]) * z[j]` is Σ exp(xⱼyⱼ) zⱼ. Guard 2 of S21 (a pair in an
  argument of a function and occurrences elsewhere) is removed: the place of the sum is defined.
  Guard 3 stays (an axis bound by a reduction appears neither on the left nor outside it; declared
  limit unchanged: the reuse of the axis of an entirely bound reduction is not detected). Set aside:
  strict Einstein (two occurrences in one product, free axes equal across terms: it refuses the
  pointwise product and the diagonal an array needs), sums only explicit (heavy for the common
  formulas), an exception for `+` and `−` (it protected against typos only, and broke the
  equivalences below). The tensors of physics will restrict the convention with variances
  (Einstein's own) in their domain.
- Equivalences, in two steps. (i) For a loop axis, indexing commutes with every pointwise
  operation, functions included: `a = lever::exp(x * y)` ≡ `a[i] = lever::exp(x[i] * y[i])` ≡
  `a[i] = lever::exp(x * y)[i]`; a whole-array statement is the indexed statement with every axis on
  the left. (ii) The implicit sum is an operation of its own, placed where the written occurrences
  meet; moving `[j]` through operators keeps that place (`x[j] + y[j]` ≡ `(x + y)[j]`), moving it out
  of a function that holds every occurrence changes it (`exp(x[j] * y[j])` is not
  `lever::sum(exp(x * y))`): two formulas, two spellings. A scalar broadcast inside a whole-array
  expression carries the axis (`(x * y + c)[j]` sums n·c), an unindexed one does not
  (`x[j] * y[j] + c`).
- Axes as values: an axis is its position, a `std::ptrdiff_t` from 0, and an occurrence like any
  other (`double m = p[k] * k;` is an expectation); its length comes from an array where it labels a
  dimension, otherwise refused (`double s = j * j;`); library functions take axes, user functions go
  through `lever::vectorize(f)`.
- Computed indices (`x[i + 1]`, `x[n - 1 - i]`, `x[2 * i]`) stay refused, **deferred**: a rule of
  implicit domains (the intersection of the occurrences) was coherent and safe but hid which
  elements a line touches. The lead: a visible domain (an axis with its interval, or named views
  `slice`, `roll`, `shift`, whose names are still open); indices of several axes (convolution) later.
- The target on the right: value semantics, the right-hand side computed from the old values
  (through a temporary when it reads other elements than the one written, as S19 and S21 detect);
  sequential semantics (Gauss–Seidel) set aside (charter §2.3). A compound assignment is its expanded
  form: `y[i] += A[i, j] * x[j]` is yᵢ + Σⱼ Aᵢⱼxⱼ.

**2. Operators and functions.** Every arithmetic, bitwise and comparison operator of C++ acts
pointwise; comparisons give masks, a truth value in a numeric operation is an Iverson bracket, a sum
or product of truth values is refused (S22, unchanged). Library functions take whole arrays,
indexed operands and axes; user functions go through `lever::vectorize(f)`. **Deferred**: `==` on
whole arrays (equality of arrays against a mask), `&&`, `||` (overloaded, they lose short-circuit
evaluation), and the comparisons of `real` and `certified`, which may be undecided, in masks.

**3. Reductions: axes between brackets.** `lever::sum[j](a[i, j])`, `sum[i, j]`, `prod`, `min`,
`max`, `count`, `all`, `any`, `argmin[j]`, `argmax[j]`: between brackets, always axes (an array's, a
reduction's); between parentheses, values. `lever::max(i, j)` is the larger of two positions
(axes as values apply without exception), `lever::sum(x)` reduces a whole array, `lever::max(x, y)`
is pointwise. The reducers are objects (`operator()` and `operator[]`): they are not found by
argument-dependent lookup, so they are written `lever::sum` (or with a using-declaration) — the
reason of the old design's refusal of `sum[j](…)` (I6, 2026-11-25), weighed and accepted: the
library's style qualifies these names, `std::ranges` makes the same choice, and the old form gave
`max(i, j)` two meanings. No reduction "along axis n" of a whole array: the index notation names the
axis. Empty sets, fixed order and narrow contracts as S19, S21, S22.

**4. Between the two worlds.** Numbers mix with both; a whole array or a whole-array expression
enters the index notation by indexing (`(a + b)[i, j]`, `lever::exp(x)[i]`, `(a * 2)[1, j]`); `v *
x[i]` stays refused (which axes of v?). The other way: `lever::make_mdarray[i, j](a[i] + b[j])`, the
family (aᵢ + bⱼ)ᵢⱼ as a new array, computed at once; lengths from the arrays where the axes occur,
the order of the brackets is the order of the dimensions, the brackets hold exactly the free axes;
`lever::make_mdarray[j, i](A[i, j])` is the transpose. The name says the type of the result (`family`
set aside: a mathematical word that hides that a data structure is built; `to_mdarray`, `tabulate`
set aside).

**5. Element types.**

- F1. An operation is the operation of the elements (`quantity<length> / quantity<time>` gives
  speeds, `rational + int` stays exact). The one refusal: signed and unsigned integers whose common
  type is unsigned (−1 + 0u), extended from `where`, `min`, `max` (S22) to every operator; a scalar
  of the other signedness is checked once per statement (`counts + 1` passes, `counts + k` with
  k < 0 throws), two arrays are refused at compile time.
- F2. A value is written into an element only if the conversion is exact for every value: `A[i, i]
  = 1` into doubles passes (it was refused by the braces rule of S19); `int64 → double`, `double →
  float`, `double → int`, a truth value into a number are refused; positions and counts are bounded
  by a length and checked once per statement (≤ 2⁵³ for `double`). Each type of the library declares
  its exact conversions; for an unknown type the braces rule remains.
- `lever::cast<T>(…)`, pointwise, in both worlds: `static_cast` of each element, the visible
  conversion that may lose (the user's name; Eigen's `cast<T>()` has the same meaning). `rational →
  double` goes through `lever::approximate`.

**6. Expressions.**

- One model for the whole library: a computation on families — arrays now, random variables
  (S23) later, both functions evaluated pointwise — always gives a `lever::expression<…>`, built by a
  common engine in the core; numbers (`double`, `rational`, `integer`, `real`) give values (`real` is
  lazy inside, but its immutable graph is already a value). The receiver evaluates it: an array
  built or assigned, a reduction, a conversion to a number; a receiver refuses what it cannot hold
  (`lever::mdarray x = X + Y;`). `real` and expressions differ on purpose: a real keeps its graph to
  give more digits later, so its shape is built at run time behind one type; an expression is
  compiled once into the best loop, so its shape lives in its type and costs nothing.
- Evaluation is always optimized: one loop, no temporary, and common subexpressions computed once
  (the same type and the same operands, arrays compared by address and numbers bitwise once per
  statement; pure functions only — operators and library functions; `vectorize(f)` is not merged
  unless declared pure, later; recognition is syntactic). Measured on `c = exp(x) * exp(x) + y` with
  `lever::exp`, 10⁵ elements: written twice 42.9 ns per element against 20.9 computed once (Apple
  Clang 21), 36.8 against 18.9 (GCC 14): compilers do not merge it themselves.
- Naming: `auto e = a + b;` is an expression, live (evaluated at each use with the values of that
  moment; one named object used twice in a statement is computed once); `lever::mdarray x = a + b;`
  is the snapshot, its element type and extents deduced (class template argument deduction,
  checked), free on small arrays (measured: computing at once costs ×1.00 up to 16 doubles).
- **A name closes its axes**: `auto e = …;` is a statement whose left-hand side has no axes, under
  every rule above. `auto e = x[j] * y[j];` is Σⱼ xⱼyⱼ, computed at its use (once per statement where
  it is used, like a `double`); `auto e = a[j];`, `auto e = (a + b)[j];`, `auto e = A[i, j] * x[j];`
  break guard 1, so every use is refused at compile time (the declaration alone cannot be refused:
  guaranteed copy elision; unused, it warns). A parameter is a name: `f(x[j] * y[j])` passes a sum. A
  named expression never carries an axis out of its statement. This replaces the earlier refusal of
  every named expression (S19).
- Copy: an expression copies what it holds — borrowed arrays stay borrowed, owned temporaries are
  copied (`auto e = a + make(n); auto f = e;` allocates); generic code takes `E&&`. Set aside:
  move-only (refuses a copy that costs nothing), shared temporaries (a count paid by every statement
  with a temporary).
- Lifetime: an expression borrows named arrays and owns temporaries (moved in, as S19); it must not
  outlive the arrays it borrows. Nets: `[[clang::lifetimebound]]` / `[[msvc::lifetimebound]]` on the
  operands (measured on a model: Clang warns on `return a + a;` of a local and on a temporary in a
  named expression, stays silent on a parameter, misses a variable, an aggregate, a lambda; GCC 14
  sees nothing); in the checked mode (`enforce`), a registry of live storages that expressions and
  views consult before reading (a naive model costs 250 ns per statement and 150 ns per array, tests
  only; to optimize); constant evaluation and AddressSanitizer (seen on a returned expression of a
  local: heap-use-after-free). The remaining hole: an expression returned with a deduced type,
  borrowing a local, used at once; the nets detect it.
- A function taking a view refuses an expression (it has no memory to view: a hidden owning view
  would no longer be a view, writes would vanish, the cost would hide): the message proposes
  `lever::mdarray(a + b)`. The documentation guides signatures: read values from anything without a
  copy, `template <class E> … (E&& e)`; a memory (`data()`, BLAS, writing), `lever::mdarray_view`; a
  snapshot, `lever::mdarray`. `lever::mdarray_view` is only a window on a memory.
- A named expression read while another thread modifies its arrays is a data race, as for a view
  (documented, not detected). Iteration as a range and the move of S23's expressions onto the common
  engine come later.

**Set aside, measured** (models in the discussion, Apple Clang 21 `-O2` unless stated): expressions
owning their operands through copy on write (S19: every element write ×1.6 to ×20); expressions
sharing storage through a count, without copy on write (+28 ns per statement with three operands:
×8.1 at n = 3, ×5.4 at 9, ×2.0 at 100, ×1.00 at 10 000; small static arrays live on the stack and
cannot be shared); behaviour by element type and size (small trivially copyable static operands held
by value — free up to 16 doubles, ×2 from 64 — the others refused when named: rejected by the user,
a behaviour that depends on a context the line does not show); a separate lazy view
(`lever::lazy`, or expressions named "view"): one notion more for a single behaviour; the refusal of
every named expression (S19): it forbids generic functions and leaves the returned expression of a
local silent anyway.

**Deferred** (above): computed indices and visible domains, sums over an interval without an array;
`==`, `&&`, `||` and undecided comparisons in masks; a lazy named family with a free axis (an axis
bound between brackets, as `make_mdarray`); purity of `vectorize(f)`; iteration as a range; S23 on
the common engine; the registry optimized.

**Charter**: §4.2 rewritten (regular types, views or expressions; lazy expressions as above); §4.4
level 1 names the index notation instead of "Einstein notation"; the French translation follows.

**Implementation, after this record** (each a step of the circuit): reducers with brackets and
guard 2 removed; `make_mdarray`, `cast`, the exact-conversion rule and the signedness refusal on
operators; named expressions with closed axes; the common `lever::expression` engine in the core,
with common subexpressions, against the budget of N0; the nets (lifetimebound, the registry); a test
per form (compile-fail or run under `enforce`).

## S27 — Guarantees asked for by a tag; numbers whose equality is undecidable; `3 * si::metre` exact (2026-12-07, decided by the user)

Four library decisions taken with the user, one at a time. They settle the open questions of S6,
S7, S13, S14, S15, S23 and S24 named below; the code follows in later steps.

**1. The guarantee of an operation: the reference by default, a weaker one asked for by a tag.**
A call without a tag gives the **reference** guarantee: correctly rounded over floating-point types,
exact over an exact field. A weaker guarantee is always asked for explicitly, by a tag argument:
`lever::erf(x, lever::approximate)` (a value of type `lever::approximate_t`). While the reference
does not exist, the call without a tag is refused at compile time, by a deleted overload whose
message names the rule (`lever::erf(x)` today: "erf has no correctly rounded version yet: ask for
lever::approximate"); the day it exists (Ziv's method on `erf`), the untagged call compiles and the
tagged code does not change. The tag is a value, so a generic algorithm takes the guarantee it is
asked for and passes it on (`template <class Mode> double tail(double x, Mode mode)`); the same
mechanism carries other levels later (the old decision 57 on probability). A local shorthand
(`constexpr auto approx = lever::approximate;`) remains possible; the repetition at each approximate
call is the honesty visible at the call. It settles the open question of S13 and S15 (a tag, a
namespace, or an approximate number type): set aside, a namespace (`lever::approx::erf`: a name
cannot be passed to an algorithm, one namespace per guarantee, the guarantee carried by a name and
not by a type), an approximate number type (it changes every type of a program for one call), and
the old default, where the untagged call was the approximate one. The special functions of S15 and
S18, published untagged with their bound, now require `lever::approximate`.

**2. The same rule for the laws over `double`, members and draws.** S23 and S24 mixed guarantees
without saying so at the call:

```cpp
laws::normal N({.mean = 1, .stddev = 2});
N.mean();                          // the reference: computed exactly, rounded once
N.cdf(0.5, lever::approximate);    // bound published (0.51 ulp)
N.cdf(0.5);                        // refused while no correctly rounded cdf exists
X(g);                              // exact draw (the same bits everywhere)
Y(g, lever::approximate);          // gamma: Marsaglia–Tsang, asked for
Y(g);                              // refused: the gamma law has no exact draw yet
X(g, lever::approximate);          // the fast normal (ziggurat), the day it is transplanted
```

The trait `L::exact_draw` disappears: whether `X(g)` compiles says whether an exact draw exists
(open question of S23: the name of the fast normal draw is `X(g, lever::approximate)`). Over an exact
field (`rational`) nothing changes: the reference is exact, no tag is needed.

**3. Numbers whose equality is undecidable.** `certified<F>` (S14) and `real` (S17) are not
`std::regular`: their copies and assignment are regular, but `==` answers a question about real
numbers, three-valued (`lever::logic`), which a `bool` could only answer by lying. The tension that
S14 declared with charter §4.2 ("every returned object is regular") is settled by amending the
charter: a returned object is regular, named "view", an expression (S26), or a number whose equality
is not decidable, with regular copies and assignment and a three-valued `==`. The code does not
change.

**4. `3 * si::metre` is a `quantity<D, rational>`, always.** S9 expected it, S7 left it open because
of its cost: `quantity` (N5) would include `rational` and the substrate. Measured (Apple Clang,
parse only, best of three): an empty file 89 ms, `<lever/quantity.hpp>` 136 ms,
`<lever/rational.hpp>` 646 ms, `<vector>` alone 586 ms, `<stdexcept>` alone 112 ms; under GCC,
`rational`'s 1 480 M instructions are `<vector>` 770 M (the storage of big integers), `<stdexcept>`
413 M (`std::domain_error`) and about 300 M of the library itself. The cost is therefore removed at
its source rather than moved into an extra header:

- **Big integers without `<vector>`**: a storage of the library's own, constexpr (C++20 allows `new`
  and `delete` in constant evaluation), keeping the speed, constant evaluation and MSVC; the
  reference vectors and the conformance suites validate it. Every domain built on them gains
  (`integer`, `rational`, `real`, `probability`).
- **An exception of the library instead of `std::domain_error`**, deriving from `std::exception`
  (`<exception>` is already paid), as `lever::undecidable` (S14) and `lever::shape_mismatch` (S19):
  `lever::outside_domain`, thrown when a result is absent from the type (charter §4.4 case 3: a
  conversion of ±∞ or NaN to `integer`, the inverse of zero). It settles the open question of S6 and
  S7. Its name is not `lever::domain_error`: the same name as the standard's, which it does not
  derive from, would mislead a `catch (std::domain_error const&)`.

Estimated after both: `rational` from about 1.5 G to 0.3 G instructions, `quantity` with `rational`
350 to 450 M, still above N5's 320 M: **open, for the user** (the user leans towards adjusting the
budget, by the charter's rule for a first reading that changes in nature, rather than chasing a few
tens of M). `3 * si::metre` then gives `quantity<length, rational>` without any extra header; the
rule of S9 (an `int` is no field) stays satisfied, ℤ ⊂ ℚ exactly.

**Charter**: §2.1 says how the guarantee of an operation is carried (the tag); §4.2 adds the numbers
whose equality is undecidable; the French translation follows.

**Implementation, after this record** (each a step of the circuit): the tag and the refusals in
`elementary`, `special` and `probability` (members and draws, `exact_draw` removed); big integers
without `<vector>` and `lever::outside_domain`; `3 * si::metre` as `quantity<D, rational>`, with the
budgets measured.

## S28 — The reducers as customization points of the core; guard 2 removed (2026-12-08)

The first step of S26's implementation. S26 decided that `lever::sum`, `prod`, `min`, `max`, `all`,
`any`, `count`, `argmin` and `argmax` become objects, with axes between brackets. Implementing it met a
constraint S26 had not seen: `lever::certified` (S14) declares `lever::min` and `lever::max` as
functions, and C++ refuses a namespace-scope object and a function of the same name, hidden friends
included (tested on Clang 21 and GCC 14: "redefinition as a different kind of symbol"). Hence:

- **One object per name, in the core** (`<lever/core/reducers.hpp>`, N0), for the whole library. Its
  meanings come from the domains through hooks found by argument-dependent lookup in
  `lever::detail::reducers`: `lever_reduce(Kind, arguments…)` for the parentheses,
  `lever_reduce_along(Kind, axes…)` for the brackets. `mdarray` gives the whole arrays, the elementwise
  min and max, the masks and the axes (`<lever/mdarray/reducers.hpp>`, included by
  `<lever/mdarray.hpp>`); `certified` gives the least and greatest of two certified numbers. The core
  includes no domain: the double rule holds.
- **Refusals keep their messages and their traits.** A hook that refuses returns
  `refusal<Why>`, Why a type named after the rule; the object's overload is then deleted with Why among
  its template arguments (GCC and Clang print it with the deleted candidate), and a `requires`
  expression is false. The rules of S19 and S22 are unchanged; two are new, for the brackets: an axis
  twice (`sum[i, i]`) and several axes for argmin or argmax (`argmin[i, j]`: nest them).
- **What the user sees changes in two places.** The reducers along axes are written `lever::sum[j](…)`
  instead of `lever::sum(j)(…)`, and `lever::max(i, j)` is the larger of two positions (S26). And the
  min and max of certified numbers are no longer found by argument-dependent lookup: `lever::max(x, 0)`
  or a using-declaration, as S26 accepted for every reducer. The documentation of `core` and
  `certified` says so.
- **Shadowing.** An object of namespace `lever` is hidden by a local variable of the same name inside
  `lever` (GCC `-Wshadow`, MSVC C4459, both on in the tests): the library's locals named `sum` or
  `count` are renamed (`bigint`'s two-word addition, `linear`'s `dot`, the cumulative sums of the
  binomial and Poisson laws, a ball of `real`, three counts of axes in `mdarray`, the series of the
  accurate phase of `elementary`, a bound of `log2(n!)`, the jump of xoshiro256++; MSVC's C4459 found
  those of the template bodies, which GCC and Clang do not check). A user who writes
  `using namespace lever;` and a local `count` sees the same warning, as with any namespace-scope name.
  Set aside: the objects in a namespace of their own (`lever::reducers::sum`), against S26's spelling.
- **Guard 2 removed** (S26): a summed axis with two occurrences in an argument of a function and others
  outside is summed where all its occurrences meet. `vectorize(f)(x[j] * y[j]) * z[j]` is
  Σⱼ f(xⱼyⱼ) zⱼ, and `vectorize(f)(x[j] * y[j])` alone is f(Σⱼ xⱼyⱼ); the tests check both values against
  a loop.

Measured: the tests of `mdarray`, `certified`, `elementary` on certified numbers, `bigint`, `linear`,
`real`, the discrete laws and the core pass with Apple Clang 21 (86 tests); every header of the library
compiles together under GCC 14 with `-Wshadow -Werror`.

## S29 — `make_mdarray`, `cast` and exact conversions, implemented (2026-12-08)

The second step of S26 (E and F2):

- `lever::make_mdarray[i, j](e)` (`<lever/mdarray/indexed.hpp>`): the family of an expression of the
  index notation as a new `lever::mdarray`, computed at once by the statement `result[i, j] = e`, so
  every rule of a statement applies (an axis outside the brackets is summed, guard 1 included). The
  brackets hold distinct axes, each of which must label a dimension of an array of the expression —
  no target gives its length, so an axis absent on the right is refused
  (`an_axis_between_the_brackets_labels_no_dimension_its_length_is_unknown`). A length is static when
  the dimension it comes from is (`make_mdarray[i](s[i] * 2.0)` of a static 3-vector is a static
  3-vector). Tested: outer sums, the transpose, Ax, the diagonal, the refusals.
- `lever::cast<T>(…)` (`<lever/mdarray/cast.hpp>`), in both worlds: `static_cast<T>` of each element.
- The exact rule replaces the braces rule of S19 (`converts_exactly` in `<lever/mdarray/mdarray.hpp>`):
  between machine numbers, an integer into an integer whose range holds its own, an integer into a
  floating-point type whose significand holds it, a floating-point type into one that holds all its
  values; a truth value only into a truth value; any other type, an implicit conversion that braces
  accept (an explicit one, such as `rational` into `double`, is a cast). `A[i, i] = 1` now writes into
  doubles, and an array of ints converts into one of doubles; int64 into doubles, doubles into floats
  or ints, and masks into numbers stay refused. Tested in both worlds.

**Not yet**: positions and counts written into doubles with the check of their length (S26, A.4 and
F2), which needs a type of their own for the values of axes and counts (today `std::ptrdiff_t`, like
any data): `a[i] = i` into doubles stays refused, `a[i] = lever::cast<double>(i)` writes it. The
signedness refusal on every operator (F1) is the next step.

## S30 — `lever::approximate`, implemented for the special functions (2026-12-08)

The first part of S27, decision 1. `<lever/core/approximate.hpp>` (N0) defines the tag
`lever::approximate_t` and its value `lever::approximate` (an explicit default constructor: `{}` never
makes one by accident). Every public special function — `erf`, `erfc`, `erf_inv`, `erfc_inv`, `tgamma`,
`lgamma`, `digamma`, `beta`, `lbeta`, `ibeta`, `ibetac`, `ibeta_inv`, `ibetac_inv`, `gamma_p`,
`gamma_q`, `gamma_p_inv`, `gamma_q_inv`, `cyl_bessel_i`, for `double` and `float` — takes it as its
last argument, with the bound published in its header unchanged. Called without it, a function asks
for the reference, which none has yet: a deleted overload refuses the call and names the rule
(`erf_has_no_correctly_rounded_version_yet_ask_for_lever_approximate`), tested by a trait and by the
compile-fail test `special.untagged_refused`. The calls of the laws (binomial, Poisson) pass the tag.
The day a function gets a correctly rounded version (Ziv's method), its untagged overload computes it
and the tagged code does not change. The laws over `double` (decision 2) are the next step.

## S31 — `lever::approximate` for the laws over double, members and draws (2026-12-08)

The second part of S27 (decision 2), implemented:

- **Members.** A function of a law over `double` whose header publishes a bound (0.51 ulp, 1 ulp, the
  bound of a special function, a quantile decided up to 2⁻⁶⁰) takes `lever::approximate` as its last
  argument: the densities and their logarithms, the distribution functions, the quantiles, the
  entropies, the skewness where it is not exact, the median of the exponential law. A function whose
  reference exists — exact, or correctly rounded: the means, variances, modes, kurtoses, the moments
  of Bernoulli's law, the cdf of Bernoulli's law, the quantiles of the discrete uniform law — is
  called without it. Called without the tag, an approximate function is a deleted overload that names
  the rule (`cdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate`).
- **Every function accepts the tag** (a choice of this step, from the charter's "the guarantee only
  grows"): a reference function asked with `lever::approximate` answers with its reference, and so
  does every function of a law over an exact field. A generic algorithm then writes
  `law.cdf(x, lever::approximate)` for any law; the tests' statistical helpers do. The concepts
  `discrete_law` and `continuous_law` require the tagged `pmf` and `pdf` for that reason.
- **Draws.** `L::exact_draw` is removed: a law with an exact draw has `sample(g)`, one with an
  approximate draw `sample(g, approximate)` (the binomial, geometric and uniform laws over double, the
  Poisson law and the gamma family). A variable is drawn by `X(ω)` or `X(g)` exactly — deleted, with
  `this_law_has_no_exact_draw_ask_for_lever_approximate`, when its law has no exact draw — and by
  `X(ω, lever::approximate)` or `X(g, lever::approximate)` with the law's approximate algorithm, or its
  exact one when it has one. Expressions of variables follow: `(X + Y)(ω)` when both are drawn exactly,
  `(X + Y)(ω, lever::approximate)` always. A law that draws through another (χ² through the gamma law)
  asks for the approximate draw.
- Tested: traits (the tagged and untagged `cdf`, `mean`, the exact laws either way, which laws are
  drawn exactly), and the compile-fail tests `probability.untagged_cdf_refused` and
  `probability.untagged_draw_refused`; the 66 tests of `probability` pass with Apple Clang 21.

## S32 — Big integers without `<vector>`, `lever::outside_domain` (2026-12-08)

The third part of S27 (decision 4), implemented, except `3 * si::metre` itself:

- `lever::bigint::word_array` (`<lever/bigint/word_array.hpp>`, N2) replaces `std::vector<word>` as the
  storage of `natural`: what the big integers used of a vector (construction with a size, copies and
  moves, indexing, `push_back`, `pop_back`, `resize`, `assign`, `clear`, equality), growth by doubling,
  `new[]` and `delete[]`, so constant evaluation still works (C++20). `natural::words()` and
  `natural::from_words` now speak `word_array`; `integer`, the text of big integers and the draws over
  `integer` follow. The name avoids the locals `digits` and `words` of the library.
- `lever::outside_domain` (`<lever/core/outside_domain.hpp>`, N0) replaces `std::domain_error`
  everywhere (`integer`, `rational`, `certified`, `real`, the elementary functions of certified and real
  numbers): it derives from `std::exception`, as `lever::undecidable` and `lever::shape_mismatch`, so
  `<stdexcept>` leaves every domain. Its `what()` is a string literal. The open question of S6 and S7 is
  closed.
- Measured (GCC 14, `-fsyntax-only`, valgrind, as the CI): `integer` 1 434.7 M → 431.8 M instructions,
  `rational` 1 479.6 M → 468.7 M (−68 %), and every domain above them gains as much (`certified`,
  `real`, `probability` through `bigint`); Apple Clang parses `<lever/rational.hpp>` in 216 ms instead of
  646.
- **`3 * si::metre` waits.** `quantity` with `rational` costs 506.4 M, above N5's budget of 320 M: the
  decision of S27 between adjusting the budget (the user leans that way) and chasing more is the
  user's. `quantity` is unchanged.

Tested: the 91 tests of `bigint`, `integer`, `rational`, `certified`, `real`, the elementary functions on
certified and real numbers, `random`, `logic`, `measure_theory` and `linear` pass with Apple Clang 21.

## S33 — Named expressions, implemented: live formulas, and a name closes its axes (2026-12-08)

The step of S26 that settles G (b), except common subexpressions:

- **Whole arrays.** `auto e = a + b;` is an operand like a named array: the expressions that use it
  borrow it (`expression_ref`, a leaf that reads it where it stands), `lever::mdarray c = e;`,
  `c = e;`, `lever::sum(e)`, `e[i]` and every operator take it, and it is evaluated at each use with
  the values of that moment. An expression copies what it holds (G10 (i)): borrowed arrays stay
  borrowed, owned temporaries are copied; it is not assignable (an expression is not rebound). The
  refusals of S19 — operands, construction, assignment, reductions, `where`, `equal`, compound
  assignments — are removed with their messages; `std::move(e)` is no longer an escape, since nothing
  needs one.
- **The index notation: a name closes its axes.** A named expression of the index notation that is
  valid as the right-hand side of a statement without axes (every axis summed, guard 1 included) is,
  in a statement, its value: `to_indexed` computes it once (`evaluate_scalar`) and it enters as a
  scalar; `double s = e;` converts it. `auto dot = x[j] * y[j]; r[i] = dot * x[i];` is Σⱼ xⱼyⱼ · xᵢ, and
  `r[j] = dot;` broadcasts it over a new j. One whose axes cannot close (`auto e = x[j];`) is refused at
  each use, by deleted overloads named `a_name_closes_its_axes_and_this_expression_cannot_be_closed`
  (the compile-fail test `mdarray.named_expression_refused` now checks this one); a named target
  (`auto t = c[i, k]; t = …`) stays refused. The nodes of the index notation are copyable too.
- **Not yet**: common subexpressions computed once (6.2), and the engine shared with the random
  variables (6.1); the lifetime nets N1 (`lifetimebound`) and N3 (the registry of the checked mode).
- **Common subexpressions, measured and postponed.** A first form — two operands of one type that read
  the same values (`e * e`), detected where the expression is built, the operand computed once per
  element — was written and measured (Apple Clang 21, `-O2`, 10⁶ doubles, `((x·1.5 + y)/(y + 2))²`):
  3.4 to 3.9 ns per element against 1.0 for the hand-written loop, written once or twice. The test per
  element keeps the loop from being vectorized, and compilers already merge cheap pure operations; the
  gain exists only for costly functions (`lever::exp` written twice: ×2, S26). It waits for the library
  functions over arrays (S26, point 4: `lever::exp(x)` of an array, not implemented yet), with a trait
  marking the costly operations and the choice made once per loop, not per element.
- Tested: `tests/mdarray/named.cpp` (a live formula, operands, copies, owned temporaries, indexing,
  closed axes and their broadcast, evaluation at each use) and the traits of the rules, flipped where
  S19 refused; the 21 tests of `mdarray` pass with Apple Clang 21 and the five rule and named tests
  with GCC 14.

## S34 — Integers of different signedness, on every arithmetic operator (2026-12-08)

The last part of S26's F1, implemented (`<lever/mdarray/expression.hpp>`, `<lever/mdarray/indexed.hpp>`):
the trap of C++'s usual arithmetic conversions — a signed and an unsigned integer whose common type is
unsigned, −1 + 0u — on `+ − × ÷` of arrays, expressions and the index notation, and on the compound
assignments of arrays.

- Two operands that are arrays, expressions or (in the index notation) axes, with such element
  types, are refused at compile time, with the rule as message
  (`integers_of_different_signedness_cast_one_with_lever_cast`): every element would need a check.
  Promoted types are no trap (`unsigned char` with `int` gives `int`). An axis is a family of signed
  positions: `u[i] * i` for an array of unsigned is refused too — cast one of them.
- A scalar of the other signedness adopts the element type of the operand it meets, when it fits: a
  narrow contract (`LEVER_PRE(fits_in<E>(x))`), checked once, where the expression is written.
  `counts + 1` adds a `std::size_t` 1, `ints * 5u` multiplies by the int 5 (−5, not 4294967291), and
  `counts + (−1)` violates the contract (the test `mdarray.signedness_enforce` terminates under
  enforce).
- Comparisons keep S22's rule (mathematical values, `−1 < 0u` holds); `where`, `min` and `max` keep
  theirs (no lossy common type).
- Tested: `tests/mdarray/signedness.cpp` (traits in both worlds, adopted values, compound assignment)
  with Apple Clang 21 and GCC 14.

**Not done, recorded**: the lifetime net N1 (`[[clang::lifetimebound]]`) is not applied — on the
forwarding parameters of the operators it would also warn when a temporary array is moved into an
expression, which owns it; it needs overloads by value category, a step of its own. N3 (the registry
of the checked mode) and the common subexpressions (6.2) remain.

## S35 — The elementary functions on arrays and in the index notation (2026-12-08)

S26's point 4 for the functions of `elementary`: `lever::exp`, `exp2`, `expm1`, `log`, `log2`, `log10`,
`log1p`, `sin`, `cos`, `tan`, `atan`, `pow` and `atan2` accept an array, a view, an expression or an
operand of the index notation (axes included), and give the pointwise image — an expression, lazy,
evaluated in the one loop of its statement: `a = lever::exp(x)` ≡ `a[i] = lever::exp(x[i])` ≡
`a[i] = lever::exp(x)[i]`, bit for bit (tested). One mechanism: `lever::vectorize` of a lambda that calls
the function on the elements, both worlds at once; the function on numbers is unchanged.

Placement: `<lever/elementary/mdarray.hpp>`, a header of its own included on purpose, as
`<lever/elementary/certified.hpp>`: `mdarray` (N2, the substrate) cannot include `elementary` (N3), and
`<lever/elementary.hpp>` does not make every user of the functions on numbers pay the arrays. The double
rule holds (N3 includes N2).

The special functions follow, in `<lever/special/mdarray.hpp>`: the same mechanism, the tag
`lever::approximate` passed through (`lever::erfc(x, lever::approximate)`; untagged, refused on arrays as
on numbers; `tests/special/mdarray.cpp`). Not yet: the common subexpressions (S33: now that a costly function applies to arrays, `exp(x) *
exp(x)` is the case to measure).

Tested: `tests/elementary/mdarray.cpp` (the three writings equal, binary functions with scalars on either
side, composition, a named formula, axes as values, a softmax) with Apple Clang 21 and GCC 14.

## S36 — How constructions compose; `quantity` over any number type, outside (2026-12-08, decided by the user)

**The rule.** Each construction of the library requires a structure of its argument, named by a
concept of `algebra`, and models a structure in return; two constructions compose when the structures
match, and a composition that does not is refused with its reason. The guarantee (exact, certified,
approximate, undecidable equality) is the number type's, and propagates upwards. Three families:

| Family | Requires of T | Gives | Examples |
|---|---|---|---|
| Constructions of rings | a ring (commutative for a field) | a ring: again a number | `complex<K>` = K[i], `polynomial<K>` = K[X], `certified<F>`, `modular` |
| Constructions of modules | a ring of scalars | a module (a vector space over a field): not a number | `vector<K, n>`, matrices, `mdarray<T, …>` |
| Quantities | a ring or a module | the same object, graded by its dimension | `quantity<T, U>` |

```cpp
vector<complex<rational>, 3>        // a module over the ring complex<rational>
complex<vector<double, 3>>          // refused: a vector is no ring, (a + bi)(c + di) needs a·c
polynomial<complex<real>>           // a ring over a ring
complex<certified<double>>          // a pair of balls: every result contains the true value
quantity<vector<double, 3>, …>      // a velocity: the unit applies to the whole vector
vector<quantity<double, …>, 3>      // refused: a quantity is no ring (m · m leaves the type)
```

- ℂⁿ and (ℝⁿ) ⊗ ℂ are isomorphic modules, but only "a vector of complex numbers" follows the
  definitions: the product of complex numbers needs a ring.
- **A quantity is outside, in one form only.** L_D ⊗ Kᴵ ≅ (L_D ⊗ K)ᴵ: allowing both writings would
  give one object two types. `mdarray<quantity<…>>` and `vector<quantity<…>>` are refused, with their
  reason; the arithmetic inside stays on plain numbers. Components of different units (the phase space
  (x, p)) form a product, not a vector: another type, later.
- **Alternatives set aside**: "a wrapper accepts any number type" (first wording: too coarse, it
  allows `complex<vector>`); both placements of quantities (two types for one object).

**Consequences.**

- `complex<K>` (the short map, validated by the user): over `rational` (ℚ(i), exact), `double`,
  `real` (equality three-valued; dividing by a z whose |z|² is not decided throws
  `lever::undecidable`), `certified<double>` (a pair of balls, as in the Arb library), `integer`
  (the Gaussian integers), `modular` (𝔽ₚ² when p ≡ 3 mod 4).
- `quantity` over any ring or module, the number type first (`quantity<T, U>`, as `complex<T>`,
  `vector<T, n>`, `mdarray<T, extents>` and `std::chrono::duration<Rep, Period>`): `3 * si::metre` is
  over `int`, `3.0 * si::metre` over `double`, and `quantity` does not need `rational`, which settles
  N5's budget (S27, point 4 revised: the default number type was the only reason for `rational`).
- The rest of `quantity` (units in the type, conversion factors, implicit conversions, dimensional
  analysis and systems of quantities, kinds) is issue #75; the expression engine shared by arrays and
  random variables is issue #74. Both after the presentation of 2026-12-08.

**Short map** (validated by the user, in this order, one step of the circuit each with its
documentation and example): `modular` (ℤ/nℤ, 𝔽ₚ), `polynomial` (K[X]), `complex` (above), matrices in
`linear` (K^{m×n}, exact Gaussian elimination: rank, determinant, inverse, solve, kernel).

## S37 — Common subexpressions, for the functions of the library (2026-12-08)

S33 measured a first form and postponed it: a test per element kept cheap loops from being vectorized
(×3.5). Now that the costly functions apply to arrays (S35), the form that pays:

- **Which subtrees.** Those that call a **pure** function: a functor of the library that says so
  (`using lever_pure = void;`: `elementary` and `special` on arrays). A function of the user is called
  at each occurrence, as written (it may count, draw or print), unless its type declares itself pure.
  Trees without a call keep their loop unchanged, vectorized: `x * 2 * (x * 2)` is merged by the
  compilers already.
- **When they are shared.** Chosen at compile time: a subtree type that occurs at least twice in the
  tree, at any depth (`exp(x) / (1 + exp(x))`), named expressions included (`e * e`). Confirmed once
  per statement, never per element: the occurrences read the same values — the same storage through
  the same mapping, the same scalars (a zero is never compared: −0 and +0 differ for some functions),
  the same named expression; two temporaries are not compared (O(n)). Otherwise computed as written.
- **How.** One slot per shared subtree, filled by its first occurrence for each element, read by the
  others. The values are the same bits as computed separately (tested).

Measured (−O2, 10⁶ doubles, `exp(x) * exp(x) + y`, ns per element): GCC 14 18.9 against 37.5 unshared
and 18.8 for `exp(x) + y`; Apple Clang 21 26 to 32 against 43 and 22; `exp(x) / (1 + exp(x))` and a
named `f * f` alike; cheap trees unchanged.

**Not yet**: the index notation (`c[i] = exp(x[i]) * exp(x[i])`: its evaluation has its own
context), reductions of whole arrays (`lever::sum(exp(x) * exp(x))`), twins among temporaries.

Tested: `tests/mdarray/common_subexpressions.cpp` (calls counted: twins at any depth, named
expressions, different operands, unmarked functions, scalars and zeros; the same bits for the
elementary functions) with Apple Clang 21 and GCC 14; the whole suite with Apple Clang 21.

## S38 — Positions and counts written into floating point (2026-12-08)

S26 (A.4) and F2 decided it, S29 left it: positions and counts are bounded by the lengths, so a
statement may write them into floating-point elements when every value is exact there.

- **Which expressions.** Those whose every node is a position or a count: an axis ([0, n − 1]), an
  integer constant, `+`, `−`, `×`, unary `−`, `lever::min`, `lever::max` of them, δ of integers ([0, 1]),
  and `lever::count[…](…)` ([0, N] for N terms, whatever it counts). A datum (an element of an array
  of integers) is no position: `v[i] = n[i] + i` stays refused, `lever::cast<double>(…)` writes it. A
  sum of positions has no length to run over (an axis gets its length from an array, which is data),
  so sums are not among them.
- **The check.** The range of the expression is computed from the lengths, once per statement, in
  `std::ptrdiff_t` with every overflow detected; the statement writes when it lies within ±2⁵³ (±2²⁴
  for float, the exact integers of the type; always for 64-bit significands). Otherwise: a narrow
  contract (`LEVER_PRE`), as the adoption of scalars (S34). Both targets: an element (`a[i] = i`) and a
  scalar (`double s = lever::count[i](x[i] > 0)`).
- **Alternative set aside**: a type of their own for the values of axes and counts (S29's note): it
  would change the value type every user sees (`i - j`, `a[i] * i`) for one rule; the range, computed
  from the tree, gives the same guarantee without it.

Tested: `tests/mdarray/positions_into_doubles.cpp` (positions, min/max, products, counts, constant
evaluation, the refusals), `tests/mdarray/positions_enforce.cpp` (10⁸ · i into floats terminates under
enforce) with Apple Clang 21 and GCC 14; the whole suite with Apple Clang 21.

## S39 — The lifetime net N1: the compilers told what an expression borrows (2026-12-08)

S26 (G) named the nets; S34 left N1 for a step of its own, since `lifetimebound` on the forwarding
parameters of the operators would also warn when a temporary is moved into an expression, which owns
it. The step:

- `<lever/core/lifetimebound.hpp>` (N0): `LEVER_LIFETIMEBOUND`, `[[clang::lifetimebound]]` or
  `[[msvc::lifetimebound]]` (its code analysis), empty elsewhere.
- **Overloads by what each operand is.** Every operator of whole arrays has one form per operand
  kind: a *held* operand — a named array or a named expression (an lvalue), borrowed by the result —
  carries the attribute; a temporary (moved in) and a scalar (copied) do not. Four forms for a binary
  operator, two for a unary one, chosen by mutually exclusive constraints. A named **view** is not
  held: it is a handle copied into the expression (`auto v = global.view(); return v * 2;` is fine).
- **Members that borrow**: `view()`, the index notation on a named array (`x[i]`) and on a named
  expression (`e[i]`).
- **What it catches** (Clang, tested): `return x + 1.0;`, `return -x;`, `return x < 1.0;`,
  `return x.view();` of a local `x`, a named expression of a local returned; silent on temporaries
  (`return vector(3) + 1.0;`). **What it misses**: a chain through the temporaries of the index
  notation (`return x[i] * 2.0;`: the attribute on a temporary would warn wrongly whenever it is moved
  in), parameters, aggregates, lambdas; GCC sees nothing. The functions (`lever::where`, `lever::exp` of
  an array, `vectorize`) are not covered yet: variadic, a form per combination.

Tested: `tests/mdarray/lifetime_returned.cpp`, a compile-fail test with Clang only (the build fails on
the returned borrow, the owned temporary passes); the whole suite with Apple Clang 21, the mdarray
tests with GCC 14.

## S40 — The lifetime net N3: AddressSanitizer, not a registry (2026-12-08, decided by the user)

S26 (G) planned a registry of live storages for the checked mode, consulted by expressions and views
before reading (a naive model: 250 ns per statement, 150 ns per array). It would be global state
shared between threads, which charter §4.8 excludes. **Decided: no registry.** The hole N1 leaves — an
expression named, then returned by value, borrowing a local array — is caught by AddressSanitizer
(heap-use-after-free), which the Verification variant already runs on every test, with every
toolchain that has it (MSVC included), with no cost outside it and no exception to the charter.

- Tested: `tests/mdarray/lifetime_sanitized.cpp`, registered only in builds under AddressSanitizer
  (`CMAKE_CXX_FLAGS` names it): the program must terminate with a heap-use-after-free report
  (verified locally with Apple Clang 21, `-fsanitize=address,undefined`).
- The nets of S26 are then: the compilers (N1, S39), constant evaluation (a dangling read is no
  constant expression), AddressSanitizer in the Verification variant (N3, here).
- Set aside: (a) the registry in the checked mode only, with a lock: an exception to §4.8 for a check
  that AddressSanitizer does more completely (any storage, not only the library's).

## S41 — The workflows reviewed: fewer, each pass whole (2026-12-08, decided by the user)

A background run failed on 2026-12-08 without any record (#85): the workflow token had dispatched
it, and the end of such a run starts no `workflow_run`. The same trap (a write of the workflow token
starts nothing) had caused release PR #12, #60 and, that evening, a `Closes #85` that closed
nothing. The review of every workflow that followed, decided with the user one question at a time:

1. **Converge.** Reconcile, Release, Background and the analysis at the end of a CI run become one
   workflow. A pass runs release, reconcile and background in that order (the release pull request
   is rebuilt before the reconciliation looks at it), after a push to the base, a dispatch, the
   closing of the last anomaly issue, every 15 minutes. One concurrency group for the passes (each
   reads the whole state: a pending pass replaced loses nothing); the end of a CI run and each
   anomaly issue keep their own job and group (an event must not be lost). Four workflows woke at
   the end of each CI run, two of them sleeping 60 s; one job does now.
2. **Daily.** Watch, the anomaly sweep, the matrix report and the identity check run in one daily
   workflow, one job each; the identity is checked daily rather than weekly (20 s, a lost
   permission seen within a day, no special day).
3. **Anomaly issues in Converge.** The check of an issue event (outsider commented, empty Cause or
   Action reopened) is a job of Converge; closing the last one starts the pass in the same run
   instead of dispatching the reconciliation (one dispatch by the workflow token fewer). Circuit
   stays apart: it runs a pull request's code, which never holds the app's key.
4. **A failed background run is an anomaly** (signal `main`). The base receives only green pull
   requests: a full run that fails there is a test the selection missed, a lost or slow machine, a
   changed environment (an image, a compiler) or an unstable test: a defect of the CI or a change
   it must record, even when the fix is in the code. A more precise signal of the same run (`lost`,
   `timeout`, `unstable`) wins; the `background` issues go. The release waits while main fails.
5. **Auto-merge enabled by the app**, in each pass of Converge (Circuit only dispatches it). The
   merge is then the app's: it emits its push (Converge no longer listens to the end of CI runs
   to catch merges, nor waits 60 s), deletes its branch (the reconciliation's deletion of merged
   branches goes) and runs its closing keywords.
6. **A test against the trap** (`ci/engine/tests/test_writer_guard.py`): it reads the scripts
   (`ast`) and the workflows, and refuses a triggering write (`pr create`, `pr merge`,
   `workflow run`, `run rerun`, `release create`, REST writes to dispatches, re-runs, branch
   updates, merges, releases, refs) outside `gh_write`, a push outside `git_push`, a `gh` call that
   does not name its command. An exception carries its reason; one no longer used fails.
7. **The unique jobs of the CI become one matrix job**, each job's content a script declared in
   `ci/adapters/cpp/jobs.yml`: one file to add a job, `ci.yml` without a name of the project,
   each job runnable locally. Each check opens its log group and reports its failure as an
   annotation. The plan job reads its timeout history in parallel (53 s → a few).
8. **The archive of incidents becomes an index**: one line per incident (date, title, what fixed
   it, issue); the issue keeps the details, git history the hand-written entries before issues.
   The detector's idempotency rests on the issues' markers, not on the archive.

Order of the pull requests: the guard (6), Converge (1, 3, 5), Daily (2), the signal `main` (4),
the lighter CI (7), the index (8). Workflows: nine before, four after (CI, Circuit, Converge,
Daily).

## S42 — Converge merges on green; no auto-merge, no reliance on the schedule (2026-12-08, decided by the user)

PR #93 stayed green, up to date and with auto-merge enabled for 35 minutes without merging (#94):
GitHub's auto-merge never fired, and nothing noticed. The only net was the pass of Converge on its
15-minute schedule, which GitHub mostly drops: the former Reconcile, scheduled every 15 minutes,
ran 7 times in two and a half days, and Converge not once in its first hour. S41 §5 rested on both.

A pull request becomes mergeable only at the end of a run of its CI: it turns green; a branch
behind is updated, which starts a run; a label fixing the rules re-runs the run. So the end of each
CI run (`workflow_run`, which GitHub delivers reliably) starts a pass of Converge, and its
reconciliation merges a pull request whose head's run is green and whose branch is up to date, as
the circuit's app, under the rule of `automerge.py`, pinned to the tested head
(`--match-head-commit`). GitHub's auto-merge is no longer used.

- Robust: one merge path, no third-party trigger to wait for; the merge follows the green verdict
  by seconds. Safe: the rules of `main` still refuse a merge that is not green or not up to date;
  the script cannot force one.
- Simpler: no auto-merge to enable or re-enable, no auto-merge events read; the `blocked` signal
  becomes "green, up to date, eligible for the automatic merge, not merged within
  `blocked_minutes`" (the daily sweep catches a pass that failed).
- To hold a pull request: a draft, or a label merged by hand (`release`, `watch`).
- The schedule of Converge stays, documented as a last resort GitHub does not guarantee.
- Set aside: re-arming GitHub's auto-merge after 60 s (two mechanisms, a wait on each green pull
  request); merging only on the schedule (an hour or more, as on #93).

## S43 — `modular`: ℤ/nℤ and the prime fields (2026-12-09, decided autonomously; reviewed and confirmed by the user on 2026-12-10)

First step of the short map (S36), issue #81. The user asked for the open issues to be done
autonomously; the five questions of the issue were settled here, each with its reason, for review.

1. **The modulus at compile time, one type**: `lever::modular<n>`, n a `std::uint64_t`, 1 ≤ n < 2⁶⁴.
   The ring is part of the type, as every structure of `algebra` is a property of a type (S2): the
   concepts and the conformance suites need `T(0)` and `T(1)` from an `int`, which a residue whose
   modulus is a run-time value cannot build (it does not know its ring). A run-time modulus (RSA,
   hashing with a modulus read at run time) needs the ring as a value — a structure object passed to
   the algorithms — which no domain has yet: postponed until one does, rather than a second type that
   would not be a ring for the concepts.
2. **Primality proven at compile time**: `lever_structure` is `field` exactly when `is_prime(n)`,
   evaluated by the compiler (Miller–Rabin with the twelve prime bases 2 to 37, a proof below
   3.3 · 10²⁴: Sorenson and Webster, *Math. Comp.* 86, 2017). Declared by the user: a wrong declaration
   would claim a field that is not one (charter §4.6, honest opt-in). Tested by a probabilistic test:
   not a proof. `is_prime` is public, `constexpr`, checked against SymPy's Baillie–PSW (another
   algorithm) on Carmichael numbers, strong pseudoprimes to bases 2 to 23 (3825123056546413051), and
   primes and products of primes near 2³² and 2⁶⁴.
3. **The canonical representative**, [0, n): `==` regular and free, `value()` the residue itself.
   Montgomery form is a faster multiplication for long chains of products (exponentiation), at the
   cost of a conversion in and out and of an odd modulus: an internal choice that can come later,
   measured, without changing the interface.
4. **Machine moduli only, any size of residue**: products in 128 bits on bigint's double words
   (`__uint128_t`, `_umul128`/`_udiv128`, or the portable version: S5), in one word when n ≤ 2³².
   Every machine integer and every `lever::integer` converts implicitly (the canonical map ℤ → ℤ/nℤ, a
   ring homomorphism: `a + 1`, `a == 1`); floating-point values are refused, as for `integer`.
   Moduli beyond 64 bits wait for a run-time modulus (point 1): `lever::integer` is no structural
   type, it cannot be a template argument.
5. **N3, M2, DEPENDS integer**: a number type of the stratum of numbers; the conversion from
   `lever::integer` and the Chinese remainders over it need `integer` (same stratum, declared).

**Division and units.** `/` exists in a field only; in a ring, `inverse(a)` for the units (`is_unit(a)`
⇔ gcd(a, n) = 1), by the extended Euclidean algorithm with its coefficients kept modulo n (they would
overflow a signed word when n > 2⁶³). The inverse of a non-unit, a division by zero, and a negative
power of a non-unit throw `lever::outside_domain` (charter §4.4, case 3, as `rational`'s 1/0). There is
no order: ℤ/nℤ is not an ordered ring.

**Chinese remainders.** `lever::crt` over `lever::integer`, for any moduli: a system has no solution
(`std::nullopt`) or one class modulo the lcm; moduli that are not coprime are solved, not refused
(`{3 mod 4, 5 mod 6}` is 11 mod 12). The result is an integer, so a product of moduli beyond 2⁶⁴ is
exact.

**An absent solution is a result; an operation outside its domain is an error** (settled at the
review, for the whole library, charter §4.4 case 3). A function that solves a problem — find x such
that… — returns `std::optional`: no solution is one of its answers, the type says so, and the work is
done once (`crt`, `solve`, the parsing of text). The operation of a structure applied outside its
domain — an operator or an inverse, which must give a value of the type — throws
`lever::outside_domain` (`rational(1)/0`, `inverse` of a non-unit or of a singular matrix). The compile
budget does not bend a public interface: when the cleaner one costs more, the budget is raised
(`<optional>` in `linear`, S46).

Set aside: a run-time modulus type now (no ring for the concepts, point 1); declaring primality
(point 2); `modular<p>` over `integer` moduli (not a template argument); `power` as the name (the
library says `pow`, as `integer` and `rational`); an implicit conversion of a residue back to an
integer (ℤ/nℤ → ℤ is no ring homomorphism: `value()` names the representative).

Tested: reference vectors of Python's int and SymPy (`tools/references/modular.py`): 694 operations
on 16 moduli (1, 2, 12, 2³², 2⁶³, 2⁶⁴ − 1, primes up to 2⁶⁴ − 59…), 398 primality verdicts, 40
systems of congruences; the conformance suites of fields and rings on 10 moduli, the zero ring
included, and Kⁿ over 𝔽₇ as a vector space; the refusal of floating-point values (compile-fail).

## S44 — `polynomial`: K[X] over a ring (2026-12-09, decided autonomously; reviewed by the user on 2026-12-10, point 2 changed)

Second step of the short map (S36), issue #82; the five questions of the issue, settled for review.

1. **Coefficients by increasing degree**, `P{1, 0, -2}` = 1 − 2X²: the index is the power (`p[k]` is
   the coefficient of Xᵏ), as in Σ aₖXᵏ, and the storage order, so a constant is `P{c}` and appending a
   higher term does not shift the others. The writing with X is also there:
   `auto const X = P::monomial(1); 1 - 2 * X * X`, every value of K converting to the constant
   polynomial (the canonical inclusion K ⊂ K[X]). Set aside: decreasing degree (the order of writing on
   paper, but `p[k]` would not be the coefficient of Xᵏ); a global `lever::X` (its type would not say
   over which ring).
2. **The degree of the zero polynomial is −∞** (changed at the review; first decided as a narrow
   contract p ≠ 0). `degree(p)` is total and returns an extended integer, ℕ ∪ {−∞}: a type of the
   library's vocabulary, which valuations (ord 0 = +∞) and the degrees of rational functions
   (ℤ ∪ {−∞}) will share. It compares with integers and adds (−∞ absorbs), so the Euclidean division
   stops by itself (`while (degree(r) >= degree(b))`: −∞ < deg b), `k <= degree(p)` runs no loop for 0,
   and deg(pq) = deg p + deg q holds for every p, q over an integral domain. The difference of two
   infinite values and the conversion of −∞ to an integer (`value()`, to index a coefficient) are
   narrow contracts: the contract stays where mathematics has one. `leading(p)` keeps its narrow
   contract p ≠ 0 (0 has no leading coefficient). The type is exactly ℕ ∪ {−∞}, named by its role,
   `lever::polynomial_degree` (`<lever/polynomial/degree.hpp>`), as `extended_nonnegative<K>` is
   exactly [0, +∞]: no value the degree never takes (no +∞, no negative integer); −∞ is the existing
   symbol, `-lever::sets::infinity`. Valuations (ℕ ∪ {+∞}) will have their own type; a common template
   when several such types share code (settled with the user). Set aside: the narrow contract on `degree` (the
   function is defined on all of K[X]); `std::optional` (no problem without a solution here, S43's
   rule); −1 (breaks deg(pq) = deg p + deg q silently); for the type, the extended integers ℤ ∪ {±∞}
   shared with valuations, and a template `extended<T>` (both admit values a degree never takes).
3. **Dense storage, a dynamic length**, a₀ first, without trailing zeros (equal polynomials, equal
   representations; `==` compares coefficients). A storage of the library's own (`new[]` in constant
   evaluation, as bigint's words, S32), not `<vector>`. Sparse polynomials (X¹⁰⁰⁰ + 1) and a maximal
   degree in the type are other types, for when an algorithm needs them.
4. **Over `double`: not yet.** `polynomial<K>` requires `lever::ring<K>`, and `double` is not one (S2):
   as for `vector<K, n>` over a field, a construction over approximate numbers needs a rule (which
   operations give the reference, which need `lever::approximate`, S27). The first construction that
   must decide is `complex<double>` (#83); the polynomials follow that rule.
5. **Schoolbook product**, O(m · n). Karatsuba pays from degrees of a few dozen, FFT over 𝔽ₚ from
   hundreds: measured when an algorithm needs them, an internal change.

**Level N4, stratum M3**: generic over the structures of `algebra`, it names no number type, as
`linear`. **Structure**: `ring` when K is a ring, `commutative_ring` when K is commutative; not a
field (X has no inverse); over a field, a Euclidean ring — `algebra` has no Euclidean structure yet,
so `divide` and `gcd` require `lever::field<K>`. The product keeps aᵢ on the left (K need not
commute) and normalizes (a ring may have zero divisors: 2X · 6X = 0 in ℤ/12ℤ[X]). The derivative
adds aₖ k times instead of converting k into K (k may exceed `int`, and 𝔽ₚ[X] gives (Xᵖ)′ = 0).
`gcd` is monic, gcd(0, 0) = 0. Evaluation at any ring that holds K (`A(c)` for c in K), so p(q) is the
composition, and matrices or complex numbers follow. `divide(a, b)` with b = 0 is a narrow contract,
as `div_euclid` of `integer`.

Tested: reference vectors of SymPy's Poly over ZZ, QQ and GF(p) (`tools/references/polynomial.py`);
the commutative ring suite over ℤ, ℚ, 𝔽₅, ℤ/12ℤ, 𝔽ₚ with p = 2⁶⁴ − 59, and ℤ[X][Y]; the contracts of
degree and divide.

## S45 — `complex`: K[i] over a ring or a number type (2026-12-09, decided autonomously; reviewed and confirmed by the user on 2026-12-10)

Third step of the short map (S36), issue #83, first part (the algebra; the elementary functions come
second). The questions of the issue, settled for review:

1. **Name and `std::complex`**: `lever::complex<K>`, the number type first as in S36; two parts in
   order, the layout of `std::complex`; explicit conversions both ways with any type that has
   `real()` and `imag()` (`<complex>` is not included: it costs every includer). Parts are read by the
   members `z.real()`, `z.imag()` only: free functions `real(z)` would hide the type `lever::real`.
2. **Branch cuts and signed zeros** of log and sqrt: with the elementary functions (second part).
3. **Division and |z| over `double`**: not approximate with a bound, but **the reference** (S27, an
   untagged operation gives the reference, and an operator cannot take a tag): each part of `z · w`,
   `z / w` and |z|² is the exact value correctly rounded. Products: two_product and fpa's correctly
   rounded sum (exact when no product underflows), exact rational arithmetic otherwise. Division:
   exact rational arithmetic, rounded once (≈ 1 µs; a faster correctly rounded path, or
   `divide(z, w, lever::approximate)` with a published bound, can come when measured). Overflow,
   underflow and subnormals come out right by construction. An exactly zero part takes the sign the
   textbook formula gives in IEEE arithmetic (+0 where it gives NaN: the sign of a NaN differs between
   processors). Infinite or NaN parts: the textbook formula, with the recovery of infinities of C's
   Annex G for the division. |z| itself (a square root) waits for the second part. Confirmed at the
   review: the operators keep the reference; the cost is an implementation defect, to be removed by a
   fast path with the same bits (double-double, a test of the rounding, the rational fallback only in
   the ambiguous cases: issue #105). `divide(z, w, lever::approximate)` only if measurement shows the
   fast path is not enough. **Done (2026-12-11, #105)**, over `double`: each part in double-double
   arithmetic with a bound on its error (the analysis's bound with a margin of 2⁵ or more: 2⁻¹⁰⁰ of
   the terms for a sum of two products, 2⁻⁹⁶ of the quotient), kept when every real within the bound
   rounds to the same double; the exact path otherwise (within about 2⁻⁹⁶ of a midpoint, results
   below 2⁻⁹⁰⁰ before scaling, subnormal results, parts 2¹⁰²² apart). Measured (Clang, x86-64, -O2,
   random operands in [−1, 1], minimum of six runs): `z * w` 687 ns → 55 ns, `z / w` 20 µs → 115 ns
   (the textbook quotient: 3 ns); with a hardware fma 53 ns and 107 ns. Tested against exact rational
   values on 11 600 operand pairs (the whole exponent range, cancellations, quotients at a midpoint or
   within 2⁻¹⁰⁰ of one, subnormal results) and by the decision's own boundaries at compile time (three
   mutations of the test of the rounding caught). `float` keeps the exact path.
4. **When −1 is a square in K** (𝔽₅: −1 = 2²): a commutative ring with zero divisors, not refused —
   K[X]/(X² + 1) is a ring for every K, (2 + i)(2 − i) = 0 there. A field is declared exactly when K
   is a field in which −1 is known not to be a square: a new property in `algebra`,
   `lever::minus_one_is_square<K>`, declared by the fields that know it (`rational`: no; `modular<p>`:
   p = 2 or p ≡ 1 mod 4, Euler's criterion), read by the concept `lever::minus_one_not_square<K>`. A
   field that declares nothing gives a commutative ring (no claim the library cannot back).
5. **Gaussian integers**: `complex<integer>` is the ring ℤ[i]; its Euclidean division and gcd belong
   to a number-theory domain, later.

**What K may be**: a copyable type with +, −, ·, and T(0), T(1) from `int` — the rings of `algebra`,
and also `float`, `double`, `certified<F>` and `real`, which are not rings (S2, S14, S17) and give
complex numbers with no declared structure and their own guarantee. Machine integers are refused
(they overflow: `complex<lever::integer>` is ℤ[i]); a vector or a quantity has no product in its type
and is refused (S36). This widens S36's "constructions of rings require a ring" for the number types
the short map names (`complex<double>`, `complex<real>`, `complex<certified<double>>`); polynomials
over `double` can follow the same rule later.

**Level N3, stratum M2, DEPENDS integer rational**: a number type (N3 Realizations), with
`certified<F>` as precedent of a number type generic over its parts; the correctly rounded division
over `double` needs `rational`. Its floating-point code is a protected region of fpa (charter §4.1),
tested a second time under Clang's undetectable options.

Tested: 400 reference vectors from Python's exact fractions rounded by CPython
(`tools/references/complex.py`): cancellations, underflow into the subnormals, overflow, signed zeros;
`complex<float>` against `lever::rational` rounded once; Annex G cases; the conformance suites of
fields (ℚ(i), 𝔽₇², 𝔽ₚ² for p = 2⁶¹ − 1) and of rings (ℤ[i], 𝔽₅[i], 𝔽₂[i]); enclosures and
computable parts; vectors and polynomials over ℚ(i).

## S46 — Matrices in `linear`: Kᵐˣⁿ, exact elimination (2026-12-09, decided autonomously; reviewed by the user on 2026-12-10, `solve` changed)

Fourth step of the short map (S36), issue #84; the five questions of the issue, settled for review.

1. **One type, `lever::matrix<K, m, n>`, each extent static or dynamic** (`lever::dynamic_extent`, the
   default: `lever::matrix<K>`), not an `mdarray` of rank 2 with algebra on top. A matrix is a linear
   map and its algebra (product, inverse, determinant) is not the pointwise algebra of Kᴵ that
   `mdarray`'s operators implement (S26); one type with both meanings of `*` would have to choose.
   Static and dynamic extents in one template, as `mdarray`'s extents: kernels and images have a
   dimension known only at run time (n × dim ker a), so the results of a static matrix mix both.
   Storage: a built-in array for static extents (as `vector`, S8), the library's buffer otherwise (now
   `lever::detail::buffer` in `core`, shared with `polynomial`).
2. **`a * b` is the matrix product**, on its own type; `mdarray`'s `*` stays pointwise. Two types, two
   products: the reader of `a * b` knows which from the types. `matrix(c)` is c times the identity,
   explicit (a scalar is no matrix: `a + 1` is refused).
3. **Gauss–Jordan over a field, exact**: the first nonzero entry of a column as pivot (no pivoting for
   size: K is exact), one reduced row echelon form behind `rref`, `rank`, `det`, `inverse`, `solve`,
   `kernel`, `image`. Over ℚ the sizes of the entries stay polynomial in the input (Edmonds), as
   `rational` normalizes its fractions; Bareiss's fraction-free elimination pays over ℤ (no fractions
   at all), which is point 5; modular methods (CRT over several primes) are faster for big integer
   matrices: later, measured.
4. **Over `double`: not yet**, as `vector<K, n>` (K a field, S8) and `polynomial` (S44): approximate
   elimination needs the tag and a published bound (partial pivoting, backward stability), decided with
   the rule for approximate numbers in constructions (S45 opened it for `complex`).
5. **Rings that are not fields** (Smith and Hermite forms over ℤ, Bareiss's determinant): later, with
   a structure for Euclidean domains in `algebra`.

**Structure.** The square static matrices declare a new structure of `algebra`, `algebra_over<K>`: a
ring and a vector space over K whose multiplications are compatible, k(ab) = (ka)b = a(kb) (an
associative unital algebra; the tag derives from both `ring` and `vector_space<K>`, so each concept
holds), checked by a new suite, `check_algebra_over`. Rectangular static matrices are a vector space.
Matrices with a run-time extent declare nothing: the type has no zero of a known size.

**Shapes and errors.** Static extents that do not fit are refused at compile time; run-time ones
throw `lever::shape_mismatch`, as `mdarray`'s arrays (charter §4.4, case 3) — the exception and
`lever::dynamic_extent` move from `mdarray` to `<lever/core/shape.hpp>`, shared. `a[i, j]`, the shape
of a list of rows and the squareness of `det` at run time are narrow contracts; `inverse` of a singular
matrix throws `lever::outside_domain` (an operation outside its domain). `solve` returns
`std::optional`, empty when the system has no solution (changed at the review, by S43's rule: an
absent solution is a result; one elimination, not two). It was first an exception with
`solvable(a, b)` beside it, to spare `<optional>` (279 M instructions of compile time, GCC 14) from
`linear`'s budget: the budget does not bend a public interface, it is raised. `<utility>` (200 M) left
the shared buffer, an internal saving.

**Matrices and arrays** stay two types: confirmed at the review, the matrix is the definition, an
element of L(Kⁿ, Kᵐ). The bridges — a matrix from an array of rank 2, a matrix seen as an array
without copy for the pointwise operations — are issue #106.

Tested: reference vectors of SymPy over QQ, GF(7) and GF(2⁶¹ − 1) (`tools/references/matrices.py`):
108 matrices from 0 × 0 to 7 × 7, of every rank — rank, reduced form, determinant, inverse, kernel,
image, solutions or none, products; the algebra suite on ℚ²ˣ², ℚ³ˣ³, 𝔽₇³ˣ³, the vector space suite on
ℚ²ˣ³; shapes refused at compile time and at run time; the contract of a[i, j].

## S47 — `quantity<T, U>`: the unit in the type, exact magnitudes, exact conversions (2026-12-09, decided autonomously; reviewed by the user on 2026-12-10, two additions)

Issue #75; S36 had settled the number type first and the quantity outside. The six questions of the
issue, settled for review:

1. **The unit in the type**, as `std::chrono::duration<Rep, Period>`: `quantity<T, U>`, U a unit
   constant (`si::kilometre`), whose type carries a dimension and a **magnitude**, its exact factor to
   the coherent SI unit. `3 * kilometre` is a `quantity<int, kilometre>`; `q.value()` is the number of
   units of the type (the unit is in the type: no ambiguity left, S9's "a value only through a unit"
   is no longer needed), `q.in(u)` the number in another unit. Units are values (`unit_value`:
   dimension and magnitude), so `kilo * metre` and `kilometre` are the same unit and the same type.
2. **Magnitudes c · 10ᵉ · πᵏ**, c a compile-time `ratio`: exact for every unit of the SI's tables
   (the electronvolt, 1.602176634 · 10⁻¹⁹, does not fit a ratio of 64-bit integers, it fits with the
   power of ten), and for the degree, π/180. Normalized (the denominator of c coprime with 10, its
   numerator not a multiple of 10), so equal magnitudes are equal template arguments. A factor with π
   applies exactly to no exact type (π ∉ ℚ); over floating-point types it is an approximate
   conversion, asked for by `lever::approximate` (S27). The general form of mp-units (a product of
   prime powers and irrationals) is set aside until a unit needs it.
3. **Implicit conversions are the exact ones; the others are explicit** (rule F2 of S26, chrono's
   rule): an integer factor for an integer type (km → m), any rational factor for a field (`rational`:
   m → km too), for `float` and `double` an integer factor or the inverse of one up to 2⁵³ — one
   correctly rounded multiplication or division, the reference (S27); never a factor with π. The value
   type converts by the exact rule of S29 (int into double, not double into int). Otherwise
   `lever::cast<U>(q)`: over integers the exact value truncated toward zero, over fields exact, and
   over floating-point types with any factor `lever::cast<U>(q, lever::approximate)`: the factor is
   computed in double-double arithmetic and rounded once, then one multiplication: within 2 ulps
   (relative error below 2⁻⁵²(1 + 2⁻⁴⁰)). A warning for inexact conversions is set aside: not portable,
   and an error under `-Werror`.
4. **Dimensional analysis from the units**: the dimension follows from the unit, so `km + mile` would
   be checked without naming SI units; the dimensions stay those of the ISQ (seven base quantities).
   Other systems of quantities (Gaussian CGS with its rational exponents, natural units where c = ħ =
   1) need dimensions of their own: a parameter later, when a domain of physics asks for one.
5. **Kinds of quantities**: not yet. The hertz and the becquerel are one unit here, as the joule and
   the newton metre; ISQ's kinds (frequency against activity) need a kind in the type and rules for
   their products: later, with the physics that needs them.
6. **The compile budget of N5**: 224.2 M instructions (GCC 14, budget 320 M). Measured on the way:
   `<compare>` alone costs 146 M and `<limits>` 86 M, so the order is written as four relations and the
   digits of machine numbers without `<limits>`; the derived units are written by their dimensions
   (tested against their definitions as products of base units), since products of units instantiate
   templates (190 M for the SI's tables).

**Mixed units** add, subtract and compare in their **common unit**, the gcd of the magnitudes (km + m
in metres, h + min in minutes), the value types combined by their own operation (`int + rational` is a
`rational`); units with different powers of π have no common exact unit (degrees and radians do not
add: convert one first). Products and quotients multiply units; `pow<k>` takes integer k (a root
stays refused, √2 ∉ ℚ). Quantities of one unit over a field form a line over it (`vector_space`, by
opt-in, conformance suite). The SI's content grows to its tables 2, 4, 7 (yocto to yotta; the prefixes
of 2022 wait for an edition that holds them) and 8 (the exact ones: not the dalton, which is
measured).

**At the review.** The unit in the type is confirmed: it is the only exact choice (a quantity stored
in the coherent unit converts on every construction, rounds 0.1 mile and overflows `int` with a
light-year). Two additions: a concept for functions that take any unit of a dimension and any number
type, `lever::quantity_of<D>` (`void f(lever::quantity_of<lever::si::length> auto d)`; the name may
change with its implementation); and the order back as `<=>` (S43's rule: the compile budget does not
bend a public interface; `<compare>` is 146 M, the budget of N5 is raised).

Set aside: a run-time unit (dimension and factor checked at run time: the errors move from the
compiler to the user); a dimension in the type with the value in the coherent unit (above); a default
number type (S27 point 4 had chosen `rational` for `3 * si::metre`;
S36 replaced it by the scalar's own type).

## S48 — One model for arrays and random variables: shared operations, evaluation per family (2026-12-09, decided autonomously; reviewed by the user on 2026-12-10, one addition)

Issue #74. S26 (G) settled one model, a computation on families: an array is a family indexed by
positions, a random variable a family indexed by outcomes. The six questions of the issue:

1. **What is shared: the operations, not the trees.** The vocabulary — the arithmetic, the functions
   of the library as pure functors (`using lever_pure = void`, S37), the comparisons giving a family of
   truth values (a mask, an event), `&&`, `||`, `!`, `where`, `cast`, the signedness and exact
   conversion rules — is the same for both families; each family keeps its own tree and evaluation.
   An array's expression is a loop over positions with shapes, strides, aliasing checks, forced
   vectorization and common subexpressions per statement; a variable's is a call at an outcome, with
   its space checked. A single node type for both would carry the array's machinery into every
   variable (and `mdarray`'s 500 M instructions into `probability`'s compile time) for a tree that
   evaluates differently; what diverged in the issue's table were the operations, and those are now
   the same. This step: the elementary functions, comparisons, events, `where` and `cast` on variables
   (`<lever/probability/functions.hpp>`).
2. **Variables are copied into expressions, arrays borrowed.** A variable holds no data: its law, its
   identity and its space; a copy is the same map (same identity, same values at every ω), so copying
   costs nothing and outlives nothing but the space. Arrays are borrowed because copying them copies
   their data (S33). The lifetime nets N1–N5 stay for arrays; a variable needs only its space, which an
   expression points to (the contract `w.of() == space_` catches a foreign outcome).
3. **Events are variables of truth values**: `X > 0` is {ω : X(ω) > 0}, combined by `&&`, `||`, `!`;
   `==` stays the identity of two variables, as `==` of two arrays is their equality (S22). A
   reduction over Ω is an expectation: `mean(X, g, n, lever::approximate)`, a Monte Carlo estimate (the
   tag: its error is statistical, S27), over the outcomes `g.substream(0)` to `g.substream(n − 1)`,
   summed exactly (fpa's long accumulator) and rounded once, then divided by n — the same bits in any
   order and on any number of threads (charter R1, R2); P(A) is the mean of the event. Exact
   probabilities when the law allows them (P(X > 0) for a law with an exact cdf) come with the laws'
   exact cdfs.
4. **Mixed families** (an array of variables, `x[i] + X`): refused for now — they are families on
   positions × Ω, a third index set; a random array is a variable whose values are arrays, which the
   value types of variables (machine numbers) do not hold yet.
5. **Common subexpressions**: not needed for variables in the same way — a variable has the same value
   at every occurrence by construction (R2), so sharing saves only the cost of a second draw; measured
   when a law's draw is costly enough to matter.
6. **Cost**: `probability` (N3) adds `<lever/probability/functions.hpp>` and fpa's accumulator; it was
   1.49 G instructions, 1.51 G with them (GCC 14; N3: 2.9 G).

**At the review.** Confirmed, with the event {X = x} completed as for arrays (S22): `X == Y` stays the
equality of two maps (a `bool`, variables stay regular), and the events of equality are named,
`lever::equal(N, 3)` and `lever::not_equal(N, 3)` — missing from this step, so P(N = 3) could not be
written. `N == 3` stays refused at compile time. Set aside: `==` giving an event against a constant
(its meaning would depend on the operand's type); every comparison an event with the identity named
`same(X, Y)` (variables no longer regular, contrary to S22). Mixed families (point 4) are wanted in the
long run — the library is meant for combining its concepts, arrays with probabilities and others — but
much later, each mixture by its own decision.

Set aside: one template of nodes for both families (above); a `lever::probability::P(A)` distinct from
the mean (the mean of an indicator is the probability, one function suffices); the special functions
on variables (they need the tag at evaluation, as their laws: with the exact probabilities).

Tested: at 1000 outcomes, every function, comparison, event, `where` and `cast` equals the operation on
the values, bit for bit; the means of P(X > 0), E[max(X, 0)] and E[N] within five standard errors; the
same mean from the same generator; refusals at compile time; and the same under Clang's undetectable
options (the protected region of fpa).

## S49 — The elementary functions on complex numbers over double (2026-12-09, decided autonomously; reviewed and confirmed by the user on 2026-12-10)

Second part of issue #83 (S45 left the functions). The remaining questions of the issue:

- **Where**: `<lever/elementary/complex.hpp>`, a header of `elementary` included on purpose (as
  `<lever/elementary/certified.hpp>`): `complex` is in M2 and cannot include `elementary` (M4, a higher
  stratum, charter §5.1); `elementary` includes `complex`, a lower stratum.
- **Guarantees** (S27): `arg(z)` is atan2, correctly rounded: the reference, untagged. `abs`, `exp`,
  `log` and `sqrt` have no correctly rounded version yet, so the untagged calls are refused at compile
  time (a deleted overload naming the rule) and `lever::approximate` gives each part within a bound in
  ulps of its exact value, measured against mpmath at 200 bits on 400 points (axes, |z| near 1, the
  whole exponent range, e^a near its overflow): abs 1.5 (measured 0.73), exp 3 and 5 when e^a overflows
  but the parts do not (2.1), log 3 (0.96), sqrt 3 (1.12) — the same bits under GCC and Clang, with and
  without FMA and Clang's undetectable options (a protected region of fpa).
- **Algorithms**: |z| = √(a² + b²) with the sum computed exactly (fpa's long accumulator), rounded
  once, the parts scaled by 2^±600 so that the squares stay in range; e^z = e^a (cos b + i sin b) from
  the correctly rounded exp, cos and sin, with e^(a/2) twice when e^a overflows; log |z| = ½ log1p(a² +
  b² − 1) near |z| = 1 (the argument exact, then rounded once: no cancellation), ½ log(s) + k log 2
  elsewhere; √z by Kahan's formulation of Annex G's algorithm, t = √((|z| + |a|)/2), then b/(2t),
  scaled by 4^±j.
- **Branch cuts and signed zeros** (question 2 of the issue): those of C's Annex G — log and sqrt cut
  along the negative real axis, the side named by the sign of the imaginary zero (log(−1 ± 0i) = ±πi,
  sqrt(−4 ± 0i) = ±2i); exp(a ± 0i) = e^a ± 0i and √(a ± 0i) = √a ± 0i exactly; Annex G's infinities
  for exp and sqrt; the textbook formulas in IEEE arithmetic for the other non-finite parts.
  Confirmed at the review, for floating-point parts only: IEEE's −0 is not mathematics' 0, it stands
  for a value that is zero or negative and too small to be represented, and Annex G is the principal
  determination applied to that value, extended by continuity from each side of the cut (W. Kahan,
  "Branch Cuts for Complex Elementary Functions, or Much Ado About Nothing's Sign Bit", in *The State
  of the Art in Numerical Analysis*, Clarendon Press, 1987). On exact parts (`complex<rational>`, the
  computable complex numbers to come) there is no signed zero: the functions follow the principal
  determination, Im log z ∈ ]−π, π]. Set aside: the strict principal determination on floating-point
  parts (log(−1 − 0i) = iπ: it discards what the sign carries, and a part of −10⁻³⁰⁰ that underflows to
  −0 would jump across the cut).

**Not yet**: the trigonometric functions and pow (pow(z, w) = e^(w log z) amplifies the error of
log z by |w|: it needs its own analysis), `complex<float>`, and the functions on certified and
computable complex numbers (from the functions of `certified` and `real` on the parts, with their own
cuts); a correctly rounded `abs` (the hypotenuse: the exact sum is there, the rounding of its square
root needs the midpoint tests of fpa's sqrt on a sum of four terms).

## S50 — The matrix report: a `report` label, one count per release cycle (2026-12-11, with the user)

Issue #49, the table of unique failures per configuration (charter §7.3), had no label: a standing
measurement read as an open task (`ci-anomaly` #112). It is not a platform watch (`watch`: the
provider's changes, acted on by the user's decision), so it gets its own label, **`report`** — a
standing measurement kept up to date by the CI, evidence for the user's decisions — ensured and
applied by `ci/engine/matrix_report.py` on every update.

**One count per release cycle** (the user's request): the table counts the CI runs since the latest
published release (at most the 300 most recent), so a release starts it afresh. The first report after
a release keeps the closed cycle's table as a comment, so the evidence of each cycle stays readable;
the body records the release it counts from (a hidden marker). The reset happens at the daily report
that follows the release. Set aside: emptying the table without keeping it (the evidence for dropping
a configuration accumulates over cycles); a reset triggered by the release job itself (the daily run
is enough, and the release job stays a release).

Revised on 2026-12-11, with the user (#143): the report waited for the Daily, whose schedule GitHub
ran 13 to 15 hours late, then not at all on 2026-12-11; the issue still counted from v0.3.0 after
v0.4.0, and missed the timeout of #140. Now kept up to date by events (`.github/workflows/report.yml`):
at the end of each CI run that run is added to counts kept in the issue (a hidden data marker, an
idempotent increment: one or two API calls, where a full recount after each run would cost up to 300
and approach the token's hourly limit), at each published release a full recount starts the new
cycle; the Daily recounts everything, a fallback. Two defects of the count fixed on the way: every
attempt counts (the latest attempt alone hid the failure a re-run followed) and a job stopped at its
time limit counts as a failure (the provider reports it `cancelled`; the annotation of the anomaly
detector tells it apart from a run superseded); the copies of the jobs a re-run did not run again are
left out. A third, found on the first update: the API's filter `status=completed` lags behind (a run
completed minutes earlier was left out); the status is filtered by the script.


## S51 — Matrices and arrays: protocols instead of bridge headers (2026-12-11, with the user)

Issue #106 (S46 kept matrices and arrays two types; the ways between them were missing). Decided with
the user, one question at a time:

1. **Two forms, each saying what it does.** Array → matrix is a copy into a type that owns its
   entries: an explicit constructor, `lever::matrix m(x)`, the element type and the static extents
   deduced. Matrix → array is a look at the same entries: `lever::as_mdarray(a)`, a view (the prefix
   `as_` says no copy, as `std::as_bytes`; `as_array` set aside: `std::array` and built-in arrays).
2. **Writable unless const**: the view's constness is the matrix's, as for every view; the nets of
   aliasing of `mdarray` apply unchanged, the operation sees an ordinary `mdarray_view`.
3. **No bridge header** (the user's question: can the bridges be included automatically when both
   sides are?). Detecting both sides with macros was set aside: when the lower domain (`mdarray`, N2)
   comes second, it would have to include a header of a higher level (N4), against charter §5 and the
   Architecture job; the higher side alone would make the result depend on the order of the includes;
   and translation units would differ silently. Instead, **each domain reads a protocol defined below
   both**:
   - `matrix` has an explicit constructor from any family of rank 2 with the interface of
     `std::mdspan` (`rank()`, `static_extent(r)`, `extent(r)`, `x[i, j]`): `lever::mdarray`, a view,
     `std::mdspan` — defined in `matrix.hpp`, which includes nothing of `mdarray`. Static extents that
     differ are refused at compile time; a run-time one that differs from a static one throws
     `lever::shape_mismatch`.
   - `lever::contiguous_row_major<T>` (`<lever/core/shape.hpp>`, beside `dynamic_extent` and
     `shape_mismatch`): a type that declares `static constexpr bool lever_row_major = true;` and offers
     `rank()`, `static_extent(r)`, `extent(r)` and `data()` promises its elements row by row from
     `data()` — an honest opt-in (charter §4.6). `lever::as_mdarray` (`<lever/mdarray/view.hpp>`) views
     any such type; `lever::matrix` declares it. A temporary is refused (its elements die with it).

   With the headers of the two domains, in any order, both ways work; a type of the user that adopts
   the protocol is seen as an array without a change to `mdarray`. Cost: none measurable (`core`
   72.2 M, `mdarray` 502.6 M, `linear` 363.9 M instructions, GCC 14).

The existing bridge headers (`<lever/elementary/mdarray.hpp>`, `<lever/elementary/complex.hpp>`,
`<lever/elementary/certified.hpp>`) are examined in the same light separately (issue #116); if
protocols hold there too, the user considers making "protocols, not bridge headers" a rule of the
charter.

Tested (`tests/linear/matrix_mdarray.cpp`, the headers of `linear` first on purpose): both ways at
compile time and at run time, static and run-time extents, `std::mdspan` where the standard library
has it, writing through the view, the read-only view of a const matrix, the refusals (a temporary,
static extents that differ, another rank, an implicit conversion).

## S52 — Conflicts of names: a public name never moves for a compiler's warning (2026-12-11, with the user)

MSVC broke the CI seven times on C4459, a local name that hides a variable of an enclosing namespace
(`sum`, `all`, `one`…), which GCC and Clang do not report in template bodies; GCC's `-Wshadow` had
refused the free functions `real(z)` and `imag(z)` beside the type `lever::real`. The user does not
want the public interface to bend for one compiler. The rule, with the user's refinement that it
depends on which names conflict:

1. **A public name against an internal one** (a local, a parameter, a name of `detail`): the internal
   one is renamed. Never the public name, never a silenced warning: renaming an internal name costs
   nothing, and the headers stay clean for users who compile with `/W4 /WX` or `-Wshadow -Werror`.
2. **Two internal names**: either is renamed.
3. **Two public names** of different kinds under one name: not a matter of warnings but of design,
   decided by the user. `real(z)` beside the type `lever::real` was a real trap: under `using namespace
   lever`, ordinary lookup finds the type, which turns off lookup by argument, and `real(z)` constructs
   a `lever::real` from z. Silencing the warning would have left the trap in the interface.

Applied to the past, both concessions stay (the status quo, confirmed by the user): the members
`z.real()` and `z.imag()` alone (case 3, the trap above), and `lever::si::one` (every other unit is in
`lever::si`: the unit one is an SI unit like the others).

**Automated, for the three cases** (the user's question: why only the first?): the Names job
(`ci/project/names.py`, `ci/project/jobs/names.sh`, on the host runner) parses every public header
with a pinned libclang (18.1.1) and Clang 18's built-in headers, and reports a local that hides a
variable of an enclosing namespace (cases 1 and 2: rename it) and two kinds under one name in one
namespace (case 3: a question for the user, whose decision is declared in `ci/project/names.yml`).
A local that hides a type is legal and silent on every compiler of the CI (MSVC compiles
`headers_together.cpp` without a word on such names): not reported. Its first run found one latent
case, a local `sum` in `lever::probability::mean` that hides the reducer `lever::sum` (renamed
`total`); reintroducing the past breakages — the local `all`, `lever::one` at the namespace's scope,
a free `real(z)` — each fails the job, the second with the thirteen locals it would hide.

## S53 — No bridge header: functions on families, complex numbers, enclosures, reals and constants (2026-12-11, with the user)

Issue #116, after S51. Six headers had to be included on purpose beside two domains:
`<lever/elementary/mdarray.hpp>`, `<lever/special/mdarray.hpp>` (the functions on arrays),
`<lever/elementary/complex.hpp>`, `<lever/elementary/certified.hpp>`, `<lever/elementary/real.hpp>`
and `<lever/elementary/constants.hpp>` — even `lever::numbers::pi_v<double>` needed the last, which
pulled `certified` for everyone. And `<lever/probability/functions.hpp>` defined the same functions
again, one by one, for random variables. Decided with the user, one question at a time; the
principle: each thing lives where everything it needs is, and two domains that must read each other
do so through a protocol defined below both, never through a bridge header.

1. **Functions on families: the protocol `lever_map`** (`<lever/core/pointwise.hpp>`). A family — an
   array, a view, an expression, an axis of `mdarray`; a random variable — defines `lever_map(f, x…)`,
   found by argument-dependent lookup at instantiation (so the order of the includes does not matter):
   the image of the family by the pure functor f (S37), evaluated the family's way. `elementary` and
   `special` give each of their functions one generic overload, for any argument with which
   `lever_map` applies; their functors are the existing ones, those of `special` marked as approximate
   (a random variable refuses them until the tag can reach its evaluation, S48). One definition per
   function for every family; a type of the user that defines `lever_map` receives every function of
   the library.
2. **Functions on complex numbers: a protocol** in `core`. `complex<K>` declares that it is a complex
   number (its parts, `real()`, `imag()`, construction from two parts); `elementary` defines its
   functions for any type that declares it, by the type of its parts, without including
   `complex.hpp` (`complex` is M2, `elementary` M4; including it in `elementary` would make every user
   of `lever::exp(double)` compile `rational`). Ready for the rest of #102 (`complex<float>`,
   enclosures, reals). `std::complex` declares nothing: not included unless decided one day.
3. **Functions on enclosures: a protocol** in `core`. They use only the bounds of `certified<F>`
   (`lower()`, `upper()`) and the functions of `elementary` on `F` rounded both ways: `elementary`
   defines them for any type that declares the protocol of enclosures.
4. **Functions on reals: in `real`**. Their kernels compute on the balls of `real` and use nothing of
   `elementary` (series in arbitrary precision): they move to the domain `real`, and
   `<lever/real.hpp>` gives `lever::exp(x)` for a real x by itself, as `std::complex` comes with its
   `exp`. A protocol would have made `elementary` include the arithmetic of balls (about 1 G
   instructions more for every user).
5. **Constants: `<lever/numbers.hpp>`**, a small domain of the substrate (N2): the catalogue
   (`pi_v`, `e_v`, `ln2_v`…, the names of `<numbers>`) with the values in `float` and `double` (a
   table of correct roundings, which needs nothing else). Each other type brings its own: `pi_v` of
   `certified<F>` is specialized in `certified`, of `real` in `real`. `lever::numbers::pi_v<T>` works
   for every T as soon as T is declared; `elementary`, `certified` and `real` include
   `<lever/numbers.hpp>`.

Set aside: detecting both sides of a bridge to include it (S51: a lower level would include a higher
one, or the order of the includes would matter); bridge headers better named (still to be included by
hand); `<lever/elementary.hpp>` including `certified`, `real` and `complex` (every user of the
functions on double would compile almost the whole library, from 0.8 to about 2 G instructions, and
`pi_v<double>` would still need it).

Implemented in five pull requests, each removing its bridge headers (labelled `breaking`). If the
protocols hold, the user considers a rule of the charter: protocols, not bridge headers.

Done (2026-12-11): pull requests #120 to #124, issue #116 closed; no bridge header remains, the only
headers outside the umbrellas of the domains are the internal ones of `core`, which define the
protocols. The protocols held: the rule enters the charter, §5.2 item 6, its text decided with the
user.

## S54 — The trigonometric and hyperbolic functions on complex numbers over double (2026-12-11, with the user)

Issue #102, first part. The user chose the whole of C's `<complex>` (Annex G): `sin`, `cos`, `tan`,
`sinh`, `cosh`, `tanh` and the six inverses `asin`, `acos`, `atan`, `asinh`, `acosh`, `atanh`, rather
than the six direct functions the issue named, so that a user of `std::complex` finds every function.
Set aside: the direct functions only (the inverses waiting for their own issue).

- **Guarantee** (S27, S49): asked for with `lever::approximate`, each part within a published bound
  measured against mpmath (5 000 points, then the reference vectors): sin, cos, sinh, cosh 3 ulps (5
  beyond 709, where the parts come from e^(|a|/2) twice, as exp), tan and tanh 5, asin, acos, asinh,
  acosh 5, atan and atanh 3; the untagged calls refused (deleted overloads naming the rule).
- **Algorithms**: sinh z = sinh a cos b + i cosh a sin b from the correctly rounded real functions;
  tanh by Kahan's formulation (β = 1 + t², ρ = cosh a), its sums 1 + s² + (ts)² and s + (ts) t exact
  then rounded once; asin, acos and acosh by Kahan's formulas from the principal square roots of z ± 1
  and 1 ± z (the square roots carry the cuts and signed zeros), the real and imaginary parts of their
  products exact then rounded once; atanh = ±¼ log1p(4|a|/((1 − |a|)² + b²)) + i ½ atan2(2b, 1 − a² −
  b²), the sums exact; sin z = −i sinh(iz), cos z = cosh(iz), tan z = −i tanh(iz), asinh z = −i asin(iz),
  atan z = −i atanh(iz) (Annex G's own definitions); beyond |z| = 2^500 the asymptotic forms (asin z =
  atan2(a, |b|) ± i log 2|z|, …) within 2^−1000.
- **Cuts and signed zeros**: S49's rule (Annex G, each side continuous, the sign of a zero naming the
  side): asin, acos, atanh along the real axis beyond ±1, acosh below 1, asinh and atan along the
  imaginary axis beyond ±i; atanh(±1 ± 0i) = ±∞ ± 0i (its poles, Annex G).
- **Where**: `<lever/elementary/complex.hpp>`, on any type of the protocol of complex numbers over
  double (S53); the square root on parts is shared inside `elementary` (no `lever::complex` there).

Next in #102: `pow`, `complex<float>`, a correctly rounded `abs`, the certified and computable complex
numbers, each with its question where a choice is the user's.

## S55 — Powers of complex numbers: the type of the exponent decides (2026-12-11, with the user; its autonomous points reviewed on 2026-12-11, two changed)

Issue #102, second part. z^w = e^(w log z) carries the error of log z multiplied by |w|, and its angle
w arg z is never exact: no bound in ulps of each part can hold near the zeros of a part (pow(i, 2) would
be −1 + 1.2·10⁻³²i), and the exact values would not be exact. For an integer exponent, z^n is a
polynomial in the parts with integer coefficients: computable exactly. The user chose (d) over (b)
(e^(w log z) in double-double for every exponent, the integer power only over exact parts) and (c) (an
integer power beside it, with its own bound):

| call | algorithm | guarantee |
|---|---|---|
| `pow(z, n)`, n a machine integer, over double | Ziv: double-double, then exact | each part correctly rounded, untagged |
| `pow(z, x)`, x a double with an integer value | the same as for n | the same bits as `pow(z, n)` |
| `pow(z, w)`, `pow(z, x)` otherwise | e^(w log z) in double-double | `lever::approximate`, a published bound |
| over exact parts (`complex<integer>`, `complex<rational>`…) | binary exponentiation | exact |

- **`pow(z, n)` over double** (`<lever/elementary/complex_power.hpp>`): z^|n| by repeated squaring in
  double-double complex arithmetic (each product within 2^−99 of the modulus), decided by the rounding
  test; otherwise the same on (X + iY) 2^e with X, Y bigint naturals of P bits, P doubling until decided
  — exact while no truncation drops a bit, so exact values and midpoints (ties to even) are decided; a
  negative n by 1/z^|n|, an integer division. A part is zero only on the axes and the diagonals (z^n real
  makes z/z̄ a root of unity of ℚ(i)): those are the power of a real, placed. Measured: 12 000 random
  powers and 900 midpoints against Python's fractions, all exact.
- **Reviewed with the user**: the sign of a zero part is that of the first-order term of the side the
  zero names ((a ± 0i)^n = a^n ± i n a^(n−1) 0, as S49's continuity: (−2 + 0i)² = 4 − 0i), +0 on a
  diagonal — confirmed, against always +0 (the wrong side for a log afterwards) and the signs of the
  IEEE products (an order of computation, no definition). The limits where they exist (changed): 0^n =
  +0 + 0i for n > 0 (0 has no direction) and +∞ + 0i for n < 0; one infinite part and the other finite,
  the limit by the first-order term ((∞ + 1i)³ = ∞ + ∞i, where the IEEE products gave NaN); a NaN part,
  NaN + NaN i (no direction). Over a ring that is not a field (`complex<integer>`), a negative exponent
  is a narrow contract, as `pow` of `integer` and `polynomial` — confirmed for now: the inverse of the
  units (i⁻¹ = −i in ℤ[i], (−1)⁻¹ in ℤ) may come later for the three types together; over a field,
  1/z^|n| (0 then throws `lever::outside_domain`, as `pow` of `rational`).
- **`pow(z, w)` and `pow(z, x)`** with `lever::approximate`: e^(w log z) in double-double (log |z| and
  arg z from the fast phases of log and atan, the products, e^u with its exponent apart, cos v and sin v
  of a double-double argument). An absolute error on w log z is a relative error on the modulus and an
  absolute one on each part: the published bound is 3 ulps of each part plus 2^−64 (1 + |w log z|) |z^w|
  (measured: 1.4 ulps; 2^−68.8 (1 + |w log z|) |z^w| beyond 3 ulps, near the zeros of a part). An
  integer exponent goes to the integer power (the same bits); on an axis with a real exponent, the angle
  is an exact multiple of π/2 (cos πt, sin πt: (−4 ± 0i)^0.5 = 0 ± 2i). Reviewed with the user: 0^w = 0
  for Re w > 0, +∞ + 0i (the complex infinity) for every Re w < 0 (changed: it was NaN for a non-real
  w), NaN for Re w = 0 (no limit); non-finite parts follow e^(w log z) in IEEE arithmetic.

## S56 — The functions on complex numbers over float (2026-12-11, decided autonomously; confirmed by the user on 2026-12-11)

Issue #102, third part. As the real functions over float (S13: the correct rounding in binary64,
then to binary32, the midpoints of binary32 decided apart), the functions on `complex<float>` are
computed over double and each part rounded once to float: the bounds over double (3 to 5 ulps of
double) become at most 0.5 ulp of float plus 5 · 2^−29: published 1 ulp of float for every function
(`abs`, `exp`, `log`, `sqrt`, the twelve trigonometric and hyperbolic functions, `pow(z, w)` and
`pow(z, x)` with its angle term), measured 0.5 on 250 points and 3 000 draws. `arg` is `atan2` over
float, correctly rounded. `pow(z, n)` is correctly rounded in binary32 itself: the same Ziv's method
with the format as a parameter (the fast phase tests the rounding to float with a margin of one ulp of
double; the exact phase rounds the dyadic to binary32), never rounded twice; 3 000 draws and 250
reference vectors against Python's fractions. Set aside: separate algorithms over float (no gain in
accuracy, twice the code).

## S57 — The modulus of a complex number, correctly rounded (2026-12-11, decided autonomously; reviewed by the user on 2026-12-11, changed)

Issue #102, fourth part. |z| = √(a² + b²) over double and float is now correctly rounded, so the
untagged `abs(z)` is the reference (S27). At the review, both versions measured slow (the long
accumulator: 308 ns for the 1.5-ulp modulus, 926 ns for the correctly rounded one, against 1.8 ns for the
naive √(a² + b²)): the user chose a fast correctly rounded modulus and the removal of
`abs(z, lever::approximate)` (one function, one guarantee, as the real functions). The method (Ziv): a
fast phase in double-double (the larger part scaled into [1, 2), a² + b² from exact products, its
square root, within 2^−102; the bound 2^−100), decided almost always; otherwise a candidate q from the
1.5-ulp modulus (within two ulps), then the squares of the midpoints q ± gap/2 compared exactly with a² + b²
in fpa's long accumulator ((2q ± gap)² − 4(a² + b²), every term a product of doubles, no overflow), q
moved until both comparisons bracket the sum; an equality is a midpoint, rounded to even (a
Pythagorean hypotenuse may be one: 10144532729738425 = |0x1.97c0bf3a322b9p+52 + 0x1.97c0d34b5fbe0p+52 i|);
beyond the largest value plus half its gap, +∞. Over float the same, the candidate and the gaps in
binary32. Checked against exact integer square roots (5 000 draws over the whole exponent range,
subnormals and overflow included) and 400 constructed midpoint hypotenuses.

## S58 — The functions on certified and computable complex numbers: one writing, by the formulas on the parts (2026-12-11, with the user)

Issue #102, last part. The user chose (a), one generic writing by the formulas on the parts, over (b),
dedicated algorithms per type of parts (tight enclosures for `certified`, kernels on balls for `real`:
twelve functions times two types, for a gain in the width of enclosures only). Agreed: enclosures found
too wide can be tightened later, function by function, without changing the interface.

- `<lever/elementary/complex_formulas.hpp>` (in `<lever/elementary.hpp>`): for every type of the protocol
  of complex numbers whose parts are not floating-point and have exp, log, sin, cos, sinh, cosh, sqrt and
  atan2 of their own, found by argument-dependent lookup (`lever::real`, `lever::certified<F>`): `abs`,
  `arg`, `exp`, `log`, `sqrt`, the twelve trigonometric and hyperbolic functions and their inverses,
  `pow(z, w)` and `pow(z, x)`, untagged — each part carries the parts' guarantee: exact over reals, an
  enclosure over certified numbers (valid by inclusion, not always the tightest).
- The forward functions by their real and imaginary parts (tan z = (sin 2a + i sinh 2b)/(cos 2a +
  cosh 2b)); the inverses by their defining formulas (NIST Digital Library of Mathematical Functions,
  §4.23(iv), §4.37(iv)); √z the principal root, an exact zero imaginary part by the sign of the real part,
  otherwise the larger root first (no cancellation).
- Principal determination (S49: no signed zero on exact parts): Im log z ∈ ]−π, π], on a cut the value
  the defining formula gives (log(−1 + 0i) = iπ, √(−4 + 0i) = 2i); log 0 and the poles throw
  `lever::outside_domain`, an argument across a cut or a pole `lever::undecidable` (over reals, when read).
- Checked: over reals, every part of the twelve functions at 208 reference points (off the axes) reads
  as mpmath's correct rounding; over certified numbers, every part encloses the exact value.

## S59 — The technical levels are written L0 to L5 (2026-12-11, with the user)

The levels of charter §5.1 were written N0 to N5, from the French *niveau*, a trace of the charter's
first language; the strata M (mathematics) and P (physics) read alike in both. With English everywhere
in the repository, the user chose L0 to L5 (*level*): the charter (§5.1, a sentence naming the
letters: L for level, M for mathematics, P for physics), the metadata of `lever_add_library`, the
double rule and the compile budget (`ci/project/compile_budget.yml`), the documentation and the
headers. The decisions above keep N0 to N5 as they were written: N*k* there is L*k* now. Unrelated:
"the net N1" of S39 (a safety net of arrays) keeps its name.

## S60 — The draws over exact numbers: protocols instead of bridge headers (2026-12-11, with the user)

`<lever/random/integer.hpp>` and `<lever/random/rational.hpp>` (S16) were bridge headers, kept apart
so that `<lever/random.hpp>` would not pull `integer` and `rational` (about 1.5 G instructions, five
times `random`'s cost): to be included by hand, which charter §5.2 item 6 forbids. Found while
planning the headers without extension. The user chose (b), protocols, over (a) `random` including the
number types (every user of `random` paying them, the option S53 set aside for `elementary`) and (c)
the draws in `integer` and `rational` (randomness is not a property of the integers, §5.2 item 4).

- `<lever/core/exact_number.hpp>`: an **unbounded integer** declares the type of its magnitude,
  `using lever_unbounded_integer = M;` (M builds from its digits in base 2^64, `M::from_words`, gives
  them back, `words()`, and is ordered), and offers `magnitude()`, `bit_length()`, a construction from
  an M and from an int, +, − and <; an **exact fraction** declares the type of its numerator and
  denominator, `using lever_exact_fraction = N;`, and offers `numerator()` and `denominator()` in
  lowest terms. The protocols name no type: they live in `core`, below every domain.
- `<lever/random/exact.hpp>` (in `<lever/random.hpp>`): `uniform_below(n, g)`, `uniform_int(a, b, g)`
  and `bernoulli_trial(p, g)` written once on the protocols, the algorithms and the words consumed
  unchanged (the reference vectors of `random` pass as they were). `lever::integer` and
  `lever::rational` declare the protocols; a type of the user may.
- The two headers removed (a `breaking` change: include `<lever/random.hpp>` with `<lever/integer.hpp>`
  or `<lever/rational.hpp>`, in any order). `random` costs what it cost.

## S61 — Domains, libraries, notions (2026-12-14, decided by the user)

**Why.** The user asked how to order and name the parts of a library that aims at all of mathematics
and all of physics, and read the strata as fields standing side by side. A study followed
(2026-12-11 to 14). What it measured:

- In three large libraries the fields use one another, so a field cannot be an acyclic unit: Mathlib
  (8 771 files; 24 of its 26 mathematical folders in one cycle of imports, the files alone being
  acyclic), SciPy 1.14 (8 of its 15 subpackages in one cycle with the imports at module level, 12
  with all of them), SymPy 1.13 (36 subpackages in one cycle).
- Cutting each folder of Mathlib by the structures its files use (order and algebra, then topology,
  then measure or manifolds, then probability) removes every cycle between those bands; inside one
  band the fields still use one another.
- LEVER already has fields over several units: the complex numbers (`complex`, and their functions
  in `elementary`), randomness (`generators`, `random`, `probability`), linear algebra (`algebra` for
  the concept of a vector space, `linear`, `mdarray`); and the charter places topology and the
  categories over several strata (§5.2, items 1 and 2).

So "domain" named two things: the field and the unit. Decided with the user, one question at a time.

1. **Three notions.**
   - A **domain** is a field of mathematics or of physics, as a course or the Mathematics Subject
     Classification names it. Domains classify and document; they stand side by side and use one
     another: no rule of inclusion bears on them.
   - A **library** is the unit of the architecture, what `lever_add_library` declares: its header,
     its target `lever::<library>`, its page of documentation, its declared dependencies without a
     cycle. Every rule of the architecture bears on libraries. A library belongs to one domain; a
     domain may have several libraries, each placed by what it needs, not by its domain.
   - A **notion** is a header inside a library: a type, or a family of functions.
2. **The words**: "library" for the unit, "domain" for the classification — the user's own words, and
   those of the previous repository (its decision 12: the namespace follows the domain, the library
   follows the dependencies). Set aside: "domain" kept for the unit with "subject" added (the word
   would go on naming the unit while one says it of the field); "library" and "subject", "domain"
   retired (no word changes its meaning, but the field loses its usual name).
3. **A field of `lever_add_library`**: `DOMAIN <identifier>`, required, a classification on which no
   check of inclusion bears. The domains are listed with their titles in `ci/project/domains.yml`, one
   level for now (subdomains when a domain grows). The index of the documentation is written from the
   declarations and from the first heading of each page (`ci/project/documentation.py --write-index`),
   and checked on every pull request.
4. **The domains of the 23 libraries.**

   | Domain | Libraries |
   |---|---|
   | `foundations` | `logic`, `sets` |
   | `numbers` | `bigint`, `fpa`, `numbers`, `integer`, `rational`, `modular`, `complex`, `certified`, `real` |
   | `algebra` | `algebra`, `polynomial` |
   | `linear_algebra` | `linear`, `mdarray` |
   | `analysis` | `elementary`, `special`, `measure_theory` |
   | `probability` | `generators`, `random`, `probability` |
   | `metrology` | `quantity` |
   | `infrastructure` | `core` |

   `bigint` (the natural numbers of the substrate) and `fpa` (floating-point arithmetic) belong to the
   numbers: the domain is not the stratum, and a domain "machine computation" would have named the
   stratum twice. `generators` belongs to probability, which has three libraries on three strata.
   `mdarray` (arrays of several indices, their axes, the index notation) belongs to linear algebra;
   set aside: a domain of its own. `core` is no field of mathematics: its domain is `infrastructure`.
5. **The charter.** Its text was decided on 2026-12-14, in the form that includes the principle of
   the headers without extension, validated the same day: one public header per library,
   `<lever/<library>>`; the user never includes a notion; the libraries include one another's notions
   (296 of the 299 include lines between libraries name one notion, 3 a whole library). The text
   enters the charter with the pull request that makes it true, the move of the headers; until then
   the charter keeps its words:

   > ### Domain, library, notion
   >
   > - A **domain** is a field of mathematics or of physics, as a course or the Mathematics Subject
   >   Classification names it (linear algebra, probability, relativity). Domains classify and
   >   document; they stand side by side and use one another: no rule of inclusion bears on them. A
   >   domain may have subdomains.
   > - A **library** is the unit of the architecture: what `lever_add_library` declares — one public
   >   header `<lever/<library>>`, without extension, a target `lever::<library>`, a page of
   >   documentation, declared dependencies without a cycle. Every rule of this section bears on
   >   libraries. A library belongs to one domain; a domain may have several libraries, each placed by
   >   what it needs, not by its domain (complex numbers: `complex`, and their functions in
   >   `elementary`).
   > - A **notion** is a header inside a library: a type, or a family of functions. The user includes
   >   libraries, never a notion; the libraries include one another's notions.

   With it: "domain" becomes "library" where the charter means the unit (§0, the targets; §1, the
   optional library of the distributed layer; §5.1, the metadata of `lever_add_library`, the domain
   added; §5.2 item 6; §6, the libraries with clean boundaries), "its domain of definition" in §4.9,
   and in §0 the includes `<lever/<library>>`, without extension. A half sentence says that the core
   belongs to no field of mathematics (its wording is the user's to confirm).

**This step** (pull request `internal`): the words in the tools and the documentation
(`lever-libraries.json`, `--libraries`, the pages and their translations), the field `DOMAIN` and its
list, the index by domain. No header moves and no rule changes: the double rule holds
(`ci/project/double_rule.py`: 0 violation, 23 libraries).

**Open**, for the user, one question at a time: what "placed by what it needs" implies for the strata
(the draws of `random` are in M6 and include nothing above the substrate), the technical levels, the
names of the libraries, and the rest of the plan of the headers without extension (the name of the
internal directory, the seven headers kept apart, a header of the whole library, the version, the
transition).

## S62 — One public header per library, without extension; the notions inside (2026-12-14, decided by the user)

**Why.** The user wanted the includes of a program to read like the standard's, `#include
<lever/rational>`, as the previous repository had tried with relays generated by CMake (its decision
30). The relays existed only in a build tree or an installation, and relied on a behaviour of the
search for headers that MSVC was never checked for: with a bare include path, the documented form
would not compile. Chosen instead, the model of the standard library itself (one header per
facility, its parts apart: `bits/` in libstdc++, `src/` in Eigen): real files. Set aside: `.hpp`
everywhere; the notions kept public beside the library's header; modules, impossible while Apple
Clang is in the CI (charter §5.4). Decided with the user, one question at a time.

1. **The layout.** `include/lever/<library>`, without extension, is the one header a user includes;
   it holds only includes. The notions are in `include/lever/notions/<library>/<notion>.hpp`, their
   private parts in `detail/` as before. The user includes libraries, never a notion; the libraries
   include one another's notions (296 of the 299 include lines between libraries named one notion).
   `notions/` and not `bits/`: the library computes on bits (`random_bits`, `bit_length`), and
   `bits` would reserve the name of a plausible library; not `detail/`: these files declare the
   public interface.
2. **The conformance suites come with their library** (`<lever/algebra>`, `<lever/sets>`,
   `<lever/measure_theory>`; their frame with `<lever/core>`), and their report is data:
   `report.axiom`, the first axiom that failed, and `report.counterexample`, the indices of its
   samples in at most two groups. They needed `<string>` for one thing, a message that was always
   the name of an axiom and some indices; whoever shows a report now composes it (the tests:
   `tests/support/conformance.hpp`). Measured (GCC 14, instructions): `algebra` with its suites
   140.5 M, against 112.9 M alone and 1 061.8 M when the report was a `std::string`. S4 had set
   aside a fixed buffer, which would have cut the messages; a report as data cuts nothing. Set
   aside: a library `conformance` (1 115.5 M; its stratum would rise with every new suite, and
   checking a ring would bring the suites of measures); one library per suite.
3. **The decimal writing and reading come with their number library** (`<lever/bigint>`,
   `<lever/integer>`, `<lever/rational>`), as they are, with `std::string` and `std::optional`: a
   type is written and read from its own library, on every stratum. Measured: `integer` 432.0 M →
   1 336.7 M, about 0.3 s more for each translation unit that includes the public header (175 ms →
   493 ms with GCC 14, 172 ms → 407 ms with Apple Clang), and 52 M more only when the unit already
   includes `<iostream>` (3 066 M by itself). Printing a result is the first thing a user does. Set
   aside: a text type of the library, to spare the budget (the interface would pay for it); a
   library `text` (the text of a polynomial or of a quantity could not live on the stratum of the
   numbers).
4. **No header of the whole library.** Measured: every library together costs 3 737 M (1.4 s), about
   what `<iostream>` costs, for 23 libraries, and it would grow with each one. It would be the
   easiest path and the wrong one for a real program (charter §4.5); the standard has none, and its
   answer came with modules. Adding one later breaks nothing; removing one would. Set aside:
   `<lever/lever>`; `<lever/all>` (`lever::all` is a function).
5. **The version is a library of its own**, `version` (`<lever/version>`, L0, domain
   infrastructure), and no longer part of `core`. `<lever/core>` refuses the compiler options that
   break a guarantee (charter §4.1); the version header holds macros and one constant, includes
   nothing, and compiles under any options and from C++17: a program or another library can ask the
   version before anything else, as with `<version>`. Its notion is a file of the repository, written
   from `VERSION` by the release pull request (`version_templates` in `ci/circuit.yml`; the engine
   knows a template and a path, nothing of the library) and checked in the plan job
   (`ci/engine/circuit/version_files.py`). CMake generates nothing any more: before, `<lever/core.hpp>`
   did not compile without the build tree. Set aside: the version kept in `core`; both.
6. **A clean break** (no caution before v1): `<lever/rational.hpp>` and the headers of the notions
   are gone, with no compatibility header.

**What follows from it, decided while implementing (to review).**

- `<lever/core>` gives every notion of the core: the tag `approximate`, `outside_domain`, the
  protocols (families, complex numbers, enclosures, exact numbers, row-major storage), the reducers,
  `LEVER_LIFETIMEBOUND`, the frame of the suites. Before, a user who adopted a protocol had to
  include its notion.
- `core/buffer.hpp` and `fpa/fixed_point.hpp` — namespace `detail`, no public guarantee — move under
  `detail/`: a notion outside `detail/` is reached from its public header.
- Tests include notions (the selection of the tests by the include graph stays fine); examples
  include public headers only, as a user does.
- A public header starts with `// -*- C++ -*-`, and `.gitattributes` says the files of
  `include/lever/` are C++: editors and the forge have no extension to go by.
- The compile budgets (`ci/project/compile_budget.yml`), by their rule — twice the probe — and by
  the user's principle that an interface is never degraded for the budget: L0 260 M → 720 M (`core`
  359.6 M with its protocols, 129.7 M before), L1 220 M → 450 M (`sets` 226.3 M with its suite).

**Checked by the CI** (`ci/project/double_rule.py`, Architecture job, blocking), beside the double
rule: no include between quotes; one public header per library, which holds only includes of
`<lever/…>` and reaches every notion of its library outside `detail/`; no library named `notions`
or by a file name that Windows reserves; an example includes public headers only.

**The horizon, checked before the move.**

- Five libraries of the plan bear the name of a standard header (`complex`, `random`, `numbers`,
  `version`, later `execution`). With the include path `include/`, `<lever/complex>` and
  `<complex>` live together (Apple Clang, GCC 14: compiled and run). Only an include path that
  names `include/lever` itself breaks it; hence no include between quotes, which would search the
  includer's directory first.
- The double rule runs in 3.9 s on a synthetic tree of 300 libraries, 3 300 headers and 13 830
  include lines.
- In Mathlib, the 3 323 names of types are almost never shared between namespaces (6.3 %), and
  half the declarations of functions share their name (`degree` in 10 namespaces, `rank` in 13):
  one flat namespace holds the types, the functions are told apart by the type of their argument, as
  the library does by overloading, and the Names job reports the real conflicts.
- When a public header grows too costly, its library is split, and nothing breaks: the old header
  goes on including the notions it included. The compile budget gives the alarm.
- Not checked here: MSVC (the CI's jobs), the editors, and modules.

**The charter** receives the text decided in S61, with the sentence on the libraries that belong to
no field (validated on 2026-12-14: "one that belongs to no field — the core, the version — is in
`infrastructure`"), and its retouches.

Tested: the 344 tests (Apple Clang, warnings as errors); GCC 14: every header compiled on its own,
the double rule and its new rules (0 violation, 24 libraries, 161 headers), the compile budgets, the
Names job (0 conflict); the package installed and consumed; the generators of references.

## S63 — The stratum of a library is that of its object; `random` in M3 (2026-12-14, decided by the user)

**Why.** S61 says that a library is placed by what it needs, not by its domain; but three rules
were at work in the placements, and the study's plan of a hundred libraries showed where they part.
By the name of the domain — the rule that had put `random` in M6, "Randomness" — eleven needs of
that plan would go upward (the randomized algorithms of linear algebra, of geometry and of
optimization need draws; interpolation and finite elements need meshes), and `random` in M6 would
push twenty-four libraries of analysis and geometry into M6. By what the code includes, a stratum
is a remark, not a promise: `elementary`, whose code needs only floating-point numbers, would
stand at the bottom, anyone could include it, and the stratum of a library would change in
silence with its next include.

**Decided with the user.**

1. **The stratum is declared, and it is that of the library's object**: a library is about one
   object — a type, a family of functions, a theory — and stands in the lowest stratum where that
   object can be defined, whatever its domain (charter §5.2, item 7, the text decided the same day).
   `elementary` stays in M4: its object, the functions of analysis on the machine numbers, is
   defined by limits (S13 said so already).
2. **What is computed from the object alone comes with it.** A library of computation does not cut
   along the definitions as a library of proofs does: Mathlib has ℝ at depth 44 of its import
   graph, with no file of topology below it, and the exponential at depth 89, in its analysis, 128
   files of topology below; here `real` brings the exponential of a real, computed from the reals
   alone (S53), as it brings its text, and as a structure brings its conformance suite (S62). The
   clause is checked by the double rule itself: such code includes nothing above the stratum. Set
   aside: the functions of the reals moved to a library of M4, as Mathlib does (no transcendental
   function below M4, but two headers for the exponential of a real, and S53 undone).
3. **A notion that stands higher than its mathematics requires is only less reusable**: it moves
   down when a lower library needs it (the modulus and the integer powers of a complex number over
   double are in `elementary`, M4; nothing below needs them yet).
4. **`random` moves from M6 to M3.** Its object is the draw with an exact law in a finite set —
   `uniform_below`, `uniform_int`, `shuffle`, Bernoulli trials, the floats of [0, 1) each with its
   probability —, defined with finite sets and numbers, with no limit and no measure; its code
   includes nothing above the substrate. M3, the finite constructions on numbers, rather than M2,
   which holds the numbers themselves: a draw is no number. Its domain stays probability, which now
   has three libraries on three strata (`generators` in the substrate, `random` in M3,
   `probability` in M6). `probability` includes it as a lower stratum: no `DEPENDS`. Nothing
   changes for a user. A randomized algorithm on integers (Miller–Rabin) will live in a library of
   M3, not in `modular`.

**An indicator**, non-blocking (`ci/project/double_rule.py`): for each library, its declared
stratum beside the highest one it includes, the widest gaps first. A gap is no fault — `elementary`
is declared M4 and includes at most M0 —, it is a placement to look at: the gap of `random` was the
widest of the library (M6 declared, the substrate included).

**Open**, for the user, one question at a time: the names of the strata (they read as domains:
"Analysis", "Randomness"), the role of M7, how a domain is cut into libraries, the technical
levels.

## S64 — Every dependency between libraries is declared (2026-12-14, decided by the user)

**Why.** `DEPENDS` was required inside a stratum only: a library could include any library of a
lower stratum with no declaration and no trace. Counted on the repository: 70 dependencies between
the 24 libraries, 13 declared, 58 written nowhere but in the includes, and one declared that no
header used (`complex` on `integer`); the exported targets linked 12 of the 70. On the study's
plan of 107 libraries the chain of strata permitted 2 733 inclusions that no need asks for, beside
452 needs of which 306 would be declared nowhere: the strata forbid going up and say nothing of
what goes down, and with some forty libraries per stratum the graph of who includes whom is the
architecture.

The same day three independent studies, asked by the user, looked for a model radically different
from this one — the practice of large code bases and formal libraries, models rebuilt from the
structure of mathematics and measured on the plan and on Mathlib's import graph, and an attempt to
break the model in place. None found a better one; all three kept the unit (the library, its
notions, an acyclic graph checked on the includes) and asked for the same first correction. Every
system surveyed that has no cycle between its units declares every direct dependency and compares
the declarations with the real ones (Bazel requires it of every rule:
bazel.build/concepts/dependencies); a graph alone decides nothing beforehand, a chain alone lets
everything go down in silence: the two are complements.

**Decided with the user.**

1. **`DEPENDS` lists every library whose headers a library includes**, whatever the strata. The
   core is excepted: every library may include it, none declares it.
2. **Checked both ways** by the Architecture job (`ci/project/double_rule.py`, rule 10): an include
   of an undeclared library is refused, and so is a declaration that no include uses. The declared
   dependencies have no cycle.
3. **Written by the tool, not by hand**: `double_rule.py --write` writes the `DEPENDS` of every
   `lever_add_library` call from the includes. A pull request that adds a dependency shows it in
   the diff of a declaration.
4. **One source**: the declaration is the inventory, and the target `lever::<name>` links what it
   lists. Set aside: a generated file beside the declarations (two sources to keep equal); the
   transitive closure in the declaration (it hides what a library itself includes).
5. The rule of the strata is unchanged: it now reads as a promise beside the declarations, no
   longer as a licence to include without saying so.

**Open**, for the user, one question at a time (the studies agree on the first two): one stratum
of branches above M4 in place of M5 to M7, where the order is a convention; the technical levels
reduced to a kind; promises that a library never reaches another (an exact library never includes
`fpa`); a rule for the cost of compilation, which shaped the protocols of S53 and S60 and that no
coordinate states; where a function of one library applied to a type of another lives; the entry
criteria of M0 to M4 and the boundary between M2 and M3 (finite fields need polynomials); the
substrate, placed by need; the order of the physical strata.

## S65 — One stratum of branches above M4 (2026-12-14, decided by the user)

**Why.** The charter stacked three strata above analysis — M5 Geometry, M6 Randomness, M7
Independent branches —, which asserts an order among them. The three studies of S64 judged that
order a convention. Below analysis the strata are nested in Mathlib's import graph (8 244
mathematical files): of the 1 676 files that reach normed groups, none avoids the real numbers.
Above, nothing is nested: 744 files reach measure and no manifold, 66 a manifold and no measure, 72
both; 138 reach a manifold and 57 probabilistic independence, none both — no file witnesses an
order between geometry and probability. On the study's plan one need links the two (random
matrices to Lie groups), and the two libraries foreseen in M7 (the theory of categories,
computability) fall in M3 by the rule of the object (S63). Merging the three strata costs one point
of the pairs of libraries whose direction is decided in advance (88 % to 87 %).

**Decided with the user.**

1. **M5 Branches**, the last mathematical stratum: what requires, beyond analysis, one more notion
   — a manifold, a probability law. The branches have no order among them. A branch that includes
   another declares it, as every library does (S64); what needs two branches (random matrices, laws
   on a sphere) is a third library, which declares both.
2. M6 and M7 are no more. `probability` moves from M6 to M5: the only change in the repository.
3. **Analysis depends on no branch**: a Monte Carlo quadrature that needs laws is a library of M5,
   whatever its domain (charter §5.2, item 7).
4. Categories: the vocabulary in M1; the theory, where its object is defined (§5.2, item 2).

**The price.** Between two branches the first need written fixes the direction; it is visible in
the declarations.

**Set aside.** The chain M5 < M6 < M7 (a convention). M4 merged with the branches as well, which
one study proposed: "analysis depends on no branch" is a rule that a placement by object, written
before looking at the needs, saw contradicted by 5 needs of 538. A lattice of means above M4 (a
library carries the set of notions its object needs and includes only towards a subset): seven
points more of forbidden pairs on the plan for eight new words; to reconsider if the branches pass
some forty libraries, and for physics, where the regimes (c, G, ħ) are such a lattice.

## S66 — A generic mark in place of the technical levels; a budget per library (2026-12-14, decided by the user)

**Why.** The technical level (L0 to L5) repeated the stratum: L0 was the core, L2 the substrate, L1
the strata M0 and M1, L5 the stratum P0; only M3 and M4 held two levels, L3 and L4, which is one
bit. L5, "Physics", named no nature of code (`quantity` is generic, as `linear` is). On the
study's plan 86 libraries of 107 would have been L3. What the levels checked was two rules, and
what they keyed was the compile budgets, one ceiling per level set by its most expensive library:
`random` (368 M instructions) stood under the 2 900 M that `real` (1 700 M) had required, and
could have grown eightfold in silence.

**Decided with the user.**

1. **`LEVEL` is no more; a library of the strata may be marked `GENERIC`.** A generic library
   names no concrete type of numbers: it is written over the theories (the strata M0 and M1,
   generic themselves) and so works for a type its user writes. Seven libraries bear the mark:
   `logic`, `sets`, `algebra`, `linear`, `polynomial`, `measure_theory`, `quantity`. Set aside:
   three kinds (theory, construction, realization) — "theory" repeats the stratum, and the core
   and the substrate would need a kind by convention; keeping the six levels; checking nothing.
2. **The two rules are kept as they were**, on the stratum and the mark (`double_rule.py`): the
   theories include no library of the substrate (the other direction was already the rule of the
   strata); a generic library includes no library of the strata that is not generic, except on a
   line marked `// lever: specialization`. Counted on the 23 libraries of the study: the same
   pairs are forbidden as by the levels (15 by the first rule, 33 by the second, three more than
   before S63 because `random`, now in M3, was formerly above the generic libraries).
3. **A budget per library**, in `ci/project/compile_budget.yml`: twice the probe of the library
   when the budget was declared or last raised, rounded to two digits, with its date. A library
   grows freely until it doubles; beyond, the budget is raised by `compile_budget.py --write` and
   the raise shows in the diff. The budget never bends a public interface (S43). The 24 budgets
   are written from the probes of the Architecture job of pull request #163. Set aside: two
   budgets by the mark, a budget per stratum — a cheap library would still stand under the
   ceiling of an expensive one.

**To review, as the user asked: the two rules themselves.** They are indirect guards: they look at
the includes to protect something else. What they protect, and a direct check for each, to be
decided one at a time:

- *a user pays only for what a library needs* (both rules): the budget per library, decided here;
- *a type written by the user works in generic code* (the second rule): checked directly in part
  only (S67 gives the count), a test of each generic library with a type written in the tests
  would;
- *the direction between a generic library and a concrete one of the same stratum is fixed
  beforehand* (the second rule): a rule saying where a function of one library applied to a type
  of another lives.

Known weakness of the second rule: the charter says "no concrete *type*", the check refuses every
header of a concrete library, functions included, and generic code of analysis will need the
functions of `elementary`. Once the direct checks exist, each rule stays as an early warning or
goes.

## S67 — Every generic library is tested with types of a user (2026-12-14, decided by the user)

**Why.** First line of the review of S66: a generic library promises that a type written by its
user works in it, and the rule on includes guards that promise from afar. Directly, it was checked
in part: the vectors of `linear`, the quantities and the structures of `algebra` were tested with a
field written in the tests (`tests/support/modular.hpp`, beside the number types of the library in
the same files); the matrices, the polynomials, the measures and the intervals were tested with
the number types of the library only.

**Decided with the user.**

1. **Types of a user**, `tests/support/foreign.hpp`: written outside the namespace `lever`, knowing
   none of its number types, each declaring its structure by explicit opt-in — 𝔽₇, a field with no
   order; ℤ/6ℤ, a commutative ring that is no integral domain; exact fractions of machine
   integers, an ordered field.
2. **A test per generic library**, `tests/<library>/foreign.cpp`, which instantiates its notions
   with these types and includes no concrete library: a number type of LEVER to lean on would
   prove nothing. Written for `algebra`, `sets`, `linear`, `polynomial`, `measure_theory` and
   `quantity`. All six passed as they were written under GCC and Clang; MSVC refused the sixth,
   and it was right: `quantity` gave a unit factor to the number type as a 64-bit integer, where a
   field promises a constructor from `int` only. For a field of the user that takes an `int`, a
   factor that fits in no `int` (one astronomical unit times one hour: 538 552 334 520 000 m·s)
   was narrowed in silence — 5 instead of 3 in 𝔽₇. The factor is now rebuilt with the operations
   of the field (`field_integer`). The first run of the direct check found what the rule on
   includes could not see.
3. **Checked by the CI** (`double_rule.py`, rule 11): a library marked `GENERIC` without this test
   is refused, and so is a test that includes a concrete library. Set aside: the tests without the
   check — the promise would then rest on whoever creates the next generic library remembering it.
4. **Exceptions are declared with their reason**, `ci/project/foreign_test_exceptions.txt`, and an
   entry that is no longer true is refused. One today: `logic` has no type parameter.

**Limits.** The check sees that the test exists and leans on no concrete library, not that it
tries every notion: it guards against forgetting, not against a thin test. With this direct check,
the rule "a generic library includes no concrete library" is, for genericity, an early warning;
its other roles (the cost, the direction between two libraries) are the next lines of the review.

## S68 — A function applied to a type of another library lives with the function or with the type (2026-12-14, decided by the user)

**Why.** Last line of the review of S66: the rule "a generic library includes no concrete library"
also fixes beforehand the direction between two libraries, and no written rule said where a
function of one library applied to a type of another lives. The decisions had always gone the same
way, case by case (S53, S60, S62):

| A function on a type of another library | Where it lives | Why |
|---|---|---|
| `exp` of a complex number, of an enclosure | with the function (`elementary`) | written on the parts or the bounds, which the type declares by a protocol of `core` |
| `exp` of an array, of a random variable | with the function (`elementary`) | one protocol (`lever_map`) for every family |
| the draws of exact integers and fractions | with the function (`random`) | the protocol of exact numbers |
| `exp` of a real number | with the type (`real`) | its algorithm computes on the balls of the real |
| the decimal text of an integer | with the type (`integer`) | written on its words |

**Decided with the user**: the rule enters the charter (§5.2, item 8). With the function, when it
is written on what the type declares by a protocol: it then holds for every type that declares
it, those of the user included, and its library does not include the type's. With the type, when
its algorithm needs the representation of the type. Never in a third library (item 6).

**What it decides.** The gamma function of a real number computes on the representation of the
real: with `real` (whose budget is raised, or beside which a second library is created, when the
cost says so); `special` never includes `real`. A fraction-free determinant over the integers is
written on the operations of a ring: with `linear`, for every ring, those of the user included. A
type of the user that declares the protocol of complex numbers receives every function of
`elementary`.

**Set aside.** Always with the type: `complex` (M2) would hold the exponential and the sine, whose
algorithms are those of `elementary` (M4) — impossible without a copy. Always with the function:
`elementary` would include `real`, and every user of `exp(double)` would pay 1 700 M instructions
more.

**Open.** Generic code that needs `exp` or `sqrt` on its number type: it cannot include
`elementary`, a concrete library, and the functions have no name declared below it. It is where
the rule on the includes of a generic library is too wide (S66: the charter says "no concrete
*type*", the check refuses every header of a concrete library).

## S69 — The review of the two rules on includes: one kept, one said as the shape of the order (2026-12-14, decided by the user)

**Why.** S66 kept the two rules that the technical levels checked and listed how to review them,
as the user asked: each guarded something else from afar. The three direct checks now exist — a
compile budget per library (S66), a test of each generic library with types of a user (S67, whose
first run found a defect in `quantity`), and the rule that says where a function applied to a
type of another library lives (S68). What becomes of the two rules:

**Decided with the user.**

1. **"A generic library includes no concrete library of the strata" is kept.** It is the part of
   S68 that a machine checks: `linear` never includes `rational` to treat it apart. Its way out
   exists and stays: a line marked `// lever: specialization`, which a reviewer sees.
2. **Generic code that needs the functions of analysis on machine numbers** — `exp`, `sqrt` of a
   `double`, which live in `elementary`, a concrete library — includes their notion on such a
   marked line. Its genericity is guarded by its test with types of a user, its cost by its
   budget. Set aside for now: the names of the functions declared below, as objects that find
   their realization (generic code would include only the names, and the user the realization):
   a heavier design of `elementary`'s interface, to take up when a real library shows the need,
   with measures.
3. **"The theories include no library of the substrate" is no rule of its own: it is the shape of
   the order of the strata**, which is a diamond at its base (the charter said so of the levels).
   The substrate and the theories (M0, M1) both stand on the core and ignore each other; the
   numbers (M2) stand on both. Nothing changes in what is checked: the checker reports it under the
   order of the strata (rule 1). Set aside: dropping it — the budget of `algebra` would refuse an
   expensive library of the substrate, and let a cheap one in.

The double rule, as the charter now states it (§5.1): never an include against the order of the
strata; a generic library includes no concrete library except through a named specialization;
every dependency is declared.

## S70 — No negative promise yet; what a library reaches is shown (2026-12-14, decided by the user)

**Why.** Two of the studies of S64 proposed promises in the declarations — "this library never
reaches `fpa`" —, checked on everything a library includes, itself or through its dependencies.
What they would add to S64: `DEPENDS` shows the direct dependencies only, and what a library
reaches may grow with no change of its own declaration. If `integer` included `fpa` one day, the
declaration of `rational` would not move, every user of `rational` would compile `fpa`, and its
budget would say nothing while the cost stays under twice the probe.

But such a promise is an indirect guard again, like the two rules reviewed in S69: `integer NEVER
fpa` would not keep `integer` from computing on `double` itself; exactness is checked by tests,
cost by budgets; and no precise invariant asks for one today (the study that measured them counted
promises, not their use).

**Decided with the user.**

1. **No negative promise for now.** The mechanism — a list in `lever_add_library`, checked on the
   transitive closure by the double rule — is some twenty lines, to add the day a real invariant
   asks for it.
2. **What a change adds to the reach of each library is shown** in every pull request
   (`ci/project/reach.py`, Plan job, never blocking): "`rational` now reaches `fpa` (through
   `integer`)". Set aside: nothing at all — a reach that grows through a dependency would be seen
   by no one.

## S71 — What enters each stratum; M3 is "Finite mathematics"; the substrate is placed by need (2026-12-14, decided by the user)

**Why.** The rule of the object (charter §5.2, item 7; S63) places a library in the lowest stratum
where its object can be defined, and the strata bore names of fields ("Analysis", "Randomness"),
which is how `random` had been placed. A stratum has to say what the definition of an object may
require. A first table of criteria was attacked by one of the studies of S64, which was right on
two points: read literally it did not give the declared stratum of the substrate's libraries
(`bigint` holds ℕ, `numbers` holds π), and it sent every number system "by extension" to M2, where
finite fields and algebraic numbers need polynomials.

**Decided with the user.** What enters each stratum, written in the charter (§5.1):

| Stratum | Name | Its object's definition requires |
|---|---|---|
| M0 | Logic and sets | truth values and sets |
| M1 | Mother structures | axioms, with no model |
| M2 | Numbers | a number system built with no polynomial and no matrix: the integers, quotients, fractions, completion, pairs, enclosures |
| M3 | Finite mathematics (was "Composite structures") | finitely many numbers or elements, with no limit |
| M4 | Analysis | a limit: convergence, derivative, integral, series, measure |
| M5 | Branches | beyond analysis, one more notion (S65) |

1. **M3 is named "Finite mathematics"**: "Composite structures" said the polynomials and the
   matrices, not the graphs, the finite draws or the meshes.
2. **The substrate is placed by need, not by its object**: what the others are built on, machine
   computation, whatever its mathematics. It is said, where a criterion of object would pretend to
   put it there.
3. **A number that needs polynomials or matrices is in M3**: the domain of numbers spans M2 and M3,
   as most domains span several strata.
4. `linear` and `polynomial` include nothing above M1: they stand in M3 by their object, a finite
   family of elements, not by what they include — the rule of S63.

**The cases that serve as marks.**

| Object | Stratum | Reason |
|---|---|---|
| ℝ | M2 | a number system, though defined by completion; M4 begins when limits are taken with the numbers |
| the exponential of a real number | M2 | computed from the reals alone, it comes with them (S53, S63) |
| finite fields with pᵏ elements, algebraic numbers | M3 | defined with polynomials |
| determinant, rank, Gaussian elimination | M3 | finite and exact |
| eigenvalues, the exponential of a matrix | M4 | limits |
| exact isolation of roots (Sturm) / Newton's method | M3 / M4 | finite / a limit |
| discrete Fourier transform over a finite field / Fourier series | M3 / M4 | exact and finite / limits |
| exact linear programming / gradient descent | M3 / M4 | finite / a limit |
| a draw in a finite set | M3 | no limit and no measure (S63) |
| a measure | M4 | countable additivity is a limit, though the masses of `measure_theory` are exact |
| a probability law | M5 | a measure, and the notion of law |

**Set aside.** M2 and M3 merged into one stratum of exact finite mathematics, which one study
proposed: a promise would go that holds today and in the whole plan — a number type includes
neither the matrices nor the polynomials. No criteria at all.

**Left as it is**: the order of the physical strata P0 to P3 (physics comes last: to review when
a second physical library is written; the study found that units, spacetime and theories read one
another in another library of physics).

## S72 — When a library has a namespace of its own (2026-12-14, decided by the user)

**Why.** Eight libraries have a namespace of their own (`lever::sets::interval`) and sixteen put
their names in `lever::` (`lever::integer`, `lever::exp`); no rule said which, as one of the
studies of S64 noted. The twenty-four cases followed one logic all the same.

**Decided with the user**: that logic is the rule, and nothing changes in the code.

| The names of the library are | Examples | They go |
|---|---|---|
| the mathematical notation itself | `integer`, `matrix`, `polynomial`, `exp` | in `lever::` |
| common words, which would clash with others | `interval`, `open` (`sets`); `uniform`, `shuffle` (`random`); `measure`, `dirac` (`measure_theory`) | in its own namespace |
| a catalogue | the laws (`probability::laws::normal`), the generators, the constants (`numbers::pi_v`) | in its own namespace |
| the machinery of the substrate | `bigint::natural`, `fpa::two_sum` | in its own namespace |

The namespace of a library bears its name. Set aside: a namespace for every library (the notation
would go: `lever::elementary::exp(x)`, `lever::linear::matrix`); everything in `lever::` (`open`,
`normal`, `uniform`, `measure` would clash among libraries and with the user's names).

## S73 — The alias of a namespace: the earlier decisions taken over (2026-12-14, decided by the user)

**Why.** An alias is written by the user (`namespace meas = lever::measure_theory;`); three were
in use in the examples, the tests and the documentation, with no rule to choose one and nothing to
keep them the same everywhere. A rule of formation was proposed first ("the first letters, three
at least"); the user judged the question subtler, to be seen case by case, and sent back to the
repository this one refounds, where it had been settled: a principle, five rules of formation and
a table of some seventy aliases decided one by one, often with their reason (`quadr`, because
`quad` is the quadruple precision; `optim`, because `opt` is an option; `meas`, because `mt`
clashes with `std::mt19937`).

**Decided with the user**: those decisions are taken over.

1. **The principle.** One canonical alias for a namespace that is long, or that cannot be used as
   it is: recommended, used in all the documentation, defined by the user and never by the
   library — as `np` for NumPy. A short namespace is used under its own name (`sets`, `fpa`).
2. **The formation**, as a guide and not as a mechanism: a name of one word gives a recognizable
   truncation (`proba`); several words give their initials; if the result is a common word, a
   frequent name of variable or another name of the library, a truncation of the words; it is
   checked against the names of the library and the units; it is no fragment that already has a
   meaning in programming (`str`, `ptr`, `num`, `idx`).
3. **Each alias is decided with the user when its library is written**, preferring the
   abbreviation that the field itself uses; the earlier table is the starting register, and an
   alias in it may be reviewed at that moment (the general relativity: `grel` there, perhaps `gr`).
4. **Declared once, checked by the CI**: `lever_add_library(… ALIAS meas …)`;
   `ci/project/documentation.py` refuses another alias for the namespace of a library in the
   documentation, the examples, the tests and the comments of the headers, an alias that is the
   name of a library, and one alias declared by two libraries. The index of the documentation
   shows it.
5. Today: `meas` (`measure_theory`), `rnd` (`random`: `rand` and `random` are functions of C) and
   `proba` (`probability`) — the examples and the tests wrote `prob`, a drift of the refoundation
   from the alias decided earlier, corrected here.

## S74 — The name of a library, in whole words; five libraries renamed (2026-12-14, decided by the user)

**Why.** Third rule on names, after the namespaces (S72) and the aliases (S73). The repository this
one refounds had decided it: the name says what the library holds — its main type in the
singular, a collection in the plural, or the name of its field —, in whole words, an abbreviation
only on a closed list (a name that dominates the literature and has one meaning in scientific
computing). Nineteen of the twenty-four libraries followed both rules. Five did not, named at the
transplant of the skeleton with no decision on each: three adjectives standing for their field
(`linear`, `elementary`, `special`) and two abbreviations outside the list (`fpa`, `bigint`).

**Decided with the user**: the two rules are taken over, and the five are renamed — whole words
are longer, and a namespace has its alias.

| Was | Is | Its namespace |
|---|---|---|
| `linear` | `linear_algebra` | none: `lever::vector`, `lever::matrix` |
| `elementary` | `elementary_functions` | none: `lever::exp`… |
| `special` | `special_functions` | none: `lever::erf`… |
| `fpa` | `floating_point_arithmetic` | `lever::floating_point_arithmetic`, alias `fpa` |
| `bigint` | `big_integers` | `lever::big_integers`, alias `bigint` |

1. **What is renamed**: the header (`<lever/linear_algebra>`), the target, the directories of the
   notions, of the tests, of the examples and of the documentation, the two namespaces, and the
   private namespaces that bore the name of a library (`lever::elementary_functions::detail`).
   Set aside: keeping the five as choices of this repository (an adjective where it names its
   field without ambiguity, a longer closed list).
2. **Inside the headers**, where no user is there to define an alias: a use of
   `floating_point_arithmetic` or of `big_integers` that stands in a `detail` namespace keeps the
   short form, through a private alias declared at the head of that namespace (`namespace fpa =
   floating_point_arithmetic;`, as the earlier repository did); elsewhere the namespace is written
   in full. The alias is never visible in `lever::`.
3. **Not renamed**: the macros (`LEVER_FPA_PROTECTED_BEGIN`: internal names, prefixed as charter
   §4.8 asks), the scripts of `tools/references/` (`fpa.py`: names of tools), the namespaces of
   the reference vectors of the tests.
4. **The closed list** of abbreviations holds `mdarray` today; `ode`, `pde` and `sde` were on the
   earlier one, to confirm when their libraries are written. The name of each future library is
   decided with the user when it is written, as its alias is (S73).

The three rules are in the charter (§5, "Names").

## S75 — `combinatorics`: one generic library for the domain; the permutation, transplanted (2026-12-15, decided by the user)

**Why.** The implementation resumes (charter §6, step 3). The permutations were the smallest piece
of the earlier repository not transplanted yet; the user asked whether the arrangements and all of
combinatorics should not come with them. They should: the permutation is one object of a domain
that the library lacked entirely.

**Decided with the user.**

1. **A domain Combinatorics, and one library, `combinatorics`**, generic, in M3 (finite
   mathematics). Two libraries were proposed first, `permutation` beside `combinatorics`, so that
   `linear_algebra` would not pay the whole of combinatorics for the signature of a permutation;
   the user asked why, and the argument was false: a library includes the notion it needs of
   another, not the whole library (S62). What could have forced a second library is the counting:
   factorials given as a `lever::integer` would make the library concrete, which a generic library
   could then not include, and every user would pay `integer`.
2. **The counting will be generic over the ring of its result** — `factorial<lever::integer>(30)`,
   `binomial<lever::modular<7>>(10, 3)` — as the rest of the library is: a machine integer
   overflows, is no ring, and is refused there as elsewhere. The library names no number type.
3. **The order**: the permutation (here), then the counting functions, then the classes of objects
   (arrangements, combinations, partitions…: a finite set whose cardinal, list, rank and object of
   a given rank are known). The last two are new: their design is submitted to the user before
   they are written. A part is cut out into a library of its own only where its needs part from
   the rest (generating functions that would need analysis).

**The permutation**, `lever::permutation`, transplanted from the earlier repository and reviewed:

- *Kept*: a permutation of {0, …, n − 1} given by its images, n known at run time; the product as
  the composition of maps, the one on the right first; the images checked once at construction;
  the action r[s(i)] = v[i].
- *Changed*: what is no permutation is `lever::outside_domain`, and sizes that differ
  `lever::shape_mismatch` (they were `std::invalid_argument`); `s(i)` has a narrow contract
  (`LEVER_PRE`); the storage is the core's buffer, with no `<vector>`; `inverse`, `pow`, `sign`,
  `inversions`, `cycle_count`, `fixed_points` are free functions found by their argument, as
  `inverse` and `pow` of the number types are; `pow` turns each cycle at once, O(n) whatever the
  exponent (it squared repeatedly, O(n log k)); a permutation is built from anything that gives
  `data()` and `size()`; `permute` acts on any regular sequence with `size()` and `v[i]`.
- *Its names are in `lever::`*: a permutation is the mathematical notation, as a matrix is (S72).
  The library has no namespace of its own yet, hence no alias; the earlier table said `combin`, to
  decide with the classes, whose names are common words.
- *Not transplanted yet*, each with the part it waits for: the cycles as values and the cycle type
  (a partition of n: the classes); the order of a permutation (it can leave 64 bits from n = 358
  on: the counting, generic over a ring); the lexicographic rank, its inverse and the next
  permutation (the class of the permutations of n); the comparison `<=>`.
- *Checked* against SymPy's `Permutation`, an independent implementation
  (`tools/references/permutation.py`: 162 cases, every permutation of the sizes 0 to 4, draws up to
  64), and by the laws of the group and of its action on 400 drawn samples.

Until the counting functions come, the library has no type parameter to try with a type of the
user: it is listed, with that reason, among the exceptions of S67.

## S76 — The numbers that count: in the ring of the user, by their names of numbers; the alias `combin` (2026-12-15, decided by the user; the signatures to review)

**Why.** Second part of `combinatorics` (S75): the numbers of objects of the classical families.
Their design was submitted to the user question by question before anything was written.

**Decided with the user.**

1. **A number of objects is given in the ring R that the user chooses** (S75), and it is the image
   of the natural number by the one morphism of rings ℤ → R. Hence the algorithms: nothing is
   divided in R, where the quotient of the classical formula may not exist —
   `binomial<modular<7>>(7, 7)` is 1 although 7! = 0 there. The divisions are done beforehand, on
   the factors, in machine arithmetic (for a binomial coefficient, m! is taken out of the m
   factors prime by prime, by Legendre's formula), and R only multiplies and adds. A prototype with
   `integer` and `modular` was measured before the list was proposed: C(100 000, 50 000) in ℤ in
   5 ms, C(10⁷, 5 · 10⁶) in 𝔽ₚ in 0.4 s.
2. **Each number bears its name of number** — `factorial`, `falling_factorial`, `binomial`,
   `subfactorial`, `stirling_second`, `bell`, `catalan` — and not the name of what it counts
   (`arrangements`, `combinations`, `derangements`). A number counts several families (the Catalan
   numbers: Dyck paths, binary trees, triangulations), and the names of objects are needed by the
   classes of objects to come, where they are exact: `combinations(10, 3)` will be the set of the
   120 parts, and `cardinal<R>(combinations(10, 3))` its number. Known limit: who looks for
   “arrangements” finds `falling_factorial`; the page gives the correspondence.
3. **The functions are in `lever::combinatorics`** (S72: a catalogue; and `binomial`, `multinomial`
   also name laws of `probability`), **alias `combin`** (S73): the abbreviation of the field in the
   titles of its journals (*J. Combin. Theory*, *Electron. J. Combin.*), the one of the earlier
   repository (its decision 23), of the same make as `proba`. `combinat` (Sage, Maple, R) was the
   other candidate; `comb` is the binomial coefficient itself in Python. To review with the
   classes, which will use it most. `lever::permutation` stays in `lever::` (S75).
4. **The first list is ten numbers**: `factorial`, `falling_factorial`, `rising_factorial`,
   `binomial`, `multinomial`, `subfactorial`, `catalan`, `stirling_first`, `stirling_second`, `bell`
   — those that leave no question of design open, and that the statistics of a permutation and the
   cardinals of the classes need. A second circle (double factorial, Eulerian, Lah, Narayana,
   Motzkin numbers, Euler's zigzag numbers, Fibonacci…) comes after, submitted apart: `euler` names
   three things, Fibonacci may belong to number theory, the Bernoulli numbers count nothing.
   **The numbers with no name of their own** (the partitions of an integer, the multisets, the
   involutions) are not in the catalogue: each will be the cardinal of its class.
   **`stirling_first` is unsigned**: every function here counts; the signed number is a coefficient
   of a polynomial.

**To review** (signatures, written from what precedes and not submitted one by one):

- *The arguments are `std::uint64_t`*: an argument is a size, the result is what grows. A negative
  literal converts silently (`binomial<R>(-1, 2)` is C(2⁶⁴ − 1, 2)), as for every unsigned
  parameter of the language; the other way, a signed parameter with a narrow contract, was not
  taken, so that every contract stays wide.
- *Every contract is wide*: a family with no object has 0 of them (`binomial<R>(3, 5)`), an empty
  case is 1. The one refusal is a sum of the parts of `multinomial` that leaves 64 bits
  (`lever::outside_domain`); a result too large for the memory is the allocation's failure.
- *R is `lever::ring`*, with no default: a machine integer is no ring (S2) and `factorial<int>(5)`
  does not compile; `double` waits for the rule of the approximate numbers (S44).
- *An integer is given to R as `R(int)`*, by digits of 30 bits — as the coefficients of a
  polynomial and the factors of a unit already are — although the protocol of a ring only names
  `R(0)` and `R(1)`. Stating in the protocol that `R(n)` is the image of n, for every `int`, is to
  decide with the user.
- *The order of a permutation*, announced with the counting in S75, waits for the cycle type (it
  is the least common multiple of the lengths of the cycles), with the classes.

**Checked** against SymPy and Python's `int` (`tools/references/counting.py`: 616 values, every
small argument and arguments at the ends of 64 bits), in ℤ, ℚ, 𝔽₇, 𝔽ₚ, ℤ/12ℤ and ℤ/2³²ℤ; by the
identities that tie the functions together; and in three rings of a user (S67), which replaces the
exception that S75 had listed.

## S77 — The classes of objects: a protocol in two levels, a type per mathematical object, the order of the type, two forms of a rank (2026-12-15, decided by the user)

**Why.** Third part of `combinatorics` (S75): after the numbers (S76), the objects themselves — to
list them, to tell whether an object is one of a family, to number them. The design was submitted
to the user question by question before anything was written.

**Decided with the user**, in this order.

1. **A class is a value with a protocol in two levels** (set aside: five operations asked of every
   class; no class, functions by family as the standard library has). Every class gives its
   cardinal, membership and its objects in a fixed order. A *ranked* class adds the rank of an
   object and the object of a rank — which draw uniformly, cut a listing in blocks, keep an object
   as a number, without listing. Two levels because a rank at a fair cost does not exist for every
   family, and a class does not promise what it cannot keep.
2. **A type per mathematical object, not per family** (set aside: a type per family; one sequence
   of indices for everything). `lever::permutation` (permutations, derangements, later
   involutions); a sequence of natural numbers (arrangements, words, later compositions and Dyck
   paths); a part of {0, …, n − 1} (combinations, all parts); later a partition of a set and a
   partition of an integer. The type says what kind of object; the class says which ones. A
   combination is a part — {3, 17} is {17, 3} —, an arrangement an injective sequence, a
   derangement a permutation.
3. **The classes work on {0, …, n − 1}, always** (set aside: on the elements of the user): what they
   give is made of indices, applied to one's own sequence by a function, as `permute` does. No
   question of repeated elements ("AAB"), the order and the rank are those of the indices, and an
   object is small. A view over the user's sequence may come above, later. The indices start at 0.
4. **The order belongs to the type, not to the class**: every class of one type lists its objects
   in the order of the type, and `x < y` says "x is listed before y" in any of them. The order of a
   dictionary for the sequences and for the permutations (on their images: `lever::permutation`
   gets `<=>`); **for the parts, the colexicographic order** — a part is ranked by the number
   Σ 2ⁱ over its elements, its binary writing — so that all the parts and the combinations have one
   order, and the rank of a combination does not depend on n (the combinatorial number system:
   Knuth, The Art of Computer Programming, vol. 4A, §7.2.1.3). Known limit: it is not the order of
   Python's `itertools.combinations`. Orders of least change (Gray codes) may come as classes of
   their own.
5. **Two forms for a number of objects and for a rank** (set aside: the machine form alone, which
   leaves the large classes without rank; the ring alone, which makes a table indexed by the rank
   slow and awkward). The machine form — `c.size()`, `rank(c, x)`, `c[i]`, in `std::uint64_t` — is
   checked: a class knows from its construction whether its cardinal fits in 64 bits, and the form
   is refused on a larger class, never wrong; which is why it does not contradict S76, where a
   machine integer is refused as a ring for its silent overflow. The form in a ring —
   `cardinal<R>(c)`, `rank<R>(c, x)`, and `c[r]` for r in a ring that is ordered — holds for a class
   of any size.
6. **The first lot**: `permutations(n)`, `arrangements(n, k)`, `words(n, k)`, `combinations(n, k)`,
   `subsets(n)`, all ranked, and `derangements(n)` as the first class that is not, so that the first
   level of the protocol is exercised from the start. Two pull requests: the protocol, the
   sequence and the four classes of sequences and permutations (this one); then the part and its
   two classes. After them: the involutions, the multisets, the compositions, the Dyck paths, the
   two partitions with their types; the numbers with no name of their own come with their classes
   (S76).
7. **The names.** The sequence is `combin::word`, the part `combin::subset` — "for the moment": the
   user hesitated with `index_sequence` and `index_set`, and the assistant then recommended `word`
   with `index_set` (a part is always made of indices, and `subset` names a relation to a set that
   the type does not know). To raise again if the part comes to serve outside combinatorics (the
   minors of a matrix, the marginals of a law); a renaming before v1 is mechanical. Neither type
   knows n: the class carries it. Both are in `lever::combinatorics` (S72: common words; `word`
   already names a machine word in `big_integers`), where the user had asked why `permutation` has
   no namespace: S72 applies name by name. The operations: `cardinal<R>(c)`, `c.size()`,
   `c.contains(x)` (as `sets::interval`), `rank(c, x)` — the word of the field, and of mathematics
   for a matrix too: the two functions differ by their arguments —, `c[i]`, and `select(x, v)` for
   the function that applies an object to a sequence of the user, a view that copies nothing.

**To review** (written from what precedes, not submitted one by one):

- *The concepts* are named `combinatorial_class` (the term of Flajolet and Sedgewick, Analytic
  Combinatorics, 2009) and `ranked_class`. A class also offers the members `cardinal<R>()` and
  `rank(x)`, `rank<R>(x)`, which the free functions call.
- *A listing is an input range*: the iterator holds the object that it shows and steps in place; a
  class is a range of the standard library, without `<iterator>` in its header.
- *The errors*: a rank that is none of the class, an object that is none of the class, the machine
  form on a class of 2⁶⁴ objects or more are `lever::outside_domain`, always checked (the check is
  small beside the work; charter §4.4). No function says without an exception whether a class has
  a machine size.
- *`select` checks its indices once*, when the view is made (`lever::outside_domain`); the view of
  a temporary word keeps the word; a temporary sequence is refused at compile time.
- *A word and a permutation give `data()`*, so that each is made from the other by the constructors
  that take a contiguous sequence (`lever::permutation(w)`, checked; `combin::word(s)`).
- *The object of a rank given in an ordered ring* only compares, multiplies and subtracts: each
  digit of the rank is found by bisection (k · log₂ n products), so that the type of the rank needs
  no division. A rank that is no whole number is refused.
- *The costs*: the rank and the object of a rank of an arrangement or of a permutation are O(k²)
  (the code of the letters by counting), which the arithmetic of a rank of that size costs anyway.
- *The derangements are listed directly*, from one to the next. The user had been told that they
  would be the permutations filtered, "about e permutations for each derangement": true on
  average and wrong as a design — the (n − 1)! permutations that fix 0 come first, all together, and
  the first derangement of 25 elements would never come. A trial that did not end showed it before
  the code was pushed. What makes the direct step possible: images given to the first places, none
  fixed, can always be completed into a derangement, unless one place is left with its own
  element (Hall's condition). The user had also been told that the known ranks of the derangements
  are heavy or leave the order of a dictionary: too strong — the numbers of permutations with j
  given places not fixed, Σ (−1)ⁱ C(j, i) (m − i)!, rank them in that order; the class may become
  ranked.
- *SymPy lists no derangement of the empty set* (`generate_derangements([])`) where its
  `subfactorial(0)` is 1; the library follows the definition (the empty permutation fixes nothing),
  and the generator of the reference vectors writes that case.

**Checked**: the whole listings of the small classes and ranks beyond 64 bits against Python's
`itertools` and SymPy (`tools/references/classes.py`); the conformance suites
(`notions/combinatorics/conformance.hpp`: membership, the order, the number of objects, the rank as
the place in the listing, the two forms of a number against each other in ℤ/2⁶⁴ℤ) on every small
class and on large ones; constant evaluation.

## S78 — The subset: a finite set of natural numbers; each operation of sets by an operator and by a name; its two classes (2026-12-15, decided by the user)

**Why.** Second pull request of the first lot of classes (S77, item 6): the part of {0, …, n − 1}
and its classes, `combinations` and `subsets`. The interface of the type was submitted to the user
before it was written, as promised with its name (S77, item 7).

**Decided with the user.**

- **Each operation of sets has an operator and a name**: `s & t` and `intersection(s, t)`, `s | t`
  and `union_of(s, t)`, `s - t` and `difference(s, t)`, `s ^ t` and `symmetric_difference(s, t)`. The
  assistant had proposed the operators with `intersection` alone (the name that `sets` already
  has); the user asked "why not both, operators and names": one name among four was lopsided. The
  operators are for short formulas, the names for the code written on sets in general and for whoever
  does not know the convention; Python's sets give both. Elsewhere in the library an operation has
  one writing; the sets are the exception, the two conventions being both established.
  `sets::interval` may get `&` by symmetry.
- **The union is `union_of`**, `union` being a word of the language (set aside: `unite`, a verb
  among nouns; `set_union`, which would call for `set_intersection`). The name is chosen for `sets`
  too, the day it has unions.
- **Inclusion is `s.subset_of(t)`**, as for the intervals: `<` is taken by the order of the type
  (S77, item 4), so `s <= t` cannot be inclusion as in Python.

**To review** (written from what precedes, not submitted one by one):

- *An element written twice counts once*: `subset{3, 3, 17}` is `subset{3, 17}`, as in mathematical
  notation — said to the user with the interface, who did not contest it.
- *The interface*: `size()` (the number of elements), `is_empty()`, `contains(i)`, the elements
  increasing (`begin`, `end`, `data`), `==`, `<=>`, `subset_of`, the four operations and their
  compound assignments, `complement(s, n)` — which takes n, since the type does not know it —,
  `select(s, v)`. A subset and a word are made from each other by the constructors that take a
  contiguous sequence.
- *A subset is a set for `sets`*: it passes `check_set_operations`, the conformance suite written
  for the intervals — a type of another library, with nothing added to the suite.
- *The storage*: the elements increasing, at the end of a room that a class may have made larger,
  so that `subsets(n)` goes to the next subset — a counter in base 2 — without moving the elements
  that stay.
- *The ranks*: for a combination, the combinatorial number system, C(c₁, 1) + … + C(c_k, k); in 64
  bits the binomial coefficients are computed exactly, each from the one before by a product and an
  exact division, and their overflow is detected. For a subset, Σ 2ⁱ.
- *`check_ranks_in<I>(c)`*, a third conformance suite: the ranks given in an ordered ring, which the
  concept `ranked_class` cannot ask for every such ring and which `check_ranked_class` therefore
  did not check. It was written after an error that it would have caught — the subset of a rank
  given in ℤ came out with its elements decreasing —, found by the test of the listings, and it now
  runs on every ranked class.
- *The compile probe of the library* is 420.9 M instructions with the six classes, within its budget
  of 460 M (91 %): the next notion will probably raise it.

## S79 — Uniform draws in a class: one experiment, several views; the shuffle from the first element on (2026-12-15, decided by the user)

**Why.** The classes of objects (S77, S78) call for their uniform draws: it was the first reason
given for the ranks. The user chose them as the next step; the design was submitted question by
question.

**Decided with the user.**

1. **The draw only, in `random`** — a function that gives an object of a class with the exact
   uniform law. **The law on a class, in `probability`, waits for its own discussion**: a law is a
   probability measure on the line (S23), with a distribution function, quantiles and moments,
   which a law on a finite set of objects has not; what a law outside the line is also concerns
   the multivariate laws still to transplant. The assistant had first said that the step would
   "transplant two laws of the earlier repository on the way": it does not.
2. **One experiment, several views.** A first proposal — by the rank, by an algorithm of each
   class, or both — listed techniques; the user asked for more thought. All correct algorithms
   give the same law; what differs is what the draws promise each other. The draws follow what one
   does with a pack of cards: it is shuffled, cards are dealt, a hand is looked at.

   - the *permutation* is the pack shuffled;
   - the *arrangement* is the k cards dealt, in order: the beginning of the permutation;
   - the *combination* is the hand: the set of these k cards;
   - the *derangement* is a shuffle started again as soon as a card falls at its own place;
   - the *word* is k letters drawn independently (with replacement), and the *subset* keeps each
     element with probability ½.

   On the same words of the generator, `rnd::shuffle(v, g)` applies the permutation of the class,
   the arrangement is its beginning and the combination the set of the arrangement: identities,
   which become commitments. With `select` they give the samplings of statistics: without
   replacement (a combination), the same in order (an arrangement), a bootstrap resample (a word of
   n letters among n). k elementary draws, a memory in k even for a huge n, no big integer.
   **Any other ranked class of fewer than 2⁶⁴ objects is drawn by its rank** (one word of the
   generator, then the object of that rank), which keeps the promise of S77: a ranked class has its
   uniform draw with no code of its own.

   Set aside: *the object of a uniform rank, digit by digit* (the rank of a word, of an arrangement
   or of a permutation has digits, uniform and independent when the rank is uniform) — a neat tie
   with the order of the listings, for which no use was found, slower to decode, and without digits
   for the combinations; *independent specifications*, each class with its best known algorithm
   and no promise between them.
3. **The shuffle goes from the first element on**: `rnd::shuffle` exchanges the element i with the
   element i + `uniform_below(n − i, g)`, for i from 0 to n − 2. It settled the last element first
   (Knuth's algorithm P; Python and NumPy do too), and the cards dealt would have been the last ones
   of the sequence, read backwards. Now every identity is direct: the shuffle puts at the place i
   the element s(i), the arrangement is s(0), …, s(k − 1). A breaking change of a published function
   — for one seed the shuffle gives another order —, chosen for the cleaner statement, as nothing
   is held back before v1 to spare a change; the law is the same, and so is the consumption of words (the
   draws of `uniform_below`, of bounds n, n − 1, …, 2 in that order). s(i) is the element that comes
   to the place i: with `permute`, which pushes the element i to the place s(i), the shuffle is
   `permute(inverse(s), v)`.

4. **Each class says how an object is made from choices; `random` has one function** (set aside:
   the classes publish their parameters, and `random` holds one algorithm for each). A choice is a
   number below a bound m; `from_choices(c, choose, x)` makes in x the object of c that a sequence
   of choices gives, and returns false when the choices are refused (the derangements, at a card
   that comes to its own place). No generator is named in `combinatorics`: `rnd::uniform_in(c, g)`
   gives the choices `uniform_below(m, g)`. It is the mathematical statement — the uniform law on
   the class is the image of the uniform law on the choices, by a map whose fibres all have the same
   size —, and that map is an object of combinatorics. Hence: the law is checked with no generator,
   by going through every sequence of choices and counting (as the shuffle already was); the
   identities of item 2 are statements of combinatorics; a new class, or a class of the user,
   brings its making with it. The choices:

   | Class | Choices asked | Object made |
   |---|---|---|
   | `permutations(n)` | of bounds n, n − 1, …, 2 | the pack shuffled |
   | `arrangements(n, k)` | the first k of these | its first k cards |
   | `combinations(n, k)` | the same | their set |
   | `words(n, k)` | k, of bound n | the k letters |
   | `subsets(n)` | n, of bound 2 | the elements whose choice is 1 |
   | `derangements(n)` | those of the shuffle | the pack, or a refusal at the first card at its own place |
   | any other ranked class | one, of bound its number of objects | the object of that rank |

   A subset costs n words of the generator, one for each element, where reading the bits of a word
   would cost n/64: the convention of `rnd::bernoulli_trial` (a coin costs a word), and the subset
   is then the places of the letters 1 of the word drawn in `words(2, n)`.
5. **The names**: `rnd::uniform_in(c, g)` — in the family of `uniform_below(n, g)`: uniform below n,
   uniform in c (set aside: `uniform`, the name of the law in `probability`; `draw` and `sample`,
   verbs that do not say the law) —; `from_choices(c, choose, x)`, a free function that calls the
   member of the same name, as `cardinal` and `rank` do (set aside: `dealt`, right for cards and
   wrong for a word; `pick`; `decode`); `lever::conformance::check_choices(c)`.

**To review** (written from what precedes, not submitted one by one):

- *What makes the law uniform, as the suite checks it*: every object comes from the same number of
  sequences of choices, and the sequences that are not refused all ask the same bounds in the same
  order — the second condition makes the first one enough.
- *No choice is asked of a bound 1* (a pack of one card, an alphabet of one letter), so that the
  permutation and the arrangement of n among n read the same n − 1 choices.
- *The pack is not laid out when it is much larger than the deal* (more than four times it, and 64
  cards): the places that an exchange has touched are kept in a table, k cards cost a memory in k,
  and the cards are the same either way — checked on scripted choices and by the suite.
- *A class with no object refuses always*, and `uniform_in` checks it first
  (`lever::outside_domain`); a ranked class of 2⁶⁴ objects or more with no making of its own is
  refused too, by the machine form of its number of objects.
- *The derangements read about 1.7 n draws on average* (measured: 1.68 n for n = 10, 1.73 n for
  n = 100), the shuffle being left at the first card at its own place.
- *`random` now depends on `combinatorics`*, which its public header includes: its compile probe
  goes from 367.8 M to 427.9 M instructions, within its budget of 740 M; that of `combinatorics` is
  433.9 M, within 460 M (94 %); `probability`, which includes the notions of `random` that it uses,
  is unchanged.

## S80 — A measure is defined on a family of sets: the semiring of sets, the finite unions, the cartesian product as one notion (2026-12-15, decided by the user)

**Why.** The transplant resumes with the constructions of measures. It is no mechanical one: the
earlier measures were densities in double against reference measures; those of this repository
(S20) are functions of sets with exact masses, given on the intervals of the line. S20 had listed
what was left and why: the product measure and the tensor power "need cartesian products of sets:
boxes"; the convolution is not computed from the masses of intervals; the weighted sum is done
(`c * μ`, `μ + ν`). The product itself is a line — (μ ⊗ ν)(I × J) = μ(I) · ν(J), exactly —; the work
is in the question before it.

**Decided with the user**, question by question.

1. **One notion: a measure is defined on a family of sets**, each measure saying the type of the
   sets that it measures — the intervals of the line, the boxes of ℝⁿ, the rectangles of a
   product, the parts of a finite set (set aside: one more notion for each space). "For its
   closeness to mathematics": it is the statement of Carathéodory's extension, on which S20 rests,
   and it will hold the law on a class of objects (S79), which a notion tied to the line could
   not. The laws that exist stay what they are, measures whose sets are intervals. The `measure`
   concept is revised in the next pull request.
2. **The family is a semiring of sets, and the difference of two of its sets is a finite union**
   (set aside: the least that `sets` had — membership, intersection, inclusion —, which would have
   left each family to cut its sets by hand in the suite of the measures). The user hesitated
   between the semiring alone and the ring of the finite unions; what decided: the "small list of
   disjoint pieces" that a difference gives *is* a finite disjoint union, so that the semiring
   alone would have invented a type to be replaced. So `sets::finite_union<S>` exists from now, in
   its first form — what `difference` gives, its pieces, membership —, and its algebra (unions,
   intersections, differences, equality; the measure of a finite union) comes in a pull request of
   its own, right after the product measure. It will serve the events of `probability`
   (`X < 0 || X > 1`), whose exact probability is announced and missing, and the suite of the
   measures, which states μ(A ∪ B) + μ(A ∩ B) = μ(A) + μ(B) only when A and B meet. Known costs: the
   type allocates; the finite unions of boxes have no normal form (their equality will be "A ∖ B and
   B ∖ A are empty").
3. **The cartesian product is one notion.** A first proposal — a general product with tuples as
   points, and a power with arrays — had two types of points for A² and a product that was not
   associative, listed as "costs"; the user asked for something more coherent. The fault was to
   let the containers of the language define mathematical objects. Three rules instead, each an
   identity of mathematics that the library makes true:

   - *the power is a product*: `power<n>(A)` is the product of n sets A, equal to `product(A, …, A)`;
   - *the product is associative*: a factor that is a product is spliced in —
     `product(product(A, B), C)` is `product(A, B, C)` —, a product is one flat list of factors, and
     the product of one set is that set;
   - *the set does not choose the type of its points*: a point is whatever has n coordinates (the
     coordinates themselves, a tuple, a pair, an array), as an interval takes any number that
     compares with its bounds; the membership is the conjunction of those of the coordinates, a
     `lever::tribool` when one may not be decided.

   The type of a value drawn is chosen where a value is made, in `probability`. A product kept
   whole as one coordinate (points ((x, y), z)) is not written any more; mathematics identifies
   them too. No operator: `I * J` would read as a product of intervals in interval arithmetic.
4. **The names**: `sets::product(A, B, …)`, `sets::power<n>(A)` ("power set" is the set of the
   parts in English; it is `subsets` in `combinatorics`, so the risk is small; `cartesian_power`
   was the other candidate), `sets::product_set<…>` for the type, `sets::finite_union<S>` (set
   aside: `elementary_set`, the term of the theory, to be known beforehand; `disjoint_union`, which
   is also the sum of two sets), the concept `sets::semiring_of_sets<S>`, and the operations as for
   `combin::subset` (S78): `intersection`, `union_of`, `difference`, with `&`, `|`, `-` to come.

**To review** (written from what precedes, not submitted one by one):

- *A product holds a family of sets*, a `std::tuple` of sets of different types or a `std::array` of
  n sets of one type (what `power` gives): two storages behind the one notion, which compare with
  each other and hold the same points. The factors are read as those of a tuple (structured
  bindings, `get<i>`). A power whose n is known at run time, or large, will be a third storage.
- *The normal form of a product*: an empty factor empties it, and the empty product has all its
  factors empty, so that `==` is the equality of sets.
- *The difference of two products* is the disjoint union, over k, of the
  (A₁ ∩ B₁) × … × (A_{k−1} ∩ B_{k−1}) × D × A_{k+1} × … × Aₙ for D a piece of A_k ∖ B_k: written once, for
  factors of any semiring — the product of semirings is a semiring.
- *A set has no type of points of its own*: membership takes what compares; a measure will say its
  `value_type` where it needs one.
- *A finite union has no equality yet*: it comes with its algebra. A set of the family is the union
  of one piece, implicitly.
- *The compile budget of `sets` is raised*, from 450 M to 1300 M instructions: its probe goes from
  226 M to 659 M with `<tuple>`, `<array>` and `<utility>`, which the product needs to take the
  points that the standard library writes (S20 had kept them out, when the budgets were by level).
  The budget does not bend an interface; and the libraries that include the intervals alone do not
  pay (`measure_theory`: 237 M to 241 M).
- *A const aggregate whose member allocates* is refused by GCC 14 in constant evaluation ("modifying
  a const object"), where Clang accepts it: a side of an interval of rationals built `const` in the
  difference. Found by compiling with GCC before pushing; the side is no longer const.
- *`difference` for `combin::subset`* gives a subset (S78): the parts of a finite set are a ring,
  where a difference is one piece; they are not yet a `semiring_of_sets` in the sense of the
  concept.

**Checked**: the differences of 380 pairs of intervals against `tools/references/sets.py`, which
reads the number of pieces and the membership from witnesses, never comparing sides; the suite
`check_semiring_of_sets` on intervals of doubles, ints, integers and rationals, on a product in ℚ × ℤ
and a power in ℝ³, and against a type whose difference is wrong; the suite of the operations on sets
on the products; constant evaluation.

## S81 — The measure on a family of sets, and the product measure (2026-12-15, decided by the user)

**Why.** Second pull request of the constructions of measures (S80): the notion of a measure leaves
the line, and the product measure with it.

**Decided with the user**: the names `meas::product(μ, ν, …)` and `meas::power<n>(μ)` — the same
words as for the sets (S80), for the same constructions: `meas::power<3>(λ)` measures
`sets::power<3>(I)`. Set aside: `tensor_power`, the name of the earlier repository and the term of
the theory, which would have broken the parallel; nothing else is called a tensor in the two
libraries.

**What follows from S80** (written from it, to review):

- *The concept `measure`* asks for the type of the sets that a measure measures — `set_type`, a
  `sets::semiring_of_sets` — and for the ring of its masses, and μ(A) for a set of that type. It
  asked for `value_type` and measured `sets::interval<value_type>`. **A type that models the concept
  now declares `set_type`**: a breaking change of a published concept. The measures on the line
  keep `value_type`, the type of their points; the five exact laws of `probability` that are
  measures declare `set_type = sets::interval<value_type>` and are otherwise unchanged.
- *The constructions*: `c * μ`, `μ + ν` (same sets, same masses) and `restriction(μ, B)` hold on any
  family; `pushforward` stays on the line (an image of a product needs maps between products: the
  projections, for the marginals, to come). `total_mass(μ)` is μ of the whole space, for the
  families that have one (`entire()`: the line, a product of lines — added to `sets::product_set`).
- *The product measure*: (μ₁ ⊗ … ⊗ μₙ)(A₁ × … × Aₙ) = μ₁(A₁) ⋯ μₙ(Aₙ), in [0, +∞] with 0 · ∞ = 0, which
  `extended_nonnegative` already had: a set that one factor does not see has no mass. One notion,
  as the product of sets: the power is a product (it measures what `product(μ, …, μ)` measures); the
  product is associative (a factor that is a product is spliced in; of one measure, that measure);
  a product of sets is measured however it is written. A `product_measure<F>` holds a family of
  measures, a `std::tuple` or a `std::array`, as `sets::product_set` holds a family of sets; its
  factors have the same ring of masses, each its own family of sets (λ ⊗ the counting measure of ℤ).
- *The conformance suite* has two forms. On any family, `check_measure(μ, draw_set)`: μ(∅) = 0,
  monotony, and additivity as μ(A) = μ(A ∩ B) + the sum of the μ of the pieces of A ∖ B — the law
  that the semiring makes statable for every family. On the line,
  `check_measure(μ, draw_interval, draw_point)` adds the additivity at a point and the modularity
  of two intervals that meet, as before.
- *The compile budget of `measure_theory` is raised*, from 470 M to 1300 M instructions: its probe
  goes from 241 M to 673 M with the product of sets and `<tuple>`, `<array>`, `<utility>`, as that of
  `sets` did (S80). `probability`, which includes the notion of a measure and not the product, is
  unchanged (1856 M of 3700 M).
- *For exact laws*, the product is the joint law of independent variables, as a measure: the
  probability of a rectangle. A law of several variables — its draws, its moments — is not here: it
  is the question of the law outside the line (S79).

**Checked**: the masses of 150 rectangles against `tools/references/measure_theory.py` — the points
of ℤ² in a rectangle counted one by one, where the library multiplies two counts —; the conformance
suite on rectangles for λ ⊗ λ, λ ⊗ δ, δ ⊗ δ, sums, multiples and restrictions of products, the
counting measures of ℤ², λ ⊗ counting, λ³, and against the square of the area; the identities of the
product on drawn rectangles (bilinearity, the restriction to a rectangle as the product of the
restrictions, associativity, the power as the product); the joint law of a Bernoulli and a uniform
law; constant evaluation.

## S82 — The ring of the finite unions, and the measure of a finite union (2026-12-15, decided by the user)

**Why.** Third pull request of the constructions of measures (S80, item 2: the finite unions exist
from the first pull request in their first form, their algebra and the measure of a finite union
come right after the product measure).

**Decided with the user**: **a measure takes a finite union as it takes a set, μ(a | b)** — the
notation of mathematics and of S20 ("μ(I), written as in mathematics"). A function additive on a
semiring extends in one way to the ring of its finite unions; a measure that could not measure a
union would be a premeasure left half done. The extension is written once, in a base class of
`measure_theory`, `meas::additive_extension`, from which every measure derives, bringing its call
into scope with one line (`using meas::additive_extension::operator();`); the concept `measure` asks
for it. Set aside: a free function (`meas::mass(μ, a)`), which would change nothing in the measures
but would write the measure of a union otherwise than that of a set. Known cost: the concept changes
a second time in two pull requests; neither is in a release yet, and they go out together.

**What follows** (written from it, to review):

- *The algebra of the finite unions*: `|` and `union_of`, `&` and `intersection`, `-` and
  `difference`, `^` and `symmetric_difference`, their compound assignments, `complement` where the
  family has a whole space, `subset_of`, and `==`, the equality of sets — two finite unions are equal
  when neither has a point that the other lacks (A ∖ B and B ∖ A empty). The operations take sets of
  the family and finite unions alike; between two sets of the family the intersection stays a set of
  the family and the others are finite unions. The operators and the names are those of
  `combin::subset` (S78).
- *The normal form on the line*: the pieces of a union of intervals are kept in increasing order,
  two that touch — whose union is an interval — made one, so that the union of [0, 3] and [4, 6] in ℤ
  is [0, 6]. It is found by the type of the sets (`simplify`, a friend of the interval); the unions
  of products have none, the same set being cut in several ways, and their equality is that of sets.
- *The extension* is written with an explicit object parameter (C++23, "deducing this"), which the
  five compilers of the Project file accept; it sums μ over the pieces.
- *The conformance suites*: `check_semiring_of_sets` checks the laws of the ring that the semiring
  generates (membership of a union and of a symmetric difference, the pieces of a union disjoint,
  A ∪ B = B ∪ A, (A ∪ B) ∖ B = A ∖ B, A Δ B = (A ∪ B) ∖ (A ∩ B), (A ∪ B) ∩ A = A); `check_measure` checks
  μ(A ∖ B) + μ(A ∩ B) = μ(A) and μ(A ∪ B) + μ(A ∩ B) = μ(A) + μ(B) on any family, which replaces the
  modularity that it checked on the line only when the two intervals met. Both refute the faulty
  types of their tests by these laws, in earlier cases than before.
- *The events of `probability`* (`X < 0 || X > 1`) are finite unions of intervals: their exact
  probability is now within reach, not yet written.

**Checked**: the union in its normal form, the symmetric difference and the complement of 380 pairs
of intervals against `tools/references/sets.py`, which counts the runs of witness points; the
measure of the union of 200 pairs of intervals against `tools/references/measure_theory.py`, by
inclusion and exclusion there and by the pieces here; the laws of a ring on unions of up to four
intervals of integers against the definitions; unions of rectangles, whose equality holds however
they are cut; the area of a union of rectangles against inclusion and exclusion; constant
evaluation.

## S83 — The convolution: exact on ℤ for finite measures bounded below, and with a Dirac mass on the line (2026-12-15, decided by the user)

**Why.** Last pull request of the constructions of measures (S80). μ ∗ ν is the image of μ ⊗ ν by
(x, y) ↦ x + y; the set {(x, y) : x + y ∈ A} is no rectangle, so the masses of the product on the
rectangles do not give it in general (S20 had said so).

**Decided with the user**: **(a) now, (b) later.** (a) Measures on ℤ, finite, whose support is bounded
below, by their masses of points — the exact discrete laws, and Dirac shifts. (b) Piecewise
polynomial densities with finitely many atoms, a family closed under convolution and exact over ℚ
(the convolution of two uniform laws is a trapezoid): it needs a notion of density, which S20 set
aside, a foundational question for `probability`, to be discussed of its own. Set aside: (c) the
identities between laws of the earlier repository (normal + normal), which hold for approximate
laws, not measures here.

**What follows** (written from it, to review):

- *No new operation is asked of a measure*: the mass of a point is that of an interval,
  μ({k}) = μ([k, k]), and (μ ∗ ν)(A) = Σᵢ μ({i}) ν(A − i), over i from the lowest point of μ to the upper
  bound of A less the lowest point of ν — a finite sum. An A that is not bounded above is measured
  through its complement, μ(ℤ) ν(ℤ) less the mass of ℤ ∖ A. A convolution is a measure on ℤ again: it
  convolves.
- *The lowest point of each support* is found at the construction, from 0 outwards, doubling the step,
  then by bisection: only points near the support are asked. A first version bisected the whole range
  of a 64-bit integer, and asked the geometric law its probability at points near 2⁶²: exactly
  (1 − p)^k, with billions of digits — a trial that did not end showed it before anything was pushed.
- *The contracts*: both measures finite (`lever::outside_domain`, checked at the construction); their
  supports bounded below — checked for a machine integer (a mass below its least value is refused),
  a precondition for an unbounded type such as `lever::integer`, where the search would not end, and
  which every finite measure of the library keeps; the sum of the lowest points a value of the type.
  The zero measure convolves into the zero measure.
- *On the line*, `convolution(μ, δₐ)` and `convolution(δₐ, μ)` are the image of μ by x ↦ x + a
  (`pushforward` by an `affine_map`), for a measure on the line of an ordered field; δₐ ∗ δ_b = δ_{a+b}.
- *The name* is `meas::convolution`, with no operator: `*` is the multiple of a measure (`c * μ`).

**Checked**: 200 intervals against `tools/references/measure_theory.py`, which forms the convolution
of two measures on ℤ from the pairs of their atoms where the library sums μ({i}) ν(A − i); the
identities of the laws — the sum of two dice, binomial(3, p) ∗ binomial(5, p) = binomial(8, p) on 1156
intervals, Bernoulli ∗ Bernoulli ∗ Bernoulli = binomial(3, p), geometric ∗ geometric = (k + 1) p² q^k —;
the conformance suite on convolutions, their multiples, sums and restrictions; the shift on the line;
the refusal of an infinite measure; constant evaluation.


## S84 — The probability of an event, exact; probability, expectation, variance and covariance named by whole words (2026-12-15, decided by the user)

**Why.** First step of the probability that follows the constructions of measures, in the user's
order: (b) the exact probability of events, then (a) the remaining laws by family, then (c) the laws
outside the line. Events existed (S48: `X > 2`, `lever::equal(X, 3)`, joined by `&&`, `||`, `!`), and
their probability was only estimated, by `proba::mean(A, g, n, lever::approximate)`.

**Decided with the user**, in two questions.

- *E1, which events have an exact probability*: **(b) several independent variables, each compared
  with constants, the comparisons joined freely**. Then P(A) = (L_X ⊗ L_Y ⊗ …)(S), S a finite union
  of rectangles. Set aside: (a) a single variable, P(A) = L(S) for S a finite union of intervals —
  barely cheaper, and (b) covers every event written with constants; (c) the comparisons between
  variables and the expressions (X < Y, X + Y > 3), which need the law of an expression (a
  convolution, an image): a step of its own.
- *E2, the names*: **(B) whole words in the library, the notation in the user's code**:
  `proba::probability(A)`, `proba::expectation(X)`, `proba::variance(X)`, `proba::covariance(X, Y)`,
  four function objects, so that `constexpr auto const& P = proba::probability;` gives the notation of
  the blackboard in one line, `P(X > 2 && Y <= 1)`. The rule of the aliases of namespaces (defined by
  the user, never by the library), applied to functions. Set aside: (A) `proba::P`, `proba::E`,
  `proba::Var`, `proba::Cov` in the library — `P` is the template parameter of the real type of every
  law (80 occurrences in 21 headers), where the object would be hidden and `P(1)` would mean two
  things, as in the user's templates; the library has no upper-case name; (C) both, synonyms, with
  the faults of (A). Asked first between `proba::probability` and `proba::P`, the user found both
  good and asked for the best solution, the notations of expectation, variance and covariance
  included.

**What follows** (written from it, to review):

- *One name per quantity, exact or estimated* (S27): `probability(A)` is exact, untagged;
  `probability(A, g, n, lever::approximate)` estimates it by Monte Carlo for any event;
  `expectation(X, g, n, lever::approximate)` is what `proba::mean` was — a breaking change. The members
  `L.mean()` and `L.variance()` of a law stay: the mean of a law, the expectation of a variable.
- *The algorithm*: the line of each variable is cut at its distinct constants t₀ < … < tₖ₋₁ into
  2k + 1 pieces, the points and the open intervals between them, numbered in the order of the line, so
  that X r tₘ holds on the piece c exactly when c r 2m + 1 — the comparisons become comparisons of
  piece numbers, for a line of ℤ or of ℝ alike, with no representative point (none at the ends of a
  machine integer). The masses of the pieces are the law's masses of intervals, L(I). P(A) sums, over
  the pieces of the variables taken one after the other, the products of the masses where A holds,
  stopping as soon as the pieces chosen decide A — Kleene's three truth values, false, true, unknown —
  and skipping the pieces of mass 0. A variable that occurs in several comparisons is one coordinate;
  c r X is read X r' c. Cost: at most Π (2kⱼ + 1) products.
- *What is exact*: the comparisons of a `variable<L>` of an exact law (`exact_law<L>`) with a constant,
  the laws sharing their real type; a trait reads the type of the event. Any other event — a law over
  `double`, X < Y, X + 1 > 2, a mixture of fields — is refused by a deleted overload whose template
  parameter names the rule (`an_exact_probability_needs_variables_of_exact_laws_compared_with_constants`).
  Today the laws on ℝ over an exact field have no variable (no exact draw, S23): the algorithm takes
  them when they do.
- *The moments* of a variable are those of its law, as the law gives them; `covariance(X, Y)` is
  Var(X) when X and Y are one variable (one space, one identity), 0 otherwise — the variables of a
  space are independent. The moments of an expression come with the law of an expression.
- *The objects* live in `lever::probability`, beside the namespace of the same name: a name followed
  by `::` is looked up among namespaces and types only, so `probability::detail` still names the
  namespace inside the library. `lever::probability::probability` reads badly in full; with the alias,
  `proba::probability`, it reads as intended.

**Checked**: 80 events of five shapes against `tools/references/events.py`, which sums point by point
over the supports with `Fraction` (Y geometric: the points beyond the largest constant gathered into
one, of mass (1 − q)^(M + 1)), with p, r ∈ {0, 1} (pieces of mass 0) and constants outside the
supports; P(X ≤ k) = F(k), P(X = k) = f(k), P(k < X) = 1 − F(k) on and off the support; Ω and ∅; on 49
pairs of events of three variables, P(Aᶜ) = 1 − P(A), inclusion and exclusion,
P(A ∩ C) + P(A ∩ Cᶜ) = P(A), and independence; the moments; constant evaluation; the Monte Carlo
estimates within five standard errors; the refusals. Five mutations — of the mirrored comparisons,
of a comparison of pieces, of the masses, of the sum over the pieces — are each caught.

## S85 — Three exact discrete laws: hypergeometric, negative binomial, beta-binomial (2026-12-15, decided by Claude; reviewed by the user on 2026-12-16, two points changed)

**Why.** First pull request of family 1 of the remaining laws, in the order the user validated (L1,
(a): by tooling, the exact laws first). The user asked Claude to work alone for an hour or two. The
foundational question of family 1 — how a mixture or a truncation becomes a law that a variable is
drawn from, and whether the Dirac and categorical laws are types or constructions (L2) — is left to
the user. These three laws do not depend on it.

**What follows** (decided by Claude, every point reviewed with the user on 2026-12-16):

- *Over an exact field only, for now.* Over `double`, each function must publish a bound measured
  against mpmath (charter §2.1), a work of its own for each law (the binomial law needed Loader's
  decomposition). `laws::hypergeometric<double>` is refused by a `static_assert` that names the rule
  and the exact form, not left as an incomplete type.
- *Names*: `laws::hypergeometric`, `laws::negative_binomial`, `laws::beta_binomial`, those of the
  earlier repository and of the literature.
- *Parameters, as whole words*: hypergeometric `{.population = N, .marked = K, .draws = n}`. The
  letters differ between sources (N, K, n; M, n, N; m, n, k), and the words avoid the clash. Changed
  at the review: K was first named `successes`, the name of what X counts (2 hearts drawn, against
  the 13 of the deck); `marked`, the word of capture–recapture, names a property of the elements of
  the population, and keeps the parametrization (N, K, n) of the literature. `successes` remains only
  the r of the negative binomial law, its name in `std::` and Boost.
  Negative binomial `{.successes = r, .p}`: the number of failures before the r-th success, the
  convention of `laws::geometric`, so that negative_binomial(1, p) = geometric(p). r is a natural
  number over an exact field, where p^r must stay in the field; a real r (the law of Pólya) belongs to
  the version over `double`. Beta-binomial `{.trials = n, .alpha, .beta}`: the names of
  `laws::binomial` and `laws::beta`.
- *Degenerate cases kept*: N = 0, K = 0 or K = N, n = 0 (one point); r = 0 or p = 1 (the Dirac
  mass at 0), as `laws::binomial` keeps trials = 0.
- *The masses*: those of the binomial coefficients of `lever::combinatorics`, given in the field, so
  `probability` now DEPENDS on `combinatorics` (M3). For the beta-binomial law, rising factorials:
  C(n, k) (α)ₖ (β)ₙ₋ₖ / (α + β)ₙ, a rational function of α and β. The distribution function, the
  quantile and the exact draw (by inversion) take each mass from the one before.
- *Each law is a measure of measure_theory* (`additive_extension`, `set_type`), so `P(A)` is exact for
  its variables (S84), and `meas::convolution` applies.
- *Reviewed with the user*: the negative binomial law counts the failures (confirmed, against the
  trials of the French textbooks' law of Pascal: the convention of `geometric`, `std::` and S23; the
  law of Pascal is its image by k ↦ k + r, a question of the Dirac mass). The degenerate cases kept
  (confirmed: the domains of the definitions, as `binomial` and `geometric`). Over `double`, refused
  by the `static_assert` until a step of its own that closes family 1 (confirmed). The dependency on
  `combinatorics` (confirmed; it was already transitive through `random`), and changed:
  `laws::binomial<rational>` takes its coefficients from `combinatorics::binomial<P>` too (one place
  for C(n, k)), and its distribution function walks the masses one from the other (O(k), as its
  header says, where it summed k masses of O(k) each).

**Checked**:
- 35 laws against `tools/references/exact_laws.py` (masses, distribution function, quantiles at 1/7,
  1/2 and 9/10, mean and variance). The script uses other formulas: `math.comb`, and the
  beta-binomial law as the mixture it is, an alternating sum of moments of the beta law.
- negative_binomial(1, p) = geometric(p), and negative_binomial(3, p) is the convolution of three
  geometric laws, on every interval with bounds in [−3, 14]. beta_binomial(n, 1, 1) is uniform on
  {0, …, n}, and beta_binomial(1, α, β) is Bernoulli(α/(α + β)). The hypergeometric law is symmetric
  in K and n.
- The conformance of a measure; exact probabilities of their variables; constant evaluation.
- One statistical test of the exact draw per law, with three hypotheses added to the session; three
  narrow contracts.

## S86 — A law is a probability measure: the constructions of measures over an exact field are laws (2026-12-15, decided by the user)

**Why.** Family 1 of the remaining laws includes the mixtures and the truncated laws. Over an exact
field they already existed as measures (`⅓·P + ⅔·Q`, `restriction`, S20 to S83), but no variable could
be drawn from them: they lacked what made a law. The question (L2) also decided whether the Dirac and
categorical laws are types or constructions.

**Decided with the user**: **(C)**. Now, every exact probability measure on ℤ is a law. Later, over
`double`, the same spelling (`0.5 * N1 + 0.5 * N2`) will give an approximate mixture law, with a
studied bound. Only the laws that the literature names with parameters get a type of their own (the
categorical law). Set aside:
- (A) alone, which left the version over `double` undecided;
- (B) dedicated types (`laws::mixture`, `laws::truncated`), which would give two spellings of one
  object over an exact field. Their full interface will come with the version over `double`.

**What follows** (written from it, to review):

- *`exact_law` is the mathematical definition*: a measure of `measure_theory` on the line, its masses
  in an exact field. The concept no longer asks for `probability_law`'s members. Its total mass is 1
  where it becomes a variable: a narrow contract, checked once, by the variable's constructor. The
  laws of `laws::` over an exact field keep their own interface. `detail::law_types<L>` gives the type
  of the points and of the real numbers of either kind.
- *The draw of a construction on ℤ* is the inversion of its masses: the least k with U < F(k),
  F(k) = μ(]−∞, k]), found from 0 outwards by an exponential search, then by bisection, so it costs
  O(log |k|) masses. It is exact, on the lazy uniform U that the laws' own inversions read. On the
  same words it gives their value, bit for bit, so the statistical tests of those draws cover it.
  A law that has its own algorithm keeps it.
- *The conditional law* `proba::conditional(P, B)` = P(· ∩ B)/P(B), a scaled restriction. It is the
  truncated law, under its mathematical name. Narrow contract: 0 < P(B) < ∞.
- *The moments* of a construction are not known: `expectation` and `variance` refuse it, through a
  deleted overload that names the rule, and `covariance` requires both laws to have them. A mixture
  that gives its moments can come later.
- *The probability of an event* of such variables is exact (S84): the cut of the line asks the
  construction for the masses of its pieces.
- *Not here*:
  - the Dirac law on ℤ with rational masses is `meas::dirac_measure<std::int64_t, rational>(k)`
    (a shorter spelling is to propose);
  - the categorical law (a type, next);
  - the measures on ℝ over an exact field, which still have no draw (S23).

**Checked**:
- The generic inversion gives, for 400 outcomes each, the value of the laws' own inversion on the same
  words: binomial, geometric, negative binomial, hypergeometric, beta-binomial (as 1 · law).
- Below 0, it gives the value of the walk of `detail::invert` from the least point, for a mixture of a
  uniform law on {−9, …, −2} and a geometric law.
- Exact probabilities: the sum of two dice (6 − |k − 7|)/36; a mixture's distribution function;
  independence with a convolution.
- The geometric law given X ≥ 3 is the geometric law moved by 3 (it forgets its past), and a law
  given an interval it fully charges is itself.
- The refusal of the moments; constant evaluation; two narrow contracts.
- Two mutations of the search are each caught.

## S87 — The categorical law (2026-12-15, decided by Claude; reviewed by the user on 2026-12-16, point 2 changed)

**Why.** S86 gives a type of its own only to the laws that the literature names by their parameters;
the categorical law is one, and the most elementary discrete law that was missing (a loaded die). Any
other law of finite support is a construction: a mixture of Dirac masses.

**What follows** (decided by Claude while working alone, every point reviewed with the user on 2026-12-16):

- *The points* are {0, …, k − 1}, the indices of the library (as in `combinatorics`). Laws on other
  points are their images, or mixtures of Dirac masses.
- *The parameters* are named by words, as those of every law (changed at the review: first a bare
  list of probabilities): `laws::categorical<rational>({.probabilities = {p₀, …, pₖ₋₁}})`, each pᵢ ≥ 0
  and Σ pᵢ = 1, a narrow contract checked once; a sum other than 1 is an error of the caller, as in
  the definition, never normalized. Or `({.weights = {w₀, …, wₖ₋₁}})`, each wᵢ ≥ 0 and Σ wᵢ > 0: the
  law proportional to them, pᵢ = wᵢ / Σ wⱼ (an urn by its numbers of balls). The word written says
  the intention, and a bare list is refused. Either is a braced list or anything that gives `data()`
  and `size()`; the parameters own their copy, which the law keeps as its distribution function (a
  view of the list would outlive it: `-Winit-list-lifetime`). The constructor is chosen by the name
  of the member ([over.ics.list]), with no name to learn (against `categorical::proportional`,
  `from_weights`, `weighted`). Over `double`, the weights are the natural entry: Σ pᵢ = 1 is not
  exact there (`0.7 + 0.2 + 0.1 == 0.9999999999999999`).
- *The support* is the smallest closed interval of probability 1 (law.hpp): from the first to the
  last positive probability.
- *The storage* is the distribution function, kept in a `lever::detail::buffer`: pmf, cdf and ccdf in
  O(1), the quantile by bisection, the draw by inversion from 0.
- *Over an exact field only, for now*, as S85: over `double`, a `static_assert` names the rule.
- *Reviewed with the user*: the points {0, …, k − 1} (confirmed, against {1, …, k} and points given
  with their masses: the indices of the library, `std::discrete_distribution`, and every law on
  {0, …, n} the categorical law of its masses); the example of the header, a die with faces 0 to 5 of
  mean 7/2, the mean of a fair die numbered 1 to 6, became an urn. Found at the review, a question for
  family 1: a mixture of Dirac masses has a number of points fixed at compilation, so a law of finite
  support whose points are known at run time (the empirical law of a sample) has no spelling yet.

**Checked**:
- Its values; the binomial law as the categorical law of its masses — the same measure and the same
  moments, and the same draws on the same words, since both invert F from 0.
- Equal probabilities give the uniform law on {0, …, k − 1}; the support skips the categories of
  probability 0 at the ends.
- The conformance of a measure; exact probabilities of its variables; constant evaluation; two
  narrow contracts.
