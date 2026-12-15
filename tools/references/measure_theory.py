#!/usr/bin/env python3
"""Reference vectors of lever::measure_theory, computed with Python's fractions.Fraction and int, an
independent exact implementation (charter §2.2, rank 1).

    measure_theory.py           write tests/measure_theory/vectors.hpp
    measure_theory.py --check   regenerate in memory and compare with the committed file (exit 1 if
                                they differ); run by the CI's References job

The masses of measures built by the library are computed here by other formulas than the library's:
the image measure by an affine bijection f(x) = a·x + b through the change of variables
f#λ(A) = λ(A)/|a| and f#(λ restricted to B)(A) = λ(A ∩ f(B))/|a| (the library takes the preimage
f⁻¹(A) and measures it), a Dirac mass by the membership of its point, the counting measure by
counting the integers above the lower side and below the upper side (ℤ, without the limits of int).

Families (intervals of the line with each side included, excluded or infinite; the empty set
included):

- rational bounds: λ; 2·λ restricted to [−1, 3] + ½·δ_{1/3}; f#λ for f(x) = −3x + 1/2;
  f#(λ restricted to [0, 1[ + δ_{−2});
- integer bounds (lever::integer, up to ±2^100): the counting measure c; c restricted to [0, 10]
  + 3·δ_7;
- int bounds (up to the limits of int, counted in lever::integer): the counting measure.

And the measures of the union of two intervals, by inclusion and exclusion — μ(A ∪ B) = μ(A) + μ(B) −
μ(A ∩ B), the library summing the μ of the pieces of the union instead —, for λ and for
2·λ restricted to [−1, 3] + ½·δ_{1/3}.

And the convolution μ ∗ ν of two finite measures on ℤ (integer bounds), by its atoms: each pair of an
atom of μ and an atom of ν gives the mass μ({i}) ν({j}) at i + j (the library sums μ({i}) ν(A − i)
over i instead), for μ = c restricted to [0, 3] + 2·δ_1 + δ_{−5} and ν = δ_{−2} + 3·(c restricted to
[5, 9]).

And the product measures, on rectangles [a₁, b₁] × [a₂, b₂] with small integer bounds: c ⊗ c by counting
the points (x, y) of ℤ² in the rectangle, one by one (the library multiplies the two counts); λ ⊗ λ, the
area; λ ⊗ δ₁, the length of the first side when 1 is in the second, 0 otherwise.

Deterministic (charter R1): every choice comes from SplitMix64 of a fixed seed, a stream and a
counter. Standard library only.
"""

from __future__ import annotations

import argparse
import sys
from fractions import Fraction
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "tests" / "measure_theory" / "vectors.hpp"
SEED = 0x4C45_5645_525F_4D54            # fixed: "LEVER_MT"
MASK = (1 << 64) - 1
INT_MIN, INT_MAX = -(1 << 31), (1 << 31) - 1
INFINITE = None                          # an infinite mass

# Kinds of a bound argument, as the C++ test builds it: a value, sets::open(value), ±infinity.
VALUE, OPEN, PLUS_INFINITY, MINUS_INFINITY = 0, 1, 2, 3

RATIONALS = [Fraction(n, d) for n, d in ((-3, 1), (-1, 1), (-1, 2), (0, 1), (1, 3), (1, 2), (1, 1), (2, 1),
                                         (7, 3), (4, 1), (13, 2), (-5, 2), (10**30 + 1, 7))]
INTEGERS = [-(1 << 100), -7, -1, 0, 1, 3, 7, 10, 11, 1 << 64, (1 << 100) + 1]
INTS = [INT_MIN, INT_MIN + 1, -4, 0, 2, 7, INT_MAX - 1, INT_MAX]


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


