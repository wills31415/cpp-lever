#!/usr/bin/env python3
"""Reference vectors of lever::floating_point_arithmetic, computed exactly with Python's fractions.Fraction, an
independent implementation (charter §2.2).

    fpa.py           write tests/floating_point_arithmetic/vectors.hpp
    fpa.py --check   regenerate in memory and compare with the committed file (exit 1 if they
                     differ); run by the CI's References job

Deterministic (charter R1): every operand comes from a counter-based stream, SplitMix64 of a fixed
seed, a stream number and a counter; the file is the same everywhere.

Every result is the exact value (a Fraction; integer square roots for √) rounded by this script to
binary32 or binary64 in the four directions of IEEE 754, overflow and the signs of zero included
(rank 1). The rounding is checked against Python's own where Python has one, in binary64:
float(Fraction) and math.fsum (correctly rounded to nearest), math.nextafter, math.ulp and
math.frexp (representation). Bit patterns only: the tests compare bits (any NaN for NaN). Standard
library only.
"""

from __future__ import annotations

import argparse
import math
import struct
import sys
from dataclasses import dataclass
from fractions import Fraction
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "tests" / "floating_point_arithmetic" / "vectors.hpp"
SEED = 0x4C45_5645_525F_4650            # fixed: "LEVER_FP"
MASK = (1 << 64) - 1

NEAREST, ZERO, UP, DOWN = range(4)      # the order of the tests' arrays
DIRECTIONS = (NEAREST, ZERO, UP, DOWN)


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


@dataclass(frozen=True)
class Format:
    name: str
    width: int          # bits of the pattern
    precision: int      # p
    emin: int
    emax: int

    @property
    def fraction_bits(self) -> int:
        return self.precision - 1

    @property
    def exponent_bits(self) -> int:
        return self.width - self.precision

    @property
    def sign(self) -> int:
        return 1 << (self.width - 1)

    @property
    def infinity(self) -> int:
        return ((1 << self.exponent_bits) - 1) << self.fraction_bits

    @property
    def nan(self) -> int:                         # the quiet NaN the vectors write for any NaN
        return self.infinity | (1 << (self.fraction_bits - 1))

    @property
    def largest(self) -> Fraction:
        return Fraction(2) ** self.emax * (2 - Fraction(2) ** (1 - self.precision))

    @property
    def bias(self) -> int:
        return self.emax


BINARY64 = Format("binary64", 64, 53, -1022, 1023)
BINARY32 = Format("binary32", 32, 24, -126, 127)


# Decoding: a pattern is ("nan", sign), ("inf", sign) or ("finite", sign, exact value ≥ 0).

def is_nan(f: Format, bits: int) -> bool:
    return (bits & ~f.sign) > f.infinity


def is_inf(f: Format, bits: int) -> bool:
    return (bits & ~f.sign) == f.infinity


def negative(f: Format, bits: int) -> bool:
    return (bits & f.sign) != 0


def value(f: Format, bits: int) -> Fraction:
    """The exact value of a finite pattern (−0 is 0)."""
    biased = (bits >> f.fraction_bits) & ((1 << f.exponent_bits) - 1)
    fraction = bits & ((1 << f.fraction_bits) - 1)
    if biased == 0:
        magnitude = Fraction(fraction) * Fraction(2) ** (f.emin - f.fraction_bits)
    else:
        magnitude = Fraction(fraction | (1 << f.fraction_bits)) * Fraction(2) ** (biased - f.bias - f.fraction_bits)
    return -magnitude if negative(f, bits) else magnitude


def floor_log2(x: Fraction) -> int:
    """e with 2^e ≤ x < 2^(e+1), for x > 0."""
    e = x.numerator.bit_length() - x.denominator.bit_length()
    if Fraction(2) ** e > x:
        e -= 1
    assert Fraction(2) ** e <= x < Fraction(2) ** (e + 1)
    return e


def encode(f: Format, magnitude: Fraction, sign: bool) -> int:
    """The pattern of a representable magnitude (0 included), or ±∞ for 2^(emax+1) and beyond."""
    s = f.sign if sign else 0
    if magnitude == 0:
        return s
    if magnitude >= Fraction(2) ** (f.emax + 1):
        return s | f.infinity
    e = floor_log2(magnitude)
    if e < f.emin:                                # subnormal
        m = magnitude / Fraction(2) ** (f.emin - f.fraction_bits)
        assert m.denominator == 1
        return s | m.numerator
    m = magnitude / Fraction(2) ** (e - f.fraction_bits)
    assert m.denominator == 1 and m.numerator >> f.fraction_bits == 1
    return s | ((e + f.bias) << f.fraction_bits) | (m.numerator - (1 << f.fraction_bits))


