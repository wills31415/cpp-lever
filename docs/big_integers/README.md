# `big_integers` — natural numbers without bound

Substrate. Header `<lever/big_integers>`, CMake target `lever::big_integers`. Namespace
`lever::big_integers` (alias `bigint`). Example: [`examples/big_integers/naturals.cpp`](../../examples/big_integers/naturals.cpp).

The support of the number types (`integer`, `rational`, `real`): public, but without their
guarantees of a closed structure. Everything is `constexpr` (a value owns an allocation, so it cannot
outlive a constant evaluation).

## `lever::big_integers::natural` — `notions/big_integers/natural.hpp`

ℕ as 64-bit words, least significant first, with no leading zero word (zero has no word).

| Operation | Contract | Cost (m, n words) |
|---|---|---|
| `natural()`, `natural(word)`, `natural::from_words(word_array)` | wide (leading zero words removed) | O(n) |
| `a + b`, `a * b`, `<<`, `>>`, `<=>`, `==` | wide | O(m + n); `*` O(m · n) (schoolbook); shifts O(m + n/64) |
| `a - b` | a ≥ b (`LEVER_PRE`) | O(m + n) |
| `divide(a, b)` → `{quotient, remainder}`, `a / b`, `a % b` | b ≠ 0 (`LEVER_PRE`) | O(m · n) (Knuth's algorithm D) |
| `gcd(a, b)` | wide (gcd(0, 0) = 0) | binary algorithm |
| `words()`, `is_zero()`, `bit_length()`, `bit(i)`, `trailing_zeros()` | `trailing_zeros` of a nonzero number | O(1) to O(n) |

The words are a `lever::big_integers::word_array` (`notions/big_integers/word_array.hpp`): a growable array of
words usable in constant evaluation, the subset of `std::vector` the big integers need, without its
compile-time cost.

## Text — `notions/big_integers/text.hpp`

`to_decimal(n)`, `to_hex(n)` (lower case, no leading zero), `from_decimal(text)`, `from_hex(text)`
(a `std::optional`: digits only, leading zeros allowed, nothing else). They come with `<lever/big_integers>`
(S62). Costs: decimal O(n²), hexadecimal O(n).

## Double words — `notions/big_integers/word.hpp`

The primitives of 64-bit words — sums and differences with carry, the double-word product and division
— portable (128-bit integers where the compiler has them, MSVC intrinsics at run time, 32-bit halves
elsewhere and in constant evaluation), the same results on every platform.

## Design

[`design/decisions.md`](../../design/decisions.md): S5 (`big_integers`), S32 (`word_array`).