class Interval:
    """{x : lower ≤ x ≤ upper} on the real line: each side (value, excluded) or None (infinite)."""

    def __init__(self, lower, upper, empty: bool = False) -> None:
        self.lower, self.upper = lower, upper
        self.empty = empty or self._reversed()

    def _reversed(self) -> bool:
        if self.lower is None or self.upper is None:
            return False
        (a, a_open), (b, b_open) = self.lower, self.upper
        return a > b or (a == b and (a_open or b_open))

    def contains(self, x) -> bool:
        if self.empty:
            return False
        above = self.lower is None or (self.lower[0] < x if self.lower[1] else self.lower[0] <= x)
        below = self.upper is None or (x < self.upper[0] if self.upper[1] else x <= self.upper[0])
        return above and below

    def meet(self, other: "Interval") -> "Interval":
        if self.empty or other.empty:
            return Interval(None, None, True)

        def later(p, q, is_lower):          # the side that admits fewer points
            if p is None:
                return q
            if q is None:
                return p
            if p[0] != q[0]:
                return max(p, q) if is_lower else min(p, q)
            return (p[0], p[1] or q[1])
        return Interval(later(self.lower, other.lower, True), later(self.upper, other.upper, False))

    def length(self):
        if self.empty:
            return Fraction(0)
        if self.lower is None or self.upper is None:
            return INFINITE
        return self.upper[0] - self.lower[0]

    def count(self):
        """The number of integers in the set (ℤ: no limit of a machine type)."""
        if self.empty:
            return 0
        if self.lower is None or self.upper is None:
            return INFINITE
        first = self.lower[0] + 1 if self.lower[1] else self.lower[0]
        last = self.upper[0] - 1 if self.upper[1] else self.upper[0]
        return max(0, last - first + 1)


def interval_of(lower: tuple, upper: tuple) -> Interval:
    """The constructor's semantics: +∞ as a lower side or −∞ as an upper side give the empty set."""
    empty = lower[0] == PLUS_INFINITY or upper[0] == MINUS_INFINITY

    def side(arg):
        kind, value = arg
        return None if kind in (PLUS_INFINITY, MINUS_INFINITY) else (Fraction(value), kind == OPEN)
    return Interval(side(lower), side(upper), empty)


def affine_image(a: Fraction, b: Fraction, s: Interval) -> Interval:
    def f(side):
        return None if side is None else (a * side[0] + b, side[1])
    return Interval(f(s.lower), f(s.upper), s.empty) if a > 0 else Interval(f(s.upper), f(s.lower), s.empty)


def add(*masses):
    return INFINITE if any(m is INFINITE for m in masses) else sum(masses, Fraction(0))


def scale(c: Fraction, m):
    if c == 0:
        return Fraction(0)
    return INFINITE if m is INFINITE else c * m


def spec(s: Stream, pool: list) -> tuple:
    def argument(is_lower: bool) -> tuple:
        r = s.word() % 16
        if r == 0:
            return (MINUS_INFINITY if is_lower else PLUS_INFINITY, 0)
        if r == 1:
            return (PLUS_INFINITY if is_lower else MINUS_INFINITY, 0)  # the empty set
        return (OPEN if r < 7 else VALUE, s.pick(pool))
    return (argument(True), argument(False))


def text(x) -> str:
    x = Fraction(x)
    return f'"{x.numerator}"' if x.denominator == 1 else f'"{x.numerator}/{x.denominator}"'


def mass_text(m) -> str:
    return '"inf"' if m is INFINITE else text(m)


def argument_text(arg: tuple, quoted: bool) -> str:
    kind, value = arg
    value = value if kind in (VALUE, OPEN) else 0
    return f"{kind}, " + (text(value) if quoted else ("INT32_MIN" if value == INT_MIN else str(value)))


