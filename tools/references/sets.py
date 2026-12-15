#!/usr/bin/env python3
"""Reference vectors of lever::sets::interval, computed from membership alone, an algorithm
independent of the library's (charter §2.2, rank 2).

    sets.py           write tests/sets/vectors.hpp
    sets.py --check   regenerate in memory and compare with the committed file (exit 1 if they
                      differ); run by the CI's References job

The library decides inclusion, equality, intersection, the convex hull and the difference by comparing
the sides of two intervals. This script never compares sides: it defines each interval by its membership predicate
(the constructor's semantics: a value included, sets.open(value) excluded, ±infinity unbounded, a
floating-point ±∞ as ±infinity, +∞ below or −∞ above giving the empty set), evaluates the predicates
on witness points, and reads every answer from the witnesses. Between two consecutive bound values
the membership of an interval whose bounds are among them is constant, so finitely many witnesses
decide everything:

- the real line (double bounds): each bound value, the midpoint of two consecutive ones, and one point
  below and above all of them, as exact fractions;
- ℤ (int bounds, the points being all integers, not only ints): each bound value v and v ± 1.

The difference A ∖ B is the set of the witnesses in A and not in B: its number of pieces is the number
of runs of consecutive witnesses in it, and its membership is read on the points of the family. The
union A ∪ B, the symmetric difference A Δ B and the complement of A are read the same way; the number
of pieces of a union in its normal form (sorted, two intervals that touch made one) is its number of
runs.

The normal form is read from the smallest and the largest witness in the set (unbounded when it is the
outermost witness; an excluded bound when it is a midpoint, or an integer that int cannot hold).
Values are chosen from fixed pools (exact binary64 values written in hexadecimal, int32 values up to
its limits) by a counter-based stream, SplitMix64 of a fixed seed: deterministic, the same file
everywhere. Standard library only.
"""

from __future__ import annotations

import argparse
import struct
import sys
from fractions import Fraction
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "tests" / "sets" / "vectors.hpp"
SEED = 0x4C45_5645_525F_5345            # fixed: "LEVER_SE"
MASK = (1 << 64) - 1
INT_MIN, INT_MAX = -(1 << 31), (1 << 31) - 1

# Kinds of a bound argument, as the C++ test builds it.
VALUE, OPEN, PLUS_INFINITY, MINUS_INFINITY = 0, 1, 2, 3
# Kinds of a side of the normal form.
CLOSED, EXCLUDED, UNBOUNDED = 0, 1, 2

DOUBLES = [float.fromhex(h) for h in (
    "0x0p+0", "-0x0p+0", "0x1p+0", "-0x1p+0", "0x1p-1", "0x1p+1", "0x1.8p+1", "-0x1.4p+1",
    "0x1.0000000000001p+0", "0x1.fffffffffffffp-1", "0x0.0000000000001p-1022", "0x1.fffffffffffffp+1023",
    "0x1.999999999999ap-4", "inf", "-inf")]
INTS = [0, 1, -1, 2, 3, -5, 7, 10, INT_MAX, INT_MAX - 1, INT_MIN, INT_MIN + 1]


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

    def pick(self, items: list):
        return items[self.word() % len(items)]


def finite(x) -> bool:
    return not isinstance(x, float) or (x == x and abs(x) != float("inf"))


def exact(x) -> Fraction:
    return Fraction(x)


def predicate(lower: tuple, upper: tuple):
    """x ∈ {x : lower ≤ x ≤ upper} for an exact point x, by the constructor's semantics."""

    def side(arg: tuple, is_lower: bool):
        kind, value = arg
        if kind == PLUS_INFINITY or (kind in (VALUE, OPEN) and value == float("inf")):
            return (lambda x: False) if is_lower else (lambda x: True)
        if kind == MINUS_INFINITY or (kind in (VALUE, OPEN) and value == float("-inf")):
            return (lambda x: True) if is_lower else (lambda x: False)
        v = exact(value)
        if kind == OPEN:
            return (lambda x: v < x) if is_lower else (lambda x: x < v)
        return (lambda x: v <= x) if is_lower else (lambda x: x <= v)

    above, below = side(lower, True), side(upper, False)
    return lambda x: above(x) and below(x)


