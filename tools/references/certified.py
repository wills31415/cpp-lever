#!/usr/bin/env python3
"""Reference vectors of lever::certified, computed exactly with Python's fractions.Fraction, an
independent implementation (charter §2.2).

    certified.py           write tests/certified/vectors.hpp
    certified.py --check   regenerate in memory and compare with the committed file (exit 1 if they
                           differ); run by the CI's References job

Deterministic (charter R1): every operand comes from a counter-based stream of a fixed seed.

An enclosure [a, b] of binary32 or binary64 bounds (−∞ ≤ a ≤ b ≤ +∞, a < +∞, b > −∞) stands for
every real number between them. For two enclosures, the exact image of + − × ÷ and of √ is computed
over the extended reals with Fractions, as the least and the greatest value at the corners of the
box (0 · ∞ = 0 for bounds; a corner ∞ / ∞ is never an extreme and is skipped), a different
algorithm from the library's case analysis; then each bound is rounded outward by fpa.py's rounding
(rank 1), a zero bound written +0. A divisor or radicand that may lie outside the domain is written
as the pair (NaN, NaN): the operation must throw. The tightest enclosure of rationals p · 2^k / q,
and the correct rounding of a binary64 enclosure in binary32 when both bounds round alike (NaN:
undecided), complete the file. Standard library only (and fpa.py beside this script).
"""

from __future__ import annotations

import argparse
import sys
from fractions import Fraction
from pathlib import Path

from fpa import (BINARY32, BINARY64, DOWN, NEAREST, UP, Format, Stream, encode, hexadecimal, is_inf,
                 negative, round_exact, shaped, square_root, value)

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "tests" / "certified" / "vectors.hpp"
STREAM = 0x4345                         # fixed: "CE"
INF = float("inf")


# Extended reals: a Fraction, or ±INF.

def ext(f: Format, bits: int):
    if is_inf(f, bits):
        return -INF if negative(f, bits) else INF
    return value(f, bits)


def times(x, y):
    if x == 0 or y == 0:
        return Fraction(0)          # 0 · ∞ = 0: an infinite bound is not reached
    return x * y


def over(x, y):
    """x / y for y ≠ 0; None for ∞ / ∞ (never an extreme)."""
    if isinstance(x, float) and isinstance(y, float):
        return None
    if isinstance(y, float):
        return Fraction(0)
    return x / y


def outward(f: Format, x, direction: int) -> int:
    """x rounded in the direction (±∞ kept), a zero written +0."""
    if isinstance(x, float):
        return f.infinity | (f.sign if x < 0 else 0)
    bits = round_exact(f, x, direction)
    return 0 if bits == f.sign else bits


def enclosure_of(f: Format, low, high) -> tuple[int, int]:
    return outward(f, low, DOWN), outward(f, high, UP)


# Operands.

def finite(f: Format, s: Stream) -> int:
    while True:
        bits = shaped(f, s)
        if not is_inf(f, bits) and (bits & ~f.sign) <= f.infinity:
            return 0 if bits == f.sign else bits


def drawn_enclosure(f: Format, s: Stream) -> tuple[int, int]:
    """A point, two neighbours, two drawn bounds, or a half-line or the whole line (an overflow)."""
    shape = s.below(8)
    a = finite(f, s)
    if shape == 0:
        return a, a
    if shape == 1:
        x = value(f, a)
        return a, round_exact(f, x, UP, 1) if x != f.largest else a
    if shape == 2:
        b = finite(f, s)
        low, high = sorted((value(f, a), value(f, b)))
        return outward(f, low, DOWN), (f.infinity if s.below(2) else outward(f, high, UP))
    if shape == 3:
        b = finite(f, s)
        low, high = sorted((value(f, a), value(f, b)))
        return (f.infinity | f.sign if s.below(2) else outward(f, low, DOWN)), outward(f, high, UP)
    b = finite(f, s)
    low, high = sorted((value(f, a), value(f, b)))
    return outward(f, low, DOWN), outward(f, high, UP)


def special_enclosures(f: Format) -> list[tuple[int, int]]:
    one = encode(f, Fraction(1), False)
    largest = encode(f, f.largest, False)
    inf, minus_inf = f.infinity, f.infinity | f.sign
    return [(0, 0), (one, one), (one | f.sign, one), (0, one), (one | f.sign, 0), (1, 1), (1 | f.sign, 1),
            (largest, largest), (largest, inf), (minus_inf, largest | f.sign), (minus_inf, inf), (minus_inf, 0),
            (0, inf), (one, inf), (minus_inf, one | f.sign), (1, one), (largest | f.sign, largest)]


# Operations.

def corners(op, x: tuple, y: tuple):
    values = [v for v in (op(p, q) for p in x for q in y) if v is not None]
    return min(values), max(values)


def operations(f: Format, x: tuple[int, int], y: tuple[int, int]) -> list[int]:
    a, b = ext(f, x[0]), ext(f, x[1])
    c, d = ext(f, y[0]), ext(f, y[1])
    refused = [f.nan, f.nan]
    result = list(enclosure_of(f, a + c, b + d))
    result += enclosure_of(f, a - d, b - c)
    result += enclosure_of(f, *corners(times, (a, b), (c, d)))
    result += refused if c <= 0 <= d else enclosure_of(f, *corners(over, (a, b), (c, d)))
    if a < 0:
        result += refused
    else:
        low, high = square_root(f, x[0], DOWN), square_root(f, x[1], UP)
        result += [0 if low == f.sign else low, high]
    return result