def round_exact(f: Format, x: Fraction, direction: int, tail: int = 0, zero_sign: bool = False) -> int:
    """x + tail·ε (ε > 0 infinitely small, tail in {−1, 0, 1}) rounded to the format in the
    direction: IEEE 754 rounding with gradual underflow and overflow. zero_sign is the sign of an
    exact zero (x = 0, tail = 0), which depends on the operation."""
    if x == 0 and tail == 0:
        return f.sign if zero_sign else 0
    sign = x < 0 if x != 0 else tail < 0
    m = abs(x)
    t = tail if not sign else -tail              # the tail on the magnitude
    # Directions on the magnitude: away from zero ("up") or toward zero ("down"), or nearest.
    away = (direction == UP and not sign) or (direction == DOWN and sign)
    toward = direction == ZERO or (direction == UP and sign) or (direction == DOWN and not sign)
    if m == 0:                                    # ±ε: below every positive number
        return encode(f, Fraction(2) ** (f.emin - f.fraction_bits), sign) if away else (f.sign if sign else 0)
    e = floor_log2(m)
    if t < 0 and m == Fraction(2) ** e:           # just below a power of two: the binade below
        e -= 1
    quantum = Fraction(2) ** (max(e, f.emin) - f.fraction_bits)
    scaled = m / quantum
    n = scaled.numerator // scaled.denominator
    fraction = scaled - n
    if fraction == 0 and t < 0:                   # just below the grid point n
        n -= 1
        fraction = Fraction(1)                    # "1 − ε"
        half = 1
    elif fraction == 0:
        half = -1 if t > 0 else 0                 # exact (t = 0) or just above n
    elif fraction == Fraction(1, 2):
        half = t                                  # a tie, unless the tail decides
    else:
        half = -1 if fraction < Fraction(1, 2) else 1
    inexact = not (fraction == 0 and t == 0)
    if away:
        k = n + (1 if inexact else 0)
    elif toward:
        k = n
    else:
        k = n + 1 if half > 0 or (half == 0 and inexact and n % 2 == 1) else n
    result = k * quantum
    if result >= Fraction(2) ** (f.emax + 1):     # overflow
        return (f.sign if sign else 0) | (f.infinity if not toward else encode(f, f.largest, False))
    return encode(f, result, sign)


# The operations of IEEE 754, on patterns, in a direction.

def add(f: Format, a: int, b: int, direction: int) -> int:
    if is_nan(f, a) or is_nan(f, b):
        return f.nan
    if is_inf(f, a) and is_inf(f, b):
        return a if negative(f, a) == negative(f, b) else f.nan
    if is_inf(f, a):
        return a
    if is_inf(f, b):
        return b
    exact = value(f, a) + value(f, b)
    if exact == 0:
        both_zero = value(f, a) == 0 and value(f, b) == 0
        if both_zero and negative(f, a) == negative(f, b):
            zero_sign = negative(f, a)
        else:
            zero_sign = direction == DOWN
        return round_exact(f, exact, direction, zero_sign=zero_sign)
    return round_exact(f, exact, direction)


def subtract(f: Format, a: int, b: int, direction: int) -> int:
    return add(f, a, b if is_nan(f, b) else b ^ f.sign, direction)


def multiply(f: Format, a: int, b: int, direction: int) -> int:
    sign = negative(f, a) != negative(f, b)
    if is_nan(f, a) or is_nan(f, b):
        return f.nan
    if is_inf(f, a) or is_inf(f, b):
        other = b if is_inf(f, a) else a
        if not is_inf(f, other) and value(f, other) == 0:
            return f.nan
        return (f.sign if sign else 0) | f.infinity
    return round_exact(f, value(f, a) * value(f, b), direction, zero_sign=sign)