def bound_values(*arguments) -> list[Fraction]:
    values = {exact(v) for kind, v in arguments if kind in (VALUE, OPEN) and finite(v)}
    return sorted(values) or [Fraction(0)]


def witnesses(values: list[Fraction], discrete: bool) -> list[Fraction]:
    if discrete:
        return sorted({w for v in values for w in (v - 1, v, v + 1)})
    points = [values[0] - 1]
    for a, b in zip(values, values[1:]):
        points += [a, (a + b) / 2]
    return points + [values[-1], values[-1] + 1]


def normal_form(member, points: list[Fraction], discrete: bool) -> tuple:
    """(empty, lower kind, lower value, upper kind, upper value) read from the witnesses."""
    inside = [w for w in points if member(w)]
    if not inside:
        return (True, CLOSED, Fraction(0), CLOSED, Fraction(0))
    first, last = inside[0], inside[-1]

    def side(w: Fraction, outermost: Fraction, step: int):
        if w == outermost:
            return UNBOUNDED, Fraction(0)
        if discrete:
            return (CLOSED, w) if INT_MIN <= w <= INT_MAX else (EXCLUDED, w + step)
        position = points.index(w)
        if position % 2 == 1:                    # a bound value
            return CLOSED, w
        return EXCLUDED, points[position + step]  # a midpoint: the bound value next to it is excluded

    lower = side(first, points[0], -1)
    upper = side(last, points[-1], 1)
    return (False,) + lower + upper


def hull(member_a, member_b, points: list[Fraction]):
    """The smallest convex set containing A ∪ B, evaluated on the witnesses."""
    union = [w for w in points if member_a(w) or member_b(w)]
    return lambda x: any(p <= x for p in union) and any(x <= q for q in union)


def spec(s: Stream, pool: list, discrete: bool) -> tuple:
    def argument(is_lower: bool) -> tuple:
        r = s.word() % 16
        if r == 0:
            return (MINUS_INFINITY if is_lower else PLUS_INFINITY, 0)
        if r == 1:
            return (PLUS_INFINITY if is_lower else MINUS_INFINITY, 0)  # the empty set
        return (OPEN if r < 7 else VALUE, s.pick(pool))
    return (argument(True), argument(False))


def membership_points(pool: list, discrete: bool) -> list:
    if discrete:
        return sorted({v + d for v in pool for d in (-1, 0, 1) if INT_MIN <= v + d <= INT_MAX})
    extra = [float.fromhex("0x1.8p-1"), float.fromhex("-0x1.8p+0"), float("nan")]
    seen, points = set(), []
    for x in pool + extra:
        key = struct.pack("<d", x)
        if key not in seen:
            seen.add(key)
            points.append(x)
    return points


