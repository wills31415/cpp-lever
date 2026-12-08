#!/usr/bin/env python3
"""Reference vectors of lever::rational, computed with Python's fractions.Fraction, an independent
exact implementation of the rational numbers (charter §2.2).

    rational.py           write tests/rational/vectors.hpp
    rational.py --check   regenerate in memory and compare with the committed file (exit 1 if they
                          differ); run by the CI's References job

Deterministic (charter R1): every operand comes from a counter-based stream, SplitMix64 of a fixed
seed, a stream number and a counter, never from a random state; the file is the same everywhere.
Operands have every sign, zero, one, integers, word boundaries and numerators and denominators up
to 8 words.

Conversion to floating point: binary64 is Python's float(Fraction), the correctly rounded quotient
of two ints (to nearest, ties to even, subnormals included, −0 for a negative value that rounds to
zero), an OverflowError becoming ±∞ as IEEE 754 rounds (rank 1); the generator checks both against
the exact threshold. Python has no binary32: it is chosen among the neighbours of struct's binary32
of float(x) by exact distance to x, ties to the even pattern, ∞ standing for 2^128 as IEEE 754
rounds (a second algorithm, rank 2). From floating point: Fraction(float) is exact. Standard
library only.
"""

from __future__ import annotations

import argparse
import math
import struct
import sys
from fractions import Fraction
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "tests" / "rational" / "vectors.hpp"
SEED = 0x4C45_5645_525F_5151            # fixed: "LEVER_QQ"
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


def natural(s: Stream, size: int) -> int:
    """A natural number of at most `size` words, in one of several shapes."""
    if size == 0:
        return 0
    shape = s.below(4)
    if shape == 0:                                    # uniform words
        return sum(s.word() << (64 * i) for i in range(size))
    if shape == 1:                                    # all ones minus a little
        return (1 << (64 * size)) - 1 - s.below(1 << 16)
    if shape == 2:                                    # a power of two plus a little
        return (1 << s.below(64 * size)) + s.below(4)
    return s.below(1 << 20) + 1                       # small


def positive(s: Stream, size: int) -> int:
    return natural(s, size) or 1


def shaped(s: Stream, sizes: list[int]) -> Fraction:
    """A rational of several shapes: an integer, a unit fraction, a dyadic one, a quotient sharing a
    factor with the operands to come (so that the gcds of the operations are not all 1)."""
    shape = s.below(6)
    sign = -1 if s.below(2) else 1
    if shape == 0:                                    # an integer
        return Fraction(sign * natural(s, s.pick(sizes)))
    if shape == 1:                                    # 1/n
        return Fraction(sign, positive(s, s.pick(sizes)))
    if shape == 2:                                    # n / 2^k
        return Fraction(sign * natural(s, s.pick(sizes)), 1 << s.below(64 * max(s.pick(sizes), 1)))
    if shape == 3:                                    # common small factors: 6, 10^k, 2^64 ± 1
        factor = s.pick([6, 10**19, WORD - 1, WORD + 1, 3**40])
        return Fraction(sign * factor * natural(s, s.pick(sizes)), factor * positive(s, s.pick(sizes)))
    return Fraction(sign * natural(s, s.pick(sizes)), positive(s, s.pick(sizes)))


SPECIAL = [Fraction(0), Fraction(1), Fraction(-1), Fraction(1, 2), Fraction(-1, 3), Fraction(2, 3),
           Fraction(7, 6), Fraction(WORD), Fraction(-1, WORD - 1), Fraction(WORD + 1, WORD - 1),
           Fraction(10**19, 3), Fraction(-(1 << 130) + 1, 1 << 65), Fraction(1, 10**38)]

SIZES = [0, 1, 1, 1, 2, 2, 3, 4, 8]


def pairs(stream: int, count: int) -> list[tuple[Fraction, Fraction]]:
    """Special values against each other, then pairs of shaped operands."""
    s = Stream(stream)
    result = [(a, b) for a in SPECIAL[::2] for b in SPECIAL[1::3]]
    while len(result) < count:
        a = shaped(s, SIZES)
        b = shaped(s, SIZES) if s.below(4) else -a if s.below(2) else a   # x − x = 0, x / x = 1
        result.append((a, b))
    return result


def rounding_values() -> list[Fraction]:
    s = Stream(3)
    values = [Fraction(n, d) for n in (-7, -6, -1, 0, 1, 6, 7) for d in (1, 2, 3, 6)]
    values += [Fraction(-(WORD + 1), WORD), Fraction(WORD * 5 - 1, WORD), Fraction(-(1 << 200), 3)]
    while len(values) < 70:
        values.append(shaped(s, SIZES))
    return values


