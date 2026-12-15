#!/usr/bin/env python3
"""Reference vectors of the exact probability of events (lever::probability::probability), computed
with Python's fractions.Fraction, an independent exact implementation (charter §2.2, rank 1).

    events.py           write tests/probability/events_vectors.hpp
    events.py --check   regenerate in memory and compare with the committed file (exit 1 if they
                        differ); run by the CI's References job

Four independent variables, their laws over the rationals: X binomial(n, p), Y geometric(q) (the
number of failures before the first success, P(Y = k) = q (1 − q)^k), Z uniform on {lo, …, hi}, B
Bernoulli(r). Each event compares them with constants a, b, c, d, in one of five shapes, written
alike in tests/probability/exact_events.cpp:

    0   (X > a && Y <= b) || Z = c
    1   !(X >= a) || (Y < b && X ≠ c)
    2   (X < a || c <= X) && (Z >= b || !(Y > d))
    3   (B = 1 && Z < a) || (B = 0 && b < X) || (Y >= c && Z <= d)
    4   ((a <= Z && Z <= b) || Z = c) && !(Z = d || Z > b)

P(A) is computed here point by point: the sum, over the points of the product of the supports, of the
product of their masses where A holds — Y's infinite support enumerated up to the largest constant,
the points beyond it gathered into one, of mass (1 − q)^(M + 1) (every comparison with a constant
holds alike on them). The library cuts each line at its constants instead and sums over the pieces.
The parameters include p, r ∈ {0, 1} (pieces of mass 0) and constants outside the supports; of
the 16 events of each shape, at most 3 have the probability 0 or 1.

Deterministic (charter R1): every choice comes from SplitMix64 of a fixed seed, a stream and a
counter (tools/references/integer.py). Standard library only.
"""

from __future__ import annotations

import argparse
import itertools
import sys
from fractions import Fraction
from math import comb
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from integer import Stream  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "tests" / "probability" / "events_vectors.hpp"
ROWS_PER_SHAPE = 16
TRIVIAL_PER_SHAPE = 3

PS = [Fraction(0), Fraction(1, 3), Fraction(1, 2), Fraction(2, 7), Fraction(5, 6), Fraction(1)]
QS = [Fraction(1, 2), Fraction(1, 3), Fraction(3, 4), Fraction(1, 10), Fraction(1)]
RS = [Fraction(0), Fraction(1, 4), Fraction(1, 2), Fraction(1)]

SHAPES = [
    lambda x, y, z, b, a, bb, c, d: (x > a and y <= bb) or z == c,
    lambda x, y, z, b, a, bb, c, d: (not x >= a) or (y < bb and x != c),
    lambda x, y, z, b, a, bb, c, d: (x < a or c <= x) and (z >= bb or not y > d),
    lambda x, y, z, b, a, bb, c, d: (b == 1 and z < a) or (b == 0 and bb < x) or (y >= c and z <= d),
    lambda x, y, z, b, a, bb, c, d: ((a <= z and z <= bb) or z == c) and not (z == d or z > bb),
]
# The variables each shape reads (the others are fixed at one point of mass 1).
READS = ["XYZ", "XY", "XYZ", "XYZB", "Z"]


def binomial(n: int, p: Fraction) -> list[tuple[int, Fraction]]:
    return [(k, comb(n, k) * p**k * (1 - p) ** (n - k)) for k in range(n + 1)]


def geometric(q: Fraction, largest: int) -> list[tuple[int, Fraction]]:
    """The points 0, …, M, M = max(largest, 0), then M + 1 standing for every k > M."""
    top = max(largest, 0)
    points = [(k, q * (1 - q) ** k) for k in range(top + 1)]
    return points + [(top + 1, (1 - q) ** (top + 1))]


def uniform(lo: int, hi: int) -> list[tuple[int, Fraction]]:
    return [(k, Fraction(1, hi - lo + 1)) for k in range(lo, hi + 1)]


def bernoulli(r: Fraction) -> list[tuple[int, Fraction]]:
    return [(0, 1 - r), (1, r)]


def probability(shape: int, laws: dict[str, list[tuple[int, Fraction]]], constants: list[int]) -> Fraction:
    unused = [(0, Fraction(1))]
    lines = [laws[v] if v in READS[shape] else unused for v in "XYZB"]
    total = Fraction(0)
    for (x, mx), (y, my), (z, mz), (b, mb) in itertools.product(*lines):
        if SHAPES[shape](x, y, z, b, *constants):
            total += mx * my * mz * mb
    return total


def rows() -> list[str]:
    stream = Stream(84)
    found = []
    for shape in range(len(SHAPES)):
        kept = decided = 0
        while kept < ROWS_PER_SHAPE:
            n = stream.below(13)
            p, q, r = stream.pick(PS), stream.pick(QS), stream.pick(RS)
            lo = stream.below(7) - 3
            hi = lo + stream.below(11)
            constants = [stream.below(14) - 2 for _ in range(4)]
            laws = {"X": binomial(n, p), "Y": geometric(q, max(constants)), "Z": uniform(lo, hi), "B": bernoulli(r)}
            value = probability(shape, laws, constants)
            assert 0 <= value <= 1
            if value in (0, 1):                  # a few events of probability 0 or 1, not more
                if decided == TRIVIAL_PER_SHAPE:
                    continue
                decided += 1
            kept += 1
            found.append(f'    {{{shape}, {n}, "{p}", "{q}", {lo}, {hi}, "{r}", {{{", ".join(map(str, constants))}}}, '
                         f'"{value}"}},')
    return found


def render() -> str:
    return f"""// Reference vectors of the exact probability of events, generated by tools/references/events.py from
// Python's fractions.Fraction, point by point over the supports, an independent implementation (charter
// §2.2). Do not edit: run the script to regenerate; the CI's References job checks that this file is
// what the script writes.
#pragma once

#include <cstdint>
#include <string_view>

namespace lever::test::event_vectors {{

// X binomial(n, p), Y geometric(q), Z uniform on {{lo, …, hi}}, B Bernoulli(r), over the rationals; the
// event of the given shape with the constants a, b, c, d (tools/references/events.py); P(A).
struct event_case {{
    int shape;
    std::int64_t n;
    std::string_view p, q;
    std::int64_t lo, hi;
    std::string_view r;
    std::int64_t constants[4];
    std::string_view probability;
}};

inline constexpr event_case event_cases[] = {{
{chr(10).join(rows())}
}};

}} // namespace lever::test::event_vectors
"""


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed file instead of writing it")
    args = parser.parse_args(argv)
    text = render()
    if args.check:
        committed = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if committed != text:
            print(f"{OUTPUT.relative_to(ROOT)} differs from what tools/references/events.py writes: "
                  f"run the script and commit the result.")
            return 1
        print(f"{OUTPUT.relative_to(ROOT)} is up to date ({len(text):,} bytes).")
        return 0
    OUTPUT.write_text(text, encoding="utf-8")
    print(f"Wrote {OUTPUT.relative_to(ROOT)} ({len(text):,} bytes).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