def rational_rows(count: int) -> list[str]:
    s = Stream(1)
    restricted = interval_of((VALUE, -1), (VALUE, 3))
    a, b = Fraction(-3), Fraction(1, 2)
    image_unit = affine_image(a, b, interval_of((VALUE, 0), (OPEN, 1)))
    rows = []
    for _ in range(count):
        lower, upper = spec(s, RATIONALS)
        x = interval_of(lower, upper)
        masses = [
            x.length(),
            add(scale(Fraction(2), x.meet(restricted).length()), Fraction(1, 2) if x.contains(Fraction(1, 3)) else Fraction(0)),
            scale(1 / abs(a), x.length()),
            add(scale(1 / abs(a), x.meet(image_unit).length()), Fraction(1) if x.contains(a * -2 + b) else Fraction(0)),
        ]
        rows.append("    {{" + argument_text(lower, True) + "}, {" + argument_text(upper, True) + "}, {" +
                    ", ".join(mass_text(m) for m in masses) + "}},")
    return rows


def integer_rows(count: int) -> list[str]:
    s = Stream(2)
    ten = interval_of((VALUE, 0), (VALUE, 10))
    rows = []
    for _ in range(count):
        lower, upper = spec(s, INTEGERS)
        x = interval_of(lower, upper)
        masses = [x.count(), add(x.meet(ten).count(), 3 if x.contains(7) else 0)]
        rows.append("    {{" + argument_text(lower, True) + "}, {" + argument_text(upper, True) + "}, {" +
                    ", ".join(mass_text(m) for m in masses) + "}},")
    return rows


def int_rows(count: int) -> list[str]:
    s = Stream(3)
    rows = []
    for _ in range(count):
        lower, upper = spec(s, INTS)
        rows.append("    {{" + argument_text(lower, False) + "}, {" + argument_text(upper, False) + "}, " +
                    mass_text(interval_of(lower, upper).count()) + "},")
    return rows


def union_mass(m_a, m_b, m_meet):
    """μ(A) + μ(B) − μ(A ∩ B), infinite when μ(A) or μ(B) is."""
    return INFINITE if m_a is INFINITE or m_b is INFINITE else m_a + m_b - m_meet


def union_rows(count: int) -> list[str]:
    s = Stream(5)
    restricted = interval_of((VALUE, -1), (VALUE, 3))
    point = Fraction(1, 3)

    def mixture(x: Interval):
        return add(scale(Fraction(2), x.meet(restricted).length()), Fraction(1, 2) if x.contains(point) else Fraction(0))
    rows = []
    for _ in range(count):
        a_lower, a_upper = spec(s, RATIONALS)
        b_lower, b_upper = spec(s, RATIONALS)
        a, b = interval_of(a_lower, a_upper), interval_of(b_lower, b_upper)
        meet = a.meet(b)
        length = union_mass(a.length(), b.length(), meet.length())
        restricted_union = union_mass(a.meet(restricted).length(), b.meet(restricted).length(), meet.meet(restricted).length())
        mixed = add(scale(Fraction(2), restricted_union), Fraction(1, 2) if (a.contains(point) or b.contains(point)) else Fraction(0))
        rows.append("    {{" + argument_text(a_lower, True) + "}, {" + argument_text(a_upper, True) + "}, {" +
                    argument_text(b_lower, True) + "}, {" + argument_text(b_upper, True) + "}, {" +
                    mass_text(length) + ", " + mass_text(mixed) + "}},")
    return rows


CONVOLVED_FIRST = {-5: 1, 0: 1, 1: 1 + 2, 2: 1, 3: 1}
CONVOLVED_SECOND = {-2: 1, 5: 3, 6: 3, 7: 3, 8: 3, 9: 3}


def convolution_rows(count: int) -> list[str]:
    atoms: dict[int, int] = {}
    for i, a in CONVOLVED_FIRST.items():
        for j, b in CONVOLVED_SECOND.items():
            atoms[i + j] = atoms.get(i + j, 0) + a * b
    s = Stream(6)
    pool = list(range(-12, 16))
    rows = []
    for _ in range(count):
        lower, upper = spec(s, pool)
        x = interval_of(lower, upper)
        mass = sum((m for k, m in atoms.items() if x.contains(Fraction(k))), 0)
        rows.append("    {{" + argument_text(lower, True) + "}, {" + argument_text(upper, True) + "}, " + text(mass) + "},")
    return rows