P64, P32 = 53, 24
MAX64 = Fraction(((1 << P64) - 1) << (1024 - P64))
MIN64 = Fraction(1, 1 << 1074)                     # least subnormal binary64
MAX32 = Fraction(((1 << P32) - 1) << (128 - P32))
MIN32 = Fraction(1, 1 << 149)


def floating_values() -> list[Fraction]:
    """Rounding boundaries of binary64 and binary32: ties, subnormals, underflow, overflow."""
    s = Stream(4)
    ulp1 = Fraction(1, 1 << 52)
    values = [Fraction(1, 3), Fraction(2, 3), Fraction(1, 10), Fraction(1, 7), Fraction(22, 7), Fraction(1),
              1 + ulp1 / 2, 1 + ulp1 * 3 / 2, 1 + ulp1 / 2 + Fraction(1, 1 << 200), 1 - ulp1 / 4,
              1 + Fraction(1, 1 << 24), 1 + Fraction(3, 1 << 24), 1 + Fraction(1, 1 << 24) + Fraction(1, 1 << 60),
              Fraction((1 << 53) + 1), Fraction(1, (1 << 53) + 1),
              MIN64, MIN64 / 2, MIN64 / 2 + Fraction(1, 1 << 1200), MIN64 * 3 / 2, MIN64 * 5 / 2, MIN64 / 3,
              Fraction(1, 1 << 1022) - MIN64 / 2, Fraction(1, 1 << 1022) - MIN64, Fraction(1, 1 << 1022),
              Fraction(1, 10**320), Fraction(1, 10**400), Fraction(1, 1 << 1076),
              MAX64, MAX64 + Fraction(1 << 969), MAX64 + Fraction(1 << 970) - Fraction(1, 3),
              MAX64 + Fraction(1 << 970), Fraction(10**400, 3), Fraction(1 << 1024),
              MIN32, MIN32 / 2, MIN32 * 3 / 2, MIN32 / 2 + Fraction(1, 1 << 300), Fraction(1, 1 << 126),
              MAX32, MAX32 + Fraction(1 << 103) - Fraction(1, 7), MAX32 + Fraction(1 << 103),
              Fraction(10**38, 7), Fraction(1, 10**45)]
    while len(values) < 110:
        values.append(abs(shaped(s, [1, 1, 2, 3, 8, 17])))
    return [v for x in values for v in ((x, -x) if x else (x,))]


def binary64(x: Fraction) -> int:
    """Bits of float(x), ±∞ for an OverflowError; both checked against the exact threshold."""
    threshold = MAX64 + Fraction(1 << 970)          # halfway between the largest finite and 2^1024
    try:
        y = float(x)
    except OverflowError:
        assert abs(x) >= threshold
        return 0xFFF0_0000_0000_0000 if x < 0 else 0x7FF0_0000_0000_0000
    assert abs(x) < threshold
    return struct.unpack("<Q", struct.pack("<d", y))[0]


def binary32(x: Fraction) -> int:
    """Bits of x rounded to binary32, by exact distance among three neighbours (−0 for a negative x
    that rounds to zero)."""
    sign = 0x8000_0000 if x < 0 else 0
    if x == 0:
        return 0
    m = abs(x)
    infinity = 0x7F80_0000
    try:
        approx = struct.unpack("<I", struct.pack("<f", float(m)))[0]
    except OverflowError:
        approx = infinity - 1                         # beyond binary32's range
    def value(bits: int) -> Fraction:                 # ∞ stands for 2^128 when rounding
        return Fraction(1 << 128) if bits == infinity else Fraction(struct.unpack("<f", struct.pack("<I", bits))[0])
    candidates = [b for b in (approx - 1, approx, approx + 1) if 0 <= b <= infinity]
    best = min(candidates, key=lambda b: (abs(value(b) - m), b & 1))
    return sign | best


def from_floating() -> list[int]:
    """binary64 patterns whose exact values the tests read: normal, subnormal, integral, negative."""
    s = Stream(5)
    patterns = [0x0000_0000_0000_0001, 0x000F_FFFF_FFFF_FFFF, 0x0010_0000_0000_0000, 0x3FB9_9999_9999_999A,
                0x3FF0_0000_0000_0001, 0x4330_0000_0000_0001, 0x7FEF_FFFF_FFFF_FFFF, 0x3FE0_0000_0000_0000,
                0x4415_AF1D_78B5_8C40, 0x0008_0000_0000_0000]
    while len(patterns) < 30:
        bits = s.word() & 0x7FFF_FFFF_FFFF_FFFF
        if (bits >> 52) != 0x7FF:                     # finite only
            patterns.append(bits)
    return [p for q in patterns for p in (q, q | (1 << 63))]