def divide(f: Format, a: int, b: int, direction: int) -> int:
    sign = negative(f, a) != negative(f, b)
    s = f.sign if sign else 0
    if is_nan(f, a) or is_nan(f, b) or (is_inf(f, a) and is_inf(f, b)):
        return f.nan
    if is_inf(f, a):
        return s | f.infinity
    if is_inf(f, b):
        return s
    if value(f, b) == 0:
        return f.nan if value(f, a) == 0 else s | f.infinity
    return round_exact(f, value(f, a) / value(f, b), direction, zero_sign=sign)


def square_root(f: Format, a: int, direction: int) -> int:
    if is_nan(f, a):
        return f.nan
    if not is_inf(f, a) and value(f, a) == 0:
        return a                                  # √(±0) = ±0
    if negative(f, a):
        return f.nan
    if is_inf(f, a):
        return a
    x = value(f, a)
    # √x = (r + δ) / 2^k with r = ⌊√(x · 4^k)⌋, 0 ≤ δ < 1: k makes 2^−k at most a quarter of the
    # quantum of the result, so that no rounding boundary lies strictly between r / 2^k and
    # (r + 1) / 2^k, and the sign of δ is all the rounding needs.
    k = f.precision + 4 - floor_log2(x) // 2
    scaled = x * Fraction(4) ** k
    integer = scaled.numerator // scaled.denominator
    r = math.isqrt(integer)
    tail = 0 if (scaled.denominator == 1 and r * r == integer) else 1
    return round_exact(f, Fraction(r) / Fraction(2) ** k, direction, tail)


def narrow(a: int, direction: int) -> int:
    """A binary64 rounded to binary32."""
    if is_nan(BINARY64, a):
        return BINARY32.nan
    if is_inf(BINARY64, a):
        return BINARY32.infinity | (BINARY32.sign if negative(BINARY64, a) else 0)
    return round_exact(BINARY32, value(BINARY64, a), direction, zero_sign=negative(BINARY64, a))


def total(f: Format, terms: list[int], direction: int) -> int:
    """The correctly rounded sum, with the zero signs of lever::floating_point_arithmetic::sum: an exactly zero sum is −0
    toward −∞ unless every term is +0, and +0 elsewhere unless every term is −0 (+0 if empty)."""
    if any(is_nan(f, t) for t in terms):
        return f.nan
    infinities = {negative(f, t) for t in terms if is_inf(f, t)}
    if len(infinities) == 2:
        return f.nan
    if infinities:
        return f.infinity | (f.sign if infinities.pop() else 0)
    exact = sum((value(f, t) for t in terms), Fraction(0))
    if exact == 0:
        if direction == DOWN:
            zero_sign = not all(t == 0 for t in terms)
        else:
            zero_sign = bool(terms) and all(t == f.sign for t in terms)
        return round_exact(f, exact, direction, zero_sign=zero_sign)
    return round_exact(f, exact, direction)


# Cross-checks against Python's own correct rounding.

def double_bits(x: float) -> int:
    return struct.unpack("<Q", struct.pack("<d", x))[0]


def float_of(bits: int) -> float:
    return struct.unpack("<d", struct.pack("<Q", bits))[0]


def check_against_python() -> None:
    s = Stream(99)
    for _ in range(2000):
        q = Fraction(s.word() - (1 << 63), s.word() | 1) * Fraction(2) ** (s.below(2200) - 1100)
        try:
            expected = double_bits(float(q))
        except OverflowError:
            expected = BINARY64.infinity | (BINARY64.sign if q < 0 else 0)
        assert round_exact(BINARY64, q, NEAREST) == expected, q
        # Directed: the two neighbours of the nearest, bracketing q.
        up, down = round_exact(BINARY64, q, UP), round_exact(BINARY64, q, DOWN)
        if not is_inf(BINARY64, up) and not is_inf(BINARY64, down):
            assert value(BINARY64, down) <= q <= value(BINARY64, up)
            assert up == down or float_of(up) == math.nextafter(float_of(down), math.inf)
    for _ in range(2000):
        x = float_of(s.word())
        if math.isfinite(x):
            b = double_bits(x)
            assert round_exact(BINARY64, value(BINARY64, b), UP, 1) == double_bits(math.nextafter(x, math.inf))
            assert round_exact(BINARY64, value(BINARY64, b), DOWN, -1) == double_bits(math.nextafter(x, -math.inf))
            if x != 0:
                assert floor_log2(abs(value(BINARY64, b))) == math.frexp(x)[1] - 1


# Operands.

