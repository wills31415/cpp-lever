#!/usr/bin/env python3
"""Reference vectors of lever::integer, computed with Python's int, an independent exact
implementation of the integers (charter §2.2).

    integer.py           write tests/integer/vectors.hpp
    integer.py --check   regenerate in memory and compare with the committed file (exit 1 if they
                         differ); run by the CI's References job

Deterministic (charter R1): every operand comes from a counter-based stream, SplitMix64 of a fixed
seed, a stream number and a counter, never from a random state; the file is the same everywhere.
Operands have every sign combination, zero, one, word boundaries and sizes up to 2560 bits.

Conversion to floating point: binary64 is Python's float(int), correctly rounded to nearest, ties
to even, an OverflowError becoming ±∞ as IEEE 754 rounds (rank 1). Python has no binary32: it is
chosen among the neighbours of struct's binary32 of float(n) by exact distance to n, ties to the
even pattern, ∞ standing for 2^128 as IEEE 754 rounds (a second algorithm, rank 2). Standard
library only.
"""

from __future__ import annotations

import argparse
import math
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "tests" / "integer" / "vectors.hpp"
SEED = 0x4C45_5645_525F_5A5A            # fixed: "LEVER_ZZ"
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


SPECIAL_WORDS = [0, 1, 2, (1 << 63) - 1, 1 << 63, MASK - 1, MASK]

# Magnitudes at word boundaries; each appears with both signs.
SPECIAL = sorted({0, 1, 2, 3, 7, 10, (1 << 32) - 1, 1 << 32, (1 << 63) - 1, 1 << 63, WORD - 1, WORD,
                  WORD + 1, WORD * WORD - 1, WORD * WORD, (1 << 192) - 1, 10**19, 10**38})
SPECIAL_SIGNED = sorted(SPECIAL + [-x for x in SPECIAL if x != 0])


def from_words(words: list[int]) -> int:
    return sum(w << (64 * i) for i, w in enumerate(words))


def magnitude(s: Stream, size: int) -> int:
    """A natural number of at most `size` words, in one of several shapes."""
    if size == 0:
        return 0
    shape = s.below(5)
    if shape == 0:                                    # uniform words
        return from_words([s.word() for _ in range(size)])
    if shape == 1:                                    # special words: carry and borrow chains
        return from_words([s.pick(SPECIAL_WORDS) if s.below(4) else s.word() for _ in range(size)])
    if shape == 2:                                    # all ones minus a little
        return (1 << (64 * size)) - 1 - s.below(1 << 16)
    if shape == 3:                                    # a power of two plus a little
        return (1 << s.below(64 * size)) + s.below(4)
    words = [s.word() for _ in range(size)]          # small top word
    words[-1] = 1 + s.below(7)
    return from_words(words)


def signed(s: Stream, size: int) -> int:
    m = magnitude(s, size)
    return -m if s.below(2) else m


SIZES = [0, 1, 1, 1, 2, 2, 3, 4, 5, 8, 17, 40]       # words; 40 words = 2560 bits


def pairs(stream: int, count: int, sizes: list[int] = SIZES) -> list[tuple[int, int]]:
    """Special values against each other, then pairs of shaped signed operands."""
    s = Stream(stream)
    result = [(SPECIAL_SIGNED[i], SPECIAL_SIGNED[j]) for i in range(0, len(SPECIAL_SIGNED), 5)
              for j in range(2, len(SPECIAL_SIGNED), 6)]
    while len(result) < count:
        result.append((signed(s, s.pick(sizes)), signed(s, s.pick(sizes))))
    return result


def euclid(a: int, b: int) -> tuple[int, int]:
    """a = q · b + r, 0 ≤ r < |b|, from Python's floor division (r has the sign of b)."""
    q, r = divmod(a, b)
    if r < 0:
        q, r = q + 1, r - b
    return q, r


def euclidean_pairs() -> list[tuple[int, int]]:
    s = Stream(4)
    bases = [(7, 2), (6, 3), (1, 7), (0, 5), (WORD, WORD - 1), (WORD * WORD - 1, WORD - 1), (1 << 192, 3),
             (10**38, 10**19), ((1 << 200) + 1, (1 << 100) + 1)]
    for size_b in (1, 2, 3, 5):
        for size_a in (size_b, size_b + 1, 2 * size_b + 2):
            bases.append((magnitude(s, size_a), magnitude(s, size_b) or 1))
    while len(bases) < 40:
        bases.append((magnitude(s, s.pick(SIZES)), magnitude(s, s.pick([1, 1, 2, 3, 8])) or 1))
    # Multiples too: a zero remainder takes its own branch.
    bases += [(b * magnitude(s, s.pick([1, 2])), b) for b in (3, WORD + 7, (1 << 130) - 1)]
    return [(sa * a, sb * b) for a, b in bases for sa in (1, -1) for sb in (1, -1)]


