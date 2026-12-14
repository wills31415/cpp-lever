#!/usr/bin/env python3
"""Reference vectors of lever::big_integers, computed with Python's int, an independent exact
implementation of arbitrary-precision integers (charter §2.2).

    bigint.py           write tests/big_integers/vectors.hpp
    bigint.py --check   regenerate in memory and compare with the committed file (exit 1 if they
                        differ); run by the CI's References job

Deterministic (charter R1): every operand comes from a counter-based stream, SplitMix64 of a fixed
seed, a stream number and a counter, never from a random state; the file is the same everywhere.
Operands are chosen to reach carries, borrows, word boundaries, zero, one, 2^64 ± 1 and sizes up
to 4096 bits; the multi-word divisions are chosen to reach every branch of Knuth's algorithm D
(qhat capped, qhat corrected, both, add back), which a model of the algorithm below detects. Standard
library only.
"""

from __future__ import annotations

import argparse
import math
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "tests" / "big_integers" / "vectors.hpp"
SEED = 0x4C45_5645_525F_4249            # fixed: "LEVER_BI"
WORD = 1 << 64
MASK = WORD - 1


def splitmix64(x: int) -> int:
    x = (x + 0x9E37_79B9_7F4A_7C15) & MASK
    x = ((x ^ (x >> 30)) * 0xBF58_476D_1CE4_E5B9) & MASK
    x = ((x ^ (x >> 27)) * 0x94D0_49BB_1331_11EB) & MASK
    return x ^ (x >> 31)


class Stream:
    """Words indexed by (seed, stream number, counter): the n-th draw does not depend on the others."""

    def __init__(self, number: int) -> None:
        self.base = splitmix64(SEED ^ (number << 48))
        self.counter = 0

    def word(self) -> int:
        self.counter += 1
        return splitmix64((self.base + self.counter * 0xD1B5_4A32_D192_ED03) & MASK)

    def below(self, bound: int) -> int:
        return self.word() % bound

    def pick(self, items: list):
        return items[self.below(len(items))]


# Words that reach carries and borrows: zero, one, both halves of the top bit, all ones.
SPECIAL_WORDS = [0, 1, 2, (1 << 63) - 1, 1 << 63, MASK - 1, MASK]

# Values at word boundaries.
SPECIAL_VALUES = sorted({0, 1, 2, 3, 10, (1 << 32) - 1, 1 << 32, (1 << 63) - 1, 1 << 63, (1 << 63) + 1,
                         WORD - 2, WORD - 1, WORD, WORD + 1, 2 * WORD - 1, WORD * WORD - 1, WORD * WORD,
                         WORD * WORD + 1, WORD * WORD - WORD, (1 << 192) - 1, 1 << 192, 10**19 - 1,
                         10**19, 10**19 + 1, 10**38, 10**38 - 1})


def from_words(words: list[int]) -> int:
    return sum(w << (64 * i) for i, w in enumerate(words))


def operand(s: Stream, size: int) -> int:
    """A number of at most `size` words, in one of several shapes."""
    if size == 0:
        return 0
    shape = s.below(6)
    if shape == 0:                                    # uniform words
        words = [s.word() for _ in range(size)]
    elif shape == 1:                                  # special words: carry and borrow chains
        words = [s.pick(SPECIAL_WORDS) if s.below(4) else s.word() for _ in range(size)]
    elif shape == 2:                                  # all ones minus a little
        return (1 << (64 * size)) - 1 - s.below(1 << 16)
    elif shape == 3:                                  # a power of two plus a little
        return (1 << s.below(64 * size)) + s.below(4)
    elif shape == 4:                                  # top bit set (no normalization shift)
        words = [s.word() for _ in range(size)]
        words[-1] |= 1 << 63
    else:                                             # small top word (large normalization shift)
        words = [s.word() for _ in range(size)]
        words[-1] = 1 + s.below(7)
    return from_words(words)


SIZES = [0, 1, 1, 1, 2, 2, 3, 4, 5, 8, 17, 64]       # words; 64 words = 4096 bits


def pairs(stream: int, count: int, sizes: list[int] = SIZES) -> list[tuple[int, int]]:
    """Special values against each other, then pairs of shaped operands."""
    s = Stream(stream)
    result = [(SPECIAL_VALUES[i], SPECIAL_VALUES[j]) for i in range(0, len(SPECIAL_VALUES), 3)
              for j in range(1, len(SPECIAL_VALUES), 4)]
    while len(result) < count:
        result.append((operand(s, s.pick(sizes)), operand(s, s.pick(sizes))))
    return result