def generate_family(name: str, pool: list, discrete: bool, count: int, stream: int) -> tuple[list[str], list[str]]:
    s = Stream(stream)
    pairs = [(spec(s, pool, discrete), spec(s, pool, discrete)) for _ in range(count)]
    points = membership_points(pool, discrete)

    def literal(v) -> str:
        if discrete:
            v = int(v)
            return "INT32_MIN" if v == INT_MIN else str(v)
        return f"0x{struct.unpack('<Q', struct.pack('<d', float(v)))[0]:016x}u"

    def side_literal(kind: int, value) -> str:
        return f"{kind}, {literal(value)}"

    def form(nf: tuple) -> str:
        return "{" + ("true" if nf[0] else "false") + ", " + side_literal(nf[1], nf[2]) + ", " + side_literal(nf[3], nf[4]) + "}"

    def argument(arg: tuple) -> str:
        kind, value = arg
        return f"{kind}, {literal(value if kind in (VALUE, OPEN) else 0)}"

    rows = []
    for a, b in pairs:
        values = bound_values(*a, *b)
        wit = witnesses(values, discrete)
        member_a, member_b = predicate(*a), predicate(*b)
        meet = lambda x, ma=member_a, mb=member_b: ma(x) and mb(x)  # noqa: E731
        both = hull(member_a, member_b, wit)
        subset = all(member_b(w) for w in wit if member_a(w))
        superset = all(member_a(w) for w in wit if member_b(w))
        mask, rest_mask = 0, 0
        for k, x in enumerate(points):
            if finite(x) and member_a(exact(x)):
                mask |= 1 << k
                if not member_b(exact(x)):
                    rest_mask |= 1 << k
        def runs_of(member) -> int:
            inside = [member(w) for w in sorted(wit)]
            return sum(1 for i, x in enumerate(inside) if x and (i == 0 or not inside[i - 1]))

        def mask_of(member) -> int:
            return sum(1 << k for k, x in enumerate(points) if finite(x) and member(exact(x)))

        runs = runs_of(lambda w: member_a(w) and not member_b(w))
        union = lambda w, ma=member_a, mb=member_b: ma(w) or mb(w)  # noqa: E731
        either = lambda w, ma=member_a, mb=member_b: ma(w) != mb(w)  # noqa: E731
        outside = lambda w, ma=member_a: not ma(w)  # noqa: E731
        rows.append("    {" + ", ".join([
            "{" + argument(a[0]) + "}", "{" + argument(a[1]) + "}",
            "{" + argument(b[0]) + "}", "{" + argument(b[1]) + "}",
            form(normal_form(member_a, wit, discrete)),
            form(normal_form(member_b, wit, discrete)),
            form(normal_form(meet, wit, discrete)),
            form(normal_form(both, wit, discrete)),
            "true" if subset else "false",
            "true" if subset and superset else "false",
            f"0x{mask:x}u",
            str(runs),
            f"0x{rest_mask:x}u",
            str(runs_of(union)),
            f"0x{mask_of(union):x}u",
            f"0x{mask_of(either):x}u",
            str(runs_of(outside)),
            f"0x{mask_of(outside):x}u",
        ]) + "},")
    point_rows = ["    " + literal(x) + "," for x in points]
    return rows, point_rows


def generate() -> str:
    real_rows, real_points = generate_family("real", DOUBLES, False, 220, 1)
    int_rows, int_points = generate_family("integer", INTS, True, 160, 2)
    header = """\
// Reference vectors of lever::sets::interval, generated by tools/references/sets.py from membership
// alone, an algorithm independent of the library's (charter §2.2). Do not edit: run the script to
// regenerate; the CI's References job checks that this file is what the script writes.
//
// A case: the arguments of two intervals A and B (kind 0 a value, 1 sets::open(value), 2 +infinity,
// 3 −infinity), then the normal forms of A, B, A ∩ B and hull(A, B) (empty, then each side: kind 0
// included, 1 excluded, 2 unbounded, and its value), A ⊆ B, A = B, the membership in A of the points
// of the family (bit k: point k), the number of pieces of A ∖ B and the membership in A ∖ B of the same
// points; the number of pieces of A ∪ B (in its normal form) and its membership; the membership in
// A Δ B; the number of pieces of the complement of A and its membership. Doubles as bit patterns;
// ints as values.
#pragma once

#include <cstdint>

namespace lever::test::sets_vectors {

template <class V>
struct argument { int kind; V value; };
template <class V>
struct normal { bool empty; int lower_kind; V lower; int upper_kind; V upper; };
template <class V>
struct interval_case {
    argument<V> a_lower, a_upper;
    argument<V> b_lower, b_upper;
    normal<V> a, b, meet, hull;
    bool subset, equal;
    std::uint64_t membership;
    int pieces;
    std::uint64_t rest;
    int union_pieces;
    std::uint64_t union_members, either_members;
    int outside_pieces;
    std::uint64_t outside_members;
};

"""
    sections = [
        "inline constexpr std::uint64_t real_points[] = {\n" + "\n".join(real_points) + "\n};",
        "inline constexpr interval_case<std::uint64_t> real_cases[] = {\n" + "\n".join(real_rows) + "\n};",
        "inline constexpr std::int32_t integer_points[] = {\n" + "\n".join(int_points) + "\n};",
        "inline constexpr interval_case<std::int32_t> integer_cases[] = {\n" + "\n".join(int_rows) + "\n};",
    ]
    return header + "\n\n".join(sections) + "\n\n} // namespace lever::test::sets_vectors\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed file instead of writing it")
    args = parser.parse_args(argv)
    text_ = generate()
    if args.check:
        committed = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if committed != text_:
            print(f"{OUTPUT.relative_to(ROOT)} differs from what tools/references/sets.py writes: "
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