def special(f: Format) -> list[int]:
    one = encode(f, Fraction(1), False)
    patterns = [0, f.sign, 1, f.sign | 1, 1 << f.fraction_bits, encode(f, f.largest, False),
                encode(f, f.largest, True), f.infinity, f.infinity | f.sign, f.nan, one, one | f.sign,
                encode(f, Fraction(3), False), one + 1, (1 << f.fraction_bits) - 1]
    return patterns


def shaped(f: Format, s: Stream) -> int:
    """A pattern of several shapes: uniform bits, near 1, subnormal, near the overflow, an integer."""
    shape = s.below(6)
    sign = f.sign if s.below(2) else 0
    word = s.word() & ((1 << f.width) - 1)
    if shape == 0:
        return word
    exponent_mask = (1 << f.fraction_bits) - 1
    if shape == 1:                                # exponent within ±8 of 0
        return sign | ((f.bias + s.below(17) - 8) << f.fraction_bits) | (word & exponent_mask)
    if shape == 2:                                # subnormal or the least normals
        return sign | (word & ((1 << (f.fraction_bits + 1)) - 1))
    if shape == 3:                                # near the overflow
        return sign | ((2 * f.bias - s.below(4)) << f.fraction_bits) | (word & exponent_mask)
    if shape == 4:                                # a small integer
        return encode(f, Fraction(s.below(1 << 12)), bool(sign))
    return sign | ((f.bias + s.below(2 * f.bias) - f.bias + 1) << f.fraction_bits) | (word & exponent_mask)


def partner(f: Format, s: Stream, a: int) -> int:
    """A second operand: independent, or close to a (cancellation, quotients and products near 1,
    sums at a tie)."""
    shape = s.below(4)
    if shape == 0 or is_nan(f, a) or is_inf(f, a) or value(f, a) == 0:
        return shaped(f, s)
    x = value(f, a)
    if shape == 1:                                # a · (1 ± small), rounded: cancellation
        y = x * (1 + Fraction(s.word() - (1 << 63), 1 << (63 + 10 + s.below(30))))
        return round_exact(f, y, NEAREST) ^ (f.sign if s.below(2) else 0)
    if shape == 2:                                # half an ulp of a, or a little less or more: ties
        e = floor_log2(abs(x))
        half = Fraction(2) ** (max(e, f.emin) - f.precision)
        return round_exact(f, half * (1 + Fraction(s.below(3) - 1, 1 << 20)), NEAREST) ^ (f.sign if s.below(2) else 0)
    return a ^ (f.sign if s.below(2) else 0)      # ±a: x − x, x / x


def pairs(f: Format, stream: int, count: int) -> list[tuple[int, int]]:
    s = Stream(stream)
    sp = special(f)
    result = [(a, b) for a in sp[::2] for b in sp[1::3]]
    while len(result) < count:
        a = shaped(f, s)
        result.append((a, partner(f, s, a)))
    return result


def representation_values(f: Format, stream: int, count: int) -> list[int]:
    s = Stream(stream)
    values = special(f) + [(1 << f.fraction_bits) + 1, f.sign | (2 << f.fraction_bits)]
    while len(values) < count:
        values.append(shaped(f, s))
    return values


def two_sum_pairs(f: Format, stream: int, count: int) -> list[tuple[int, int]]:
    result = []
    for a, b in pairs(f, stream, 4 * count):
        if all(not is_nan(f, x) and not is_inf(f, x) for x in (a, b)):
            if not is_inf(f, add(f, a, b, NEAREST)):
                result.append((a, b))
        if len(result) == count:
            break
    return result


def exponent_of(f: Format, bits: int) -> int:
    return floor_log2(abs(value(f, bits)))


def two_product_pairs(f: Format, stream: int, count: int) -> list[tuple[int, int]]:
    """Pairs in the domain of two_product: finite product, exponents of sum ≥ −969 (−101)."""
    bound = -969 if f is BINARY64 else -101
    result = []
    for a, b in pairs(f, stream, 8 * count):
        if any(is_nan(f, x) or is_inf(f, x) for x in (a, b)):
            continue
        if value(f, a) != 0 and value(f, b) != 0:
            if exponent_of(f, a) + exponent_of(f, b) < bound:
                continue
        if is_inf(f, multiply(f, a, b, NEAREST)):
            continue
        result.append((a, b))
        if len(result) == count:
            break
    return result