def powers() -> list[tuple[Fraction, int]]:
    s = Stream(6)
    bases = [Fraction(0), Fraction(1), Fraction(-1), Fraction(2, 3), Fraction(-3, 2), Fraction(1, WORD),
             Fraction(-(WORD + 1), 7)]
    bases += [shaped(s, [1, 2]) for _ in range(3)]
    exponents = [0, 1, 2, 3, 5, 13, 64, -1, -2, -7, -64]
    result = []
    for x in bases:
        for k in exponents:
            size = max(x.numerator.bit_length(), x.denominator.bit_length(), 1) * abs(k)
            if size <= 4500 and not (x == 0 and k < 0):
                result.append((x, k))
    return result


def hexadecimal(n: int) -> str:
    return f"-{-n:x}" if n < 0 else f"{n:x}"


def text(x: Fraction) -> str:
    """A signed hexadecimal fraction: "-1f/3", "0/1"."""
    return f'"{hexadecimal(x.numerator)}/{x.denominator:x}"'


def array(name: str, kind: str, rows: list[tuple]) -> str:
    lines = [f"inline constexpr {kind} {name}[] = {{"]
    lines += ["    {" + ", ".join(row) + "}," for row in rows]
    lines.append("};")
    return "\n".join(lines)


def generate() -> str:
    def order(a: Fraction, b: Fraction) -> str:
        return "-1" if a < b else "1" if a > b else "0"

    def quotient(a: Fraction, b: Fraction) -> str:
        return '""' if b == 0 else text(a / b)

    def u64(x: int) -> str:
        return f"0x{x:016x}u"

    def u32(x: int) -> str:
        return f"0x{x:08x}u"

    def double_of(bits: int) -> Fraction:
        return Fraction(struct.unpack("<d", struct.pack("<Q", bits))[0])

    s = Stream(7)
    decimals = SPECIAL + [Fraction(-10**40, 7), Fraction(10**19 + 1, 10**19)] + [shaped(s, [1, 2, 3]) for _ in range(8)]

    sections = [
        array("field_cases", "field_case",
              [(text(a), text(b), text(a + b), text(a - b), text(a * b), quotient(a, b)) for a, b in pairs(1, 150)]),
        array("ordering_cases", "ordering", [(text(a), text(b), order(a, b)) for a, b in pairs(2, 80)]),
        array("rounding_cases", "rounding",
              [(text(x), f'"{hexadecimal(math.floor(x))}"', f'"{hexadecimal(math.ceil(x))}"',
                f'"{hexadecimal(math.trunc(x))}"') for x in rounding_values()]),
        array("floating_cases", "floating", [(text(x), u64(binary64(x)), u32(binary32(x))) for x in floating_values()]),
        array("from_floating_cases", "from_floating", [(u64(b), text(double_of(b))) for b in from_floating()]),
        array("power_cases", "power", [(text(x), str(k), text(x**k)) for x, k in powers()]),
        array("decimal_cases", "decimal", [(text(x), f'"{x}"') for x in decimals]),
    ]
    header = """\
// Reference vectors of lever::rational, generated by tools/references/rational.py from Python's
// fractions.Fraction, an independent exact implementation (charter §2.2). Do not edit: run the
// script to regenerate; the CI's References job checks that this file is what the script writes.
// Rationals as signed hexadecimal "p/q" in lowest terms ("-1f/3"); integers in signed hexadecimal;
// floating-point values as bit patterns.
#pragma once

#include <cstdint>
#include <string_view>

namespace lever::test::rational_vectors {

// a, b, a + b, a − b, a · b, and a / b ("" for b = 0: lever::outside_domain).
struct field_case { std::string_view a, b, sum, difference, product, quotient; };
struct ordering { std::string_view a, b; int order; };                       // sign of a − b
struct rounding { std::string_view x, floor, ceil, trunc; };
// x, then x correctly rounded to binary64 and to binary32 (±∞ beyond the range, −0 below it).
struct floating { std::string_view x; std::uint64_t binary64; std::uint32_t binary32; };
// A finite binary64 and its exact value.
struct from_floating { std::uint64_t binary64; std::string_view x; };
struct power { std::string_view x; int k; std::string_view power; };
struct decimal { std::string_view hexadecimal, decimal; };

"""
    return header + "\n\n".join(sections) + "\n\n} // namespace lever::test::rational_vectors\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed file instead of writing it")
    args = parser.parse_args(argv)
    text_ = generate()
    if args.check:
        committed = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if committed != text_:
            print(f"{OUTPUT.relative_to(ROOT)} differs from what tools/references/rational.py writes: "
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