def rectangle_rows(count: int) -> list[str]:
    s = Stream(4)
    rows = []
    for _ in range(count):
        a1, b1, a2, b2 = (s.word() % 13 - 6 for _ in range(4))
        points = sum(1 for x in range(-8, 9) for y in range(-8, 9) if a1 <= x <= b1 and a2 <= y <= b2)
        area = Fraction(max(b1 - a1, 0) * max(b2 - a2, 0)) if a1 <= b1 and a2 <= b2 else Fraction(0)
        dirac = Fraction(b1 - a1) if a1 <= b1 and a2 <= 1 <= b2 else Fraction(0)
        rows.append(f'    {{{a1}, {b1}, {a2}, {b2}, {{"{points}", {text(area)}, {text(dirac)}}}}},')
    return rows


def generate() -> str:
    header = """\
// Reference vectors of lever::measure_theory, generated by tools/references/measure_theory.py from
// Python's Fraction and int, an independent exact implementation (charter §2.2). Do not edit: run the
// script to regenerate; the CI's References job checks that this file is what the script writes.
//
// A case: the arguments of an interval (kind 0 a value, 1 sets::open(value), 2 +infinity,
// 3 −infinity) and the masses of the family's measures on it, as "p/q", "n" or "inf".
// Rational bounds: λ; 2·λ|[−1, 3] + ½·δ_{1/3}; f#λ, f(x) = −3x + 1/2; f#(λ|[0, 1[ + δ_{−2}).
// Integer bounds: c, the counting measure; c|[0, 10] + 3·δ_7. Int bounds: c.
// A rectangle [a₁, b₁] × [a₂, b₂] (empty when a bound is above the other) and the masses of c ⊗ c (the
// points of ℤ² in it, counted one by one), λ ⊗ λ and λ ⊗ δ₁. Two intervals A, B and the masses of
// A ∪ B, by inclusion and exclusion, for λ and for 2·λ|[−1, 3] + ½·δ_{1/3}. An interval of integers
// and the mass of (c|[0, 3] + 2·δ_1 + δ_{−5}) ∗ (δ_{−2} + 3·c|[5, 9]) on it, from the pairs of atoms.
#pragma once

#include <cstdint>
#include <string_view>

namespace lever::test::measure_vectors {

struct text_argument { int kind; std::string_view value; };
struct int_argument { int kind; std::int32_t value; };
struct rational_case { text_argument lower, upper; std::string_view mass[4]; };
struct integer_case { text_argument lower, upper; std::string_view mass[2]; };
struct int_case { int_argument lower, upper; std::string_view mass; };
struct rectangle_case { std::int32_t a1, b1, a2, b2; std::string_view mass[3]; };
struct union_case { text_argument a_lower, a_upper, b_lower, b_upper; std::string_view mass[2]; };
struct convolution_case { text_argument lower, upper; std::string_view mass; };

"""
    sections = [
        "inline constexpr rational_case rational_cases[] = {\n" + "\n".join(rational_rows(240)) + "\n};",
        "inline constexpr integer_case integer_cases[] = {\n" + "\n".join(integer_rows(160)) + "\n};",
        "inline constexpr int_case int_cases[] = {\n" + "\n".join(int_rows(120)) + "\n};",
        "inline constexpr rectangle_case rectangle_cases[] = {\n" + "\n".join(rectangle_rows(150)) + "\n};",
        "inline constexpr union_case union_cases[] = {\n" + "\n".join(union_rows(200)) + "\n};",
        "inline constexpr convolution_case convolution_cases[] = {\n" + "\n".join(convolution_rows(200)) + "\n};",
    ]
    return header + "\n\n".join(sections) + "\n\n} // namespace lever::test::measure_vectors\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed file instead of writing it")
    args = parser.parse_args(argv)
    text_ = generate()
    if args.check:
        committed = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if committed != text_:
            print(f"{OUTPUT.relative_to(ROOT)} differs from what tools/references/measure_theory.py writes: "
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
