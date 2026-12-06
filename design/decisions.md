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