def sums(f: Format, stream: int, count: int) -> list[list[int]]:
    s = Stream(stream)
    lists: list[list[int]] = [[], [0], [f.sign], [0, f.sign], [f.sign, f.sign]]
    one = encode(f, Fraction(1), False)
    big = encode(f, Fraction(2) ** (f.emax - 1), False)
    lists += [[big, one, big ^ f.sign], [one, encode(f, Fraction(2) ** -(f.precision + 7), False)],
              [encode(f, f.largest, False)] * 2, [encode(f, f.largest, False), encode(f, f.largest, True), 1],
              [f.infinity, one], [f.infinity, f.infinity | f.sign], [f.nan, one], [1, 1, f.sign | 1]]
    while len(lists) < count:
        n = 1 + s.below(12)
        terms = [shaped(f, s) for _ in range(n)]
        terms = [t for t in terms if not is_nan(f, t) and not is_inf(f, t)] or [one]
        if s.below(3) == 0:                       # an almost zero sum: the opposite of the rounded sum
            terms.append(total(f, terms, NEAREST) ^ f.sign)
        lists.append(terms)
    return lists


# Writing.

def hexadecimal(f: Format, bits: int) -> str:
    return f"0x{bits:0{f.width // 4}x}u"


def array(name: str, kind: str, rows: list[str]) -> str:
    return "\n".join([f"inline constexpr {kind} {name}[] = {{"] + [f"    {{{row}}}," for row in rows] + ["};"])


def four(f: Format, results: list[int]) -> str:
    return "{" + ", ".join(hexadecimal(f, r) for r in results) + "}"