def knuth_branches(a: int, b: int) -> set[str]:
    """The branches of algorithm D (Knuth, TAOCP vol. 2, §4.3.1) that a / b takes with 64-bit
    digits: `capped` (u[j+n] = v[n-1], q̂ = 2^64 − 1), `corrected` (q̂ decreased by the two-digit
    test; `capped_corrected` after a cap), `added_back` (q̂ still one too large). Used only to choose operands."""
    n = (b.bit_length() + 63) // 64
    if n < 2 or a < b:
        return set()
    s = -b.bit_length() % 64
    v, u = b << s, a << s
    m = (a.bit_length() + 63) // 64 - n
    uw = [(u >> (64 * i)) & MASK for i in range(m + n + 1)]
    top, next_ = (v >> (64 * (n - 1))) & MASK, (v >> (64 * (n - 2))) & MASK
    found = set()
    for j in reversed(range(m + 1)):
        numerator = uw[j + n] * WORD + uw[j + n - 1]
        if uw[j + n] >= top:
            found.add("capped")
            qhat = MASK
            rhat = numerator - qhat * top
        else:
            qhat, rhat = divmod(numerator, top)
        while rhat < WORD and qhat * next_ > rhat * WORD + uw[j + n - 2]:
            found.add("capped_corrected" if uw[j + n] >= top else "corrected")
            qhat -= 1
            rhat += top
        current = from_words(uw[j:j + n + 1]) - qhat * v
        if current < 0:
            found.add("added_back")
            current += v
        uw[j:j + n + 1] = [(current >> (64 * i)) & MASK for i in range(n + 1)]
    return found


def division_pairs() -> list[tuple[int, int]]:
    s = Stream(5)
    result = [(a, b) for a, b in pairs(4, 0) if b != 0]
    result += [(a, b) for a, b in pairs(6, 60) if b != 0][-50:]
    # Divisors of one word and of several words, quotients of several words.
    for size_b in (1, 2, 3, 5, 17):
        for size_a in (size_b, size_b + 1, size_b + 3, 2 * size_b + 2, 64):
            b = operand(s, size_b) or 1
            result.append((operand(s, size_a), b))
    result.append((WORD * WORD - 1, WORD - 1))
    result.append((from_words([0, 0, 1 << 63, (1 << 63) - 1]), from_words([1, 0, 1 << 63])))  # add back
    result.append((7, 7))
    # Every branch of algorithm D, from special words, several times each.
    wanted = {"capped": 6, "corrected": 6, "capped_corrected": 6, "added_back": 6}
    while any(wanted.values()):
        size_b = 2 + s.below(3)
        b_words = [s.pick(SPECIAL_WORDS) if s.below(3) else s.word() for _ in range(size_b)]
        b_words[-1] = b_words[-1] or s.pick(SPECIAL_WORDS[1:])  # a leading word, with or without shift
        b = from_words(b_words)
        a = from_words([s.pick(SPECIAL_WORDS) if s.below(3) else s.word() for _ in range(size_b + 1 + s.below(3))])
        new = {branch for branch in knuth_branches(a, b) if wanted.get(branch, 0) > 0}
        if new:
            result.append((a, b))
            for branch in new:
                wanted[branch] -= 1
    return result


def hexadecimal(x: int) -> str:
    return f'"{x:x}"'


def array(name: str, kind: str, rows: list[tuple]) -> str:
    lines = [f"inline constexpr {kind} {name}[] = {{"]
    lines += ["    {" + ", ".join(rows_item for rows_item in row) + "}," for row in rows]
    lines.append("};")
    return "\n".join(lines)


