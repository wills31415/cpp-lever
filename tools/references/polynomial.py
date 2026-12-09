#!/usr/bin/env python3
# /// script
# requires-python = ">=3.11"
# dependencies = ["sympy==1.14.0"]
# ///
"""Reference vectors of lever::polynomial, computed with SymPy's polynomials (Poly over ZZ, QQ and
GF(p)), an independent implementation (charter §2.2).

    uv run tools/references/polynomial.py           write tests/polynomial/vectors.hpp
    uv run tools/references/polynomial.py --check   regenerate in memory and compare with the committed
                                                    file (exit 1 if it differs); run by the CI's
                                                    References job

Over ZZ: sums, differences, products, derivatives, values at integers, powers (coefficients of up to
three words). Over QQ: Euclidean division, monic gcd, composition. Over GF(p), p = 2, 5 and 2^61 − 1:
products, division, gcd, derivatives (the characteristic shows: (X^p)' = 0). A polynomial is written
as its coefficients by increasing degree, separated by spaces ("" for zero). Deterministic (charter
R1): SplitMix64 of a fixed seed, a stream number and a counter; the file is the same everywhere.
"""

from __future__ import annotations

import argparse
import sys
from fractions import Fraction
from pathlib import Path

from sympy import GF, QQ, ZZ, Poly, Rational, symbols

sys.path.insert(0, str(Path(__file__).resolve().parent))
from integer import Stream  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "tests" / "polynomial" / "vectors.hpp"
X = symbols("X")
PRIMES = [2, 5, (1 << 61) - 1]


def coefficients(p: Poly) -> list:
    """By increasing degree, without trailing zeros."""
    if p.is_zero:
        return []
    return list(reversed(p.all_coeffs()))


def show(values: list) -> str:
    def one(c) -> str:
        f = Fraction(int(Rational(c).p), int(Rational(c).q))
        return str(f.numerator) if f.denominator == 1 else f"{f.numerator}/{f.denominator}"
    return '"' + " ".join(one(c) for c in values) + '"'


def show_modular(values: list, p: int) -> str:
    return '"' + " ".join(str(int(c) % p) for c in values) + '"'


def poly(values: list, domain) -> Poly:
    return Poly(list(reversed(values)) or [0], X, domain=domain)


def integer_coefficient(s: Stream) -> int:
    shape = s.below(6)
    if shape == 0:
        return 0
    if shape == 1:
        return s.pick([1, -1, 2, -2])
    if shape == 2:
        return (s.word() << 64 | s.word()) * s.pick([1, -1])
    return int(s.below(201)) - 100


def random_integers(s: Stream, degree: int) -> list[int]:
    values = [integer_coefficient(s) for _ in range(degree + 1)]
    if degree >= 0 and values[-1] == 0:
        values[-1] = 1 + s.below(9)
    return values


def random_rationals(s: Stream, degree: int) -> list[Fraction]:
    values = [Fraction(int(s.below(41)) - 20, 1 + s.below(12)) for _ in range(degree + 1)]
    if degree >= 0 and values[-1] == 0:
        values[-1] = Fraction(1 + s.below(9), 1 + s.below(5))
    return values


def integer_rows() -> list[tuple[str, ...]]:
    s = Stream(11)
    shapes = [(-1, -1), (-1, 2), (0, 0), (0, 3), (1, 1), (2, 1), (3, 3), (5, 2), (8, 8), (12, 4)]
    while len(shapes) < 40:
        shapes.append((s.below(10) - 1, s.below(10) - 1))
    rows = []
    for da, db in shapes:
        a, b = random_integers(s, da), random_integers(s, db)
        pa, pb = poly(a, ZZ), poly(b, ZZ)
        x = int(s.below(21)) - 10
        k = s.below(5)
        rows.append((show(a), show(b), show(coefficients(pa + pb)), show(coefficients(pa - pb)),
                     show(coefficients(pa * pb)), show(coefficients(pa.diff(X))), str(x), f'"{pa.eval(x)}"',
                     str(k), show(coefficients(pa ** k))))
    return rows