def generate() -> str:
    check_against_python()
    sections = []
    for f, suffix, stream in ((BINARY64, "64", 0), (BINARY32, "32", 10)):
        h = lambda bits, f=f: hexadecimal(f, bits)                       # noqa: E731
        rows = []
        for x in representation_values(f, stream + 1, 120):
            if is_nan(f, x) or is_inf(f, x):
                e = "lever_infinite_exponent"
            elif value(f, x) == 0:
                e = "lever_zero_exponent"
            else:
                e = str(exponent_of(f, x))
            if is_nan(f, x):
                ulp, up, down = f.nan, f.nan, f.nan
            elif is_inf(f, x):
                ulp = f.infinity
                up = x if not negative(f, x) else encode(f, f.largest, True)
                down = x if negative(f, x) else encode(f, f.largest, False)
            else:
                v = value(f, x)
                ev = max(exponent_of(f, x) if v != 0 else f.emin, f.emin)
                ulp = encode(f, Fraction(2) ** (ev - f.fraction_bits), False)
                up = round_exact(f, v, UP, 1)
                down = round_exact(f, v, DOWN, -1)
                if f is BINARY64:                 # Python's representation functions agree
                    assert double_bits(math.nextafter(float_of(x), math.inf)) == up or v == 0
                    assert double_bits(math.nextafter(float_of(x), -math.inf)) == down or v == 0
                    assert double_bits(math.ulp(float_of(x))) == ulp
            rows.append(f"{h(x)}, {e}, {h(ulp)}, {h(up)}, {h(down)}")
        sections.append(array(f"representation{suffix}", f"representation_case<std::uint{f.width}_t>", rows))

        rows = []
        for a, b in two_sum_pairs(f, stream + 2, 120):
            s_ = add(f, a, b, NEAREST)
            error = value(f, a) + value(f, b) - value(f, s_)
            e_ = round_exact(f, error, NEAREST)
            assert value(f, e_) == error
            rows.append(f"{h(a)}, {h(b)}, {h(s_)}, {h(e_)}")
        sections.append(array(f"two_sum{suffix}", f"error_free_case<std::uint{f.width}_t>", rows))

        rows = []
        for a, b in two_product_pairs(f, stream + 3, 120):
            p = multiply(f, a, b, NEAREST)
            error = value(f, a) * value(f, b) - value(f, p)
            e_ = round_exact(f, error, NEAREST)
            assert value(f, e_) == error
            rows.append(f"{h(a)}, {h(b)}, {h(p)}, {h(e_)}")
        sections.append(array(f"two_product{suffix}", f"error_free_case<std::uint{f.width}_t>", rows))

        rows = []
        for a, b in pairs(f, stream + 4, 160):
            results = [four(f, [operation(f, a, b, d) for d in DIRECTIONS]) for operation in (add, subtract, multiply, divide)]
            results.append(four(f, [square_root(f, a, d) for d in DIRECTIONS]))
            rows.append(f"{h(a)}, {h(b)}, " + ", ".join(results))
        sections.append(array(f"directed{suffix}", f"directed_case<std::uint{f.width}_t>", rows))

        rows = []
        for terms in sums(f, stream + 5, 60):
            results = [total(f, terms, d) for d in DIRECTIONS]
            if f is BINARY64 and all(not is_nan(f, t) and not is_inf(f, t) for t in terms):
                exact = sum((value(f, t) for t in terms), Fraction(0))
                if exact != 0 and not is_inf(f, results[0]):
                    try:
                        assert double_bits(math.fsum(float_of(t) for t in terms)) == results[0]
                    except OverflowError:           # an intermediate overflow of fsum's partials
                        pass
            rows.append(f"{four(f, results)}, {len(terms)}, {{{', '.join(h(t) for t in terms) or '0'}}}")
        sections.append(array(f"sum{suffix}", f"sum_case<std::uint{f.width}_t>", rows))

    s = Stream(30)
    rows = []
    narrowing = [0, 1 << 63, 0x3FF0_0000_0000_0001, 0x3FF0_0000_1000_0000, 0x3FF0_0000_1000_0001,
                 0x3810_0000_0000_0000, 0x36A0_0000_0000_0000, 0x3690_0000_0000_0000, 0x47EF_FFFF_F000_0000,
                 0x47EF_FFFF_EFFF_FFFF, 0x7FEF_FFFF_FFFF_FFFF, BINARY64.infinity, BINARY64.nan]
    while len(narrowing) < 80:
        bits = s.word()
        if s.below(2):                            # within binary32's range and below
            bits = (bits & 0x800F_FFFF_FFFF_FFFF) | ((1023 + s.below(320) - 170) << 52)
        narrowing.append(bits)
    for x in narrowing:
        rows.append(f"{hexadecimal(BINARY64, x)}, {four(BINARY32, [narrow(x, d) for d in DIRECTIONS])}")
    sections.append(array("narrowing", "narrowing_case", rows))

    header = """\
// Reference vectors of lever::floating_point_arithmetic, generated by tools/references/fpa.py from exact values
// (Python's fractions.Fraction and integer square roots) rounded by the script to binary32 and
// binary64 in the four directions of IEEE 754 (charter §2.2). Do not edit: run the script to
// regenerate; the CI's References job checks that this file is what the script writes. Values are
// bit patterns; a NaN result is written as the quiet NaN 0x7ff8… / 0x7fc… and matches any NaN.
// Directions are in the order to_nearest, toward_zero, toward_positive, toward_negative.
#pragma once

#include <climits>
#include <cstddef>
#include <cstdint>

namespace lever::test::fpa_vectors {

inline constexpr int lever_zero_exponent = INT_MIN;     // floating_point_arithmetic::exponent(±0)
inline constexpr int lever_infinite_exponent = INT_MAX; // floating_point_arithmetic::exponent(±∞), floating_point_arithmetic::exponent(NaN)

// x, exponent(x), ulp(x), successor(x), predecessor(x).
template <class U>
struct representation_case { U x; int exponent; U ulp, successor, predecessor; };
// a, b, and the rounded result with its exact error (two_sum: a + b; two_product: a · b).
template <class U>
struct error_free_case { U a, b, rounded, error; };
// a, b, then a + b, a − b, a · b, a / b and √a in the four directions.
template <class U>
struct directed_case { U a, b, sum[4], difference[4], product[4], quotient[4], root[4]; };
// The sum of the terms in the four directions; count terms (the array holds one 0 when empty).
template <class U>
struct sum_case { U sum[4]; std::size_t count; U terms[16]; };
// A binary64 and its rounding to binary32 in the four directions.
struct narrowing_case { std::uint64_t x; std::uint32_t narrowed[4]; };

"""
    return header + "\n\n".join(sections) + "\n\n} // namespace lever::test::fpa_vectors\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed file instead of writing it")
    args = parser.parse_args(argv)
    text = generate()
    if args.check:
        committed = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if committed != text:
            print(f"{OUTPUT.relative_to(ROOT)} differs from what tools/references/fpa.py writes: "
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