def binary64(n: int) -> tuple[int, int | None]:
    """Bits of float(n) and the integer it is (None for ±∞)."""
    try:
        x = float(n)
    except OverflowError:
        return (0xFFF0_0000_0000_0000 if n < 0 else 0x7FF0_0000_0000_0000), None
    return struct.unpack("<Q", struct.pack("<d", x))[0], int(x)


def binary32(n: int) -> tuple[int, int | None]:
    """Bits of n rounded to binary32 and the integer it is (None for ±∞)."""
    if n == 0:
        return 0, 0
    m = abs(n)
    infinity = 0x7F80_0000
    try:
        approx = struct.unpack("<I", struct.pack("<f", float(m)))[0]
    except OverflowError:
        approx = infinity - 1                         # beyond binary32's range
    def value(bits: int) -> int:                      # ∞ stands for 2^128 when rounding
        return 1 << 128 if bits == infinity else int(struct.unpack("<f", struct.pack("<I", bits))[0])
    candidates = [b for b in (approx - 1, approx, approx + 1) if 0 <= b <= infinity]
    best = min(candidates, key=lambda b: (abs(value(b) - m), b & 1))
    sign = 0x8000_0000 if n < 0 else 0
    return sign | best, None if best == infinity else (value(best) if n > 0 else -value(best))


def floating_values() -> list[int]:
    s = Stream(5)
    p = 1 << 53
    max64 = (p - 1) << 971                            # largest finite binary64
    max32 = ((1 << 24) - 1) << 104                    # largest finite binary32
    values = [0, 1, 2, 3, 10, 255, (1 << 24) - 1, 1 << 24, (1 << 24) + 1, (1 << 24) + 3, (1 << 25) + 2,
              p - 1, p, p + 1, p + 2, p + 3, 2 * p + 2, 2 * p + 6, MASK, WORD, WORD + 1, (1 << 63) + 1023,
              (1 << 63) + 1024, (1 << 63) + 1025, (1 << 200) + (1 << 147), (1 << 200) + (1 << 147) + 1,
              (1 << 200) + (1 << 148) + (1 << 147), (1 << 200) + (1 << 148) + (1 << 147) - 1,
              (1 << 300) + (1 << 247) + 1, (1 << 130) - 1, 10**19, 10**38, 10**308, 10**309,
              max64, max64 + (1 << 969), max64 + (1 << 970) - 1, max64 + (1 << 970), 1 << 1023, (1 << 1024) - 1,
              1 << 1024, 1 << 1500, max32, max32 + (1 << 102), max32 + (1 << 103) - 1, max32 + (1 << 103),
              1 << 127, (1 << 128) - 1, 1 << 128]
    values += [(1 << k) - 1 for k in (54, 65, 100, 127, 129, 1023, 1025)]
    while len(values) < 120:
        values.append(magnitude(s, s.pick([1, 1, 2, 2, 3, 4, 8, 15, 16, 17])))
    return [v for x in values for v in ((x, -x) if x else (x,))]


def powers() -> list[tuple[int, int]]:
    s = Stream(6)
    bases = [0, 1, -1, 2, -2, 3, -3, 10, -10, MASK, -(WORD + 1), 1 << 63, -(1 << 63)]
    bases += [signed(s, 2) for _ in range(3)]
    exponents = [0, 1, 2, 3, 5, 13, 64, 100]
    return [(n, k) for n in bases for k in exponents if max(n.bit_length(), 1) * k <= 6400]


def text(x: int) -> str:
    """A signed hexadecimal literal: "-1f", "0"."""
    return f'"-{-x:x}"' if x < 0 else f'"{x:x}"'


def array(name: str, kind: str, rows: list[tuple]) -> str:
    lines = [f"inline constexpr {kind} {name}[] = {{"]
    lines += ["    {" + ", ".join(row) + "}," for row in rows]
    lines.append("};")
    return "\n".join(lines)