def rational_rows() -> list[tuple[str, ...]]:
    s = Stream(12)
    rows = []
    for i in range(40):
        da, db = s.below(9), s.below(6)
        a, b = random_rationals(s, da), random_rationals(s, db)
        if i % 3 == 0:                              # a common factor, for a gcd of positive degree
            c = random_rationals(s, 1 + s.below(3))
            pa = poly(a, QQ) * poly(c, QQ)
            pb = poly(b, QQ) * poly(c, QQ)
        else:
            pa, pb = poly(a, QQ), poly(b, QQ)
        q, r = pa.div(pb)
        g = pa.gcd(pb)
        g = g.monic() if not g.is_zero else g
        inner = poly(random_rationals(s, s.below(3)), QQ)
        rows.append((show(coefficients(pa)), show(coefficients(pb)), show(coefficients(q)), show(coefficients(r)),
                     show(coefficients(g)), show(coefficients(pa.compose(inner))), show(coefficients(inner))))
    return rows


def finite_rows() -> list[tuple[str, ...]]:
    s = Stream(13)
    rows = []
    for p in PRIMES:
        domain = GF(p)
        for i in range(16):
            da, db = s.below(10), s.below(6)
            a = [s.word() % p for _ in range(da + 1)]
            b = [s.word() % p for _ in range(db + 1)]
            a[-1] = a[-1] or 1
            b[-1] = b[-1] or 1
            if i == 0:
                a = [0] * p + [1] if p < 10 else a     # X^p: its derivative is zero
            pa, pb = poly(a, domain), poly(b, domain)
            if i % 4 == 1:
                c = poly([1 + s.below(p - 1) if p > 2 else 1, 1], domain)
                pa, pb = pa * c, pb * c
            q, r = pa.div(pb)
            g = pa.gcd(pb)
            g = g.monic() if not g.is_zero else g
            rows.append((f"{p}u", show_modular(coefficients(pa), p), show_modular(coefficients(pb), p),
                         show_modular(coefficients(pa * pb), p), show_modular(coefficients(q), p),
                         show_modular(coefficients(r), p), show_modular(coefficients(g), p),
                         show_modular(coefficients(pa.diff(X)), p)))
    return rows


def array(name: str, kind: str, rows: list[tuple]) -> str:
    lines = [f"inline constexpr {kind} {name}[] = {{"]
    lines += ["    {" + ", ".join(row) + "}," for row in rows]
    lines.append("};")
    return "\n".join(lines)


def generate() -> str:
    sections = [
        array("integer_cases", "over_integers", integer_rows()),
        array("rational_cases", "over_rationals", rational_rows()),
        array("finite_cases", "over_finite_field", finite_rows()),
    ]
    header = """\
// Reference vectors of lever::polynomial, generated by tools/references/polynomial.py from SymPy's
// polynomials over ZZ, QQ and GF(p), an independent implementation (charter §2.2). Do not edit: run the
// script to regenerate; the CI's References job checks that this file is what the script writes.
// A polynomial is its coefficients by increasing degree, in decimal, separated by spaces ("" for 0).
#pragma once

#include <cstdint>
#include <string_view>

namespace lever::test::polynomial_vectors {

// a + b, a − b, a · b, a′, a(x), a^k.
struct over_integers { std::string_view a, b, sum, difference, product, derivative; int x; std::string_view value; unsigned k; std::string_view power; };
// a = q · b + r, the monic gcd of a and b, a(c) (composition).
struct over_rationals { std::string_view a, b, quotient, remainder, gcd, composition, c; };
// Over 𝔽ₚ: a · b, a = q · b + r, the monic gcd, a′.
struct over_finite_field { std::uint64_t p; std::string_view a, b, product, quotient, remainder, gcd, derivative; };

"""
    return header + "\n\n".join(sections) + "\n\n} // namespace lever::test::polynomial_vectors\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed file instead of writing it")
    args = parser.parse_args(argv)
    text_ = generate()
    if args.check:
        committed = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if committed != text_:
            print(f"{OUTPUT.relative_to(ROOT)} differs from what tools/references/polynomial.py writes: "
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