def generate() -> str:
    additive = [(max(a, b), min(a, b)) for a, b in pairs(1, 160)]
    products = pairs(2, 130, [0, 1, 1, 2, 2, 3, 4, 7, 16, 33, 64])
    orderings = pairs(3, 40) + [(x, x) for x in SPECIAL_VALUES[::4]] + [
        (from_words([5, 9]), from_words([6, 9])), (from_words([0, 0, 1]), from_words([MASK, MASK]))]
    divisions = division_pairs()
    s = Stream(7)
    word_divisions = [(a, d) for a in SPECIAL_VALUES[::2] for d in (1, 3, 10**19, MASK)]
    while len(word_divisions) < 80:
        word_divisions.append((operand(s, s.pick(SIZES)), s.pick([1, 2, 7, 1 << 63, MASK, s.word() | 1])))
    shift_counts = [0, 1, 4, 31, 63, 64, 65, 127, 128, 129, 200, 640]
    shifts = [(x, n) for x in SPECIAL_VALUES[::3] for n in shift_counts[::2]]
    while len(shifts) < 120:
        shifts.append((operand(s, s.pick(SIZES)), s.pick(shift_counts + [s.below(4200)])))
    decimals = SPECIAL_VALUES + [10**k for k in (18, 19, 20, 57, 100)] + [10**k - 1 for k in (19, 39, 300)]
    decimals += [operand(s, size) for size in (1, 2, 3, 4, 8, 17, 30, 64)]
    gcds = [(0, 0), (0, 5), (5, 0), (1, WORD), (WORD, WORD * 3), (1 << 200, 1 << 130)]
    while len(gcds) < 40:
        g = operand(s, s.pick([1, 1, 2, 3, 5]))
        gcds.append((g * operand(s, s.pick([0, 1, 2, 4])), g * operand(s, s.pick([1, 2, 4]))))
    words = [(a, b) for a in SPECIAL_WORDS for b in SPECIAL_WORDS] + [(s.word(), s.word()) for _ in range(30)]
    word_quotients = []
    for a, b in words:
        d = b or 1
        word_quotients.append(((a % d), s.word(), d))           # high < d
        word_quotients.append((d - 1, s.pick(SPECIAL_WORDS), d))

    def u64(x: int) -> str:
        return f"0x{x:016x}u"

    def order(a: int, b: int) -> str:
        return "-1" if a < b else "1" if a > b else "0"

    sections = [
        array("additive_cases", "additive",
              [(hexadecimal(a), hexadecimal(b), hexadecimal(a + b), hexadecimal(a - b)) for a, b in additive]),
        array("product_cases", "product", [(hexadecimal(a), hexadecimal(b), hexadecimal(a * b)) for a, b in products]),
        array("ordering_cases", "ordering", [(hexadecimal(a), hexadecimal(b), order(a, b)) for a, b in orderings]),
        array("division_cases", "division",
              [(hexadecimal(a), hexadecimal(b), hexadecimal(a // b), hexadecimal(a % b)) for a, b in divisions]),
        array("word_division_cases", "word_division",
              [(hexadecimal(a), u64(d), hexadecimal(a // d), u64(a % d)) for a, d in word_divisions]),
        array("shift_cases", "shift",
              [(hexadecimal(x), str(n), hexadecimal(x << n), hexadecimal(x >> n)) for x, n in shifts]),
        array("decimal_cases", "decimal", [(hexadecimal(x), f'"{x}"') for x in decimals]),
        array("gcd_cases", "gcd_case", [(hexadecimal(a), hexadecimal(b), hexadecimal(math.gcd(a, b))) for a, b in gcds]),
        array("word_product_cases", "word_product",
              [(u64(a), u64(b), u64((a * b) >> 64), u64((a * b) & MASK)) for a, b in words]),
        array("word_quotient_cases", "word_quotient",
              [(u64(h), u64(lo), u64(d), u64(((h << 64) | lo) // d), u64(((h << 64) | lo) % d))
               for h, lo, d in word_quotients]),
    ]
    header = """\
// Reference vectors of lever::big_integers, generated by tools/references/bigint.py from Python's int, an
// independent exact implementation (charter §2.2). Do not edit: run the script to regenerate; the
// CI's References job checks that this file is what the script writes. Numbers in hexadecimal.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lever::test::bigint_vectors {

struct additive { std::string_view a, b, sum, difference; };           // a ≥ b
struct product { std::string_view a, b, product; };
struct ordering { std::string_view a, b; int order; };                   // sign of a − b
struct division { std::string_view a, b, quotient, remainder; };
struct word_division { std::string_view a; std::uint64_t b; std::string_view quotient; std::uint64_t remainder; };
struct shift { std::string_view a; std::size_t n; std::string_view left, right; };
struct decimal { std::string_view hexadecimal, decimal; };
struct gcd_case { std::string_view a, b, gcd; };
struct word_product { std::uint64_t a, b, high, low; };
struct word_quotient { std::uint64_t high, low, d, quotient, remainder; }; // high < d

"""
    return header + "\n\n".join(sections) + "\n\n} // namespace lever::test::bigint_vectors\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed file instead of writing it")
    args = parser.parse_args(argv)
    text = generate()
    if args.check:
        committed = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if committed != text:
            print(f"{OUTPUT.relative_to(ROOT)} differs from what tools/references/bigint.py writes: "
                  "run the script and commit the result.")
            return 1
        print(f"{OUTPUT.relative_to(ROOT)} is up to date ({len(text):,} bytes).")
        return 0
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_text(text, encoding="utf-8")
    print(f"Wrote {OUTPUT.relative_to(ROOT)} ({len(text):,} bytes).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