def generate() -> str:
    additive = pairs(1, 150)
    products = pairs(2, 120, [0, 1, 1, 2, 2, 3, 4, 7, 16, 33])
    orderings = pairs(3, 40) + [(x, x) for x in SPECIAL_SIGNED[::3]] + [
        (-from_words([5, 9]), -from_words([6, 9])), (-from_words([0, 0, 1]), from_words([MASK, MASK]))]
    s = Stream(7)
    gcds = [(0, 0), (0, -5), (-5, 0), (-6, -4), (1, -WORD), (-WORD, WORD * 3), (-(1 << 200), 1 << 130)]
    while len(gcds) < 40:
        g = magnitude(s, s.pick([1, 1, 2, 3, 5]))
        gcds.append((g * signed(s, s.pick([0, 1, 2, 4])), g * signed(s, s.pick([1, 2, 4]))))
    decimals = SPECIAL_SIGNED + [-(10**k) for k in (18, 19, 20, 57)] + [10**k - 1 for k in (19, 39, 300)]
    decimals += [signed(s, size) for size in (1, 2, 3, 4, 8, 17)]

    def u64(x: int) -> str:
        return f"0x{x:016x}u"

    def u32(x: int) -> str:
        return f"0x{x:08x}u"

    def order(a: int, b: int) -> str:
        return "-1" if a < b else "1" if a > b else "0"

    def floating_row(n: int) -> tuple[str, ...]:
        bits64, back64 = binary64(n)
        bits32, back32 = binary32(n)
        return (text(n), u64(bits64), '""' if back64 is None else text(back64),
                u32(bits32), '""' if back32 is None else text(back32))

    sections = [
        array("additive_cases", "additive", [(text(a), text(b), text(a + b), text(a - b)) for a, b in additive]),
        array("product_cases", "product", [(text(a), text(b), text(a * b)) for a, b in products]),
        array("ordering_cases", "ordering", [(text(a), text(b), order(a, b)) for a, b in orderings]),
        array("euclidean_cases", "euclidean",
              [(text(a), text(b)) + tuple(text(x) for x in euclid(a, b)) for a, b in euclidean_pairs()]),
        array("gcd_cases", "gcd_case", [(text(a), text(b), text(math.gcd(a, b))) for a, b in gcds]),
        array("power_cases", "power", [(text(n), str(k), text(n**k)) for n, k in powers()]),
        array("floating_cases", "floating", [floating_row(n) for n in floating_values()]),
        array("decimal_cases", "decimal", [(text(x), f'"{x}"') for x in decimals]),
    ]
    header = """\
// Reference vectors of lever::integer, generated by tools/references/integer.py from Python's int,
// an independent exact implementation (charter §2.2). Do not edit: run the script to regenerate;
// the CI's References job checks that this file is what the script writes. Numbers in signed
// hexadecimal ("-1f"); floating-point results as bit patterns, "" for an infinite result.
#pragma once

#include <cstdint>
#include <string_view>

namespace lever::test::integer_vectors {

struct additive { std::string_view a, b, sum, difference; };
struct product { std::string_view a, b, product; };
struct ordering { std::string_view a, b; int order; };                       // sign of a − b
struct euclidean { std::string_view a, b, quotient, remainder; };            // 0 ≤ remainder < |b|
struct gcd_case { std::string_view a, b, gcd; };
struct power { std::string_view n; unsigned k; std::string_view power; };
// n, binary64 of n and the integer it is, binary32 of n and the integer it is.
struct floating { std::string_view n; std::uint64_t binary64; std::string_view back64; std::uint32_t binary32; std::string_view back32; };
struct decimal { std::string_view hexadecimal, decimal; };

"""
    return header + "\n\n".join(sections) + "\n\n} // namespace lever::test::integer_vectors\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed file instead of writing it")
    args = parser.parse_args(argv)
    text_ = generate()
    if args.check:
        committed = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if committed != text_:
            print(f"{OUTPUT.relative_to(ROOT)} differs from what tools/references/integer.py writes: "
                  "run the script and commit the result.")
            return 1
        print(f"{OUTPUT.relative_to(ROOT)} is up to date ({len(text_):,} bytes).")
        return 0
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_text(text_, encoding="utf-8")
    print(f"Wrote {OUTPUT.relative_to(ROOT)} ({len(text_):,} bytes).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