def narrowed(x: tuple[int, int]) -> int:
    """The correct rounding in binary32 of every number of a binary64 enclosure, or NaN (undecided)."""
    a, b = (round_exact(BINARY32, ext(BINARY64, bits), NEAREST) if not is_inf(BINARY64, bits)
            else BINARY32.infinity | (BINARY32.sign if negative(BINARY64, bits) else 0) for bits in x)
    if (a & ~BINARY32.sign) == 0 and (b & ~BINARY32.sign) == 0:
        return BINARY32.sign if ext(BINARY64, x[1]) < 0 else 0     # −0 only for a negative number
    return a if a == b else BINARY32.nan


def rationals(s: Stream, count: int) -> list[tuple[int, int, int]]:
    """p · 2^k / q: small and 64-bit numerators and denominators, scales from the subnormals to
    beyond the overflow."""
    cases = [(1, 3, 0), (1, 10, 0), (-1, 3, 0), (2**53 + 1, 1, 0), (-(2**63), 1, 0), (2**63 - 1, 1, 0), (1, 1, 1024),
             (3, 1, 1023), (-1, 1, -1075), (1, 1, -1074), (1, 1, -1080), (1, 3, -1074), (1, 1, -150), (3, 1, -150),
             (1, 1, 128), (-1, 1, 127), (16777217, 1, 0), (2**24 - 1, 2**24, 128)]
    while len(cases) < count:
        shape = s.below(3)
        p = s.word() >> (1 + s.below(63)) if shape else s.below(1000)      # below 2^63
        q = (s.word() >> (1 + s.below(63))) + 1 if shape != 1 else s.below(1000) + 1
        k = s.below(2400) - 1200 if shape == 2 else s.below(200) - 100
        cases.append((-p if s.below(2) else p, q, k))
    return cases


# Writing.

def generate() -> str:
    sections = []
    for f, suffix, number in ((BINARY64, "64", 1), (BINARY32, "32", 2)):
        s = Stream(STREAM + number)
        enclosures = special_enclosures(f)
        pairs = [(x, y) for x in enclosures for y in enclosures[::3]]
        while len(pairs) < 500:
            pairs.append((drawn_enclosure(f, s), drawn_enclosure(f, s)))
        h = lambda bits, f=f: hexadecimal(f, bits)                       # noqa: E731
        rows = []
        for x, y in pairs:
            results = operations(f, x, y)
            narrow = f", {hexadecimal(BINARY32, narrowed(x))}" if f is BINARY64 else ""
            rows.append(f"    {{{h(x[0])}, {h(x[1])}, {h(y[0])}, {h(y[1])}, {{{', '.join(h(r) for r in results)}}}{narrow}}},")
        kind = "enclosure_case64" if f is BINARY64 else "enclosure_case32"
        sections.append("\n".join([f"inline constexpr {kind} operations{suffix}[] = {{"] + rows + ["};"]))
        rows = []
        for p, q, k in rationals(s, 200):
            low, high = enclosure_of(f, Fraction(p, q) * Fraction(2) ** k, Fraction(p, q) * Fraction(2) ** k)
            numerator = "-9223372036854775807 - 1" if p == -(2**63) else str(p)  # no literal for −2^63
            rows.append(f"    {{{numerator}, {q}u, {k}, {h(low)}, {h(high)}}},")
        sections.append("\n".join([f"inline constexpr rational_case<{'std::uint64_t' if f is BINARY64 else 'std::uint32_t'}> "
                                   f"rationals{suffix}[] = {{"] + rows + ["};"]))
    header = """// Generated by tools/references/certified.py: do not edit. Reference vectors of lever::certified,
// computed exactly with Python's fractions.Fraction and rounded outward by tools/references/fpa.py.
// Bit patterns; (NaN, NaN) for an operation that must throw.
#pragma once

#include <cstdint>

namespace lever::test::certified_vectors {

// x = [a, b], y = [c, d]; results: x + y, x − y, x × y, x ÷ y, √x, each as (lower, upper); for
// binary64, the correct rounding of x in binary32 (NaN: undecided).
struct enclosure_case64 { std::uint64_t a, b, c, d; std::uint64_t results[10]; std::uint32_t narrowed; };
struct enclosure_case32 { std::uint32_t a, b, c, d; std::uint32_t results[10]; };

// The tightest enclosure of p · 2^k / q.
template <class U>
struct rational_case { long long p; unsigned long long q; int k; U lower, upper; };

"""
    return header + "\n\n".join(sections) + "\n\n} // namespace lever::test::certified_vectors\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed file instead of writing it")
    args = parser.parse_args(argv)
    text = generate()
    if args.check:
        committed = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if committed != text:
            print(f"{OUTPUT.relative_to(ROOT)} differs from what tools/references/certified.py writes: "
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
