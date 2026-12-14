#!/usr/bin/env python3
# /// script
# requires-python = ">=3.11"
# dependencies = ["mpmath==1.4.1"]
# ///
"""The table of named constants and the reference vectors of lever::real, computed exactly with
Python's fractions.Fraction and with mpmath, independent implementations (charter §2.2, rank 1).

    uv run tools/references/real.py           write the two files below
    uv run tools/references/real.py --check   regenerate in memory and compare with the committed
                                              files (exit 1 if one differs); run by the CI's
                                              References job

`uv run` reads the requirements above (inline script metadata, PEP 723): mpmath, pinned. Files:

    include/lever/notions/numbers/detail/table.hpp                e, π, ln 2…: their correct rounding in
                                                          binary64 and binary32, and the side of it
                                                          on which the exact value lies
    tests/real/vectors.hpp                                reference vectors, as bit patterns

Vectors (bit patterns of the arguments and of the correct rounding, to nearest, ties to even):

- arithmetic: pairs of binary64 numbers x, y and the correct rounding in binary64 and binary32 of
  x + y, x − y, x · y, x / y, √|x| and (x + y)/3 − x·y/7, computed exactly (Fractions, an integer
  square root) and rounded by tools/references/fpa.py's exact rounding; the pairs include exact
  midpoints (ties), cancellations, overflow and subnormal results;
- functions: binary64 arguments and the correct rounding of exp, exp2, expm1, log, log2, log10,
  log1p, sin, cos, tan, atan, atan2 and pow, by tools/references/elementary.py's references (Ziv's
  decision at two precisions; exact values rounded exactly);
- expressions: whole graphs of two arguments, exp(x)·sin(y) + 1/3, log(x² + 1) − atan(y),
  √2·π·x/7, cos(x)·pow(|y|, 1/3) − e, rounded once (Ziv's decision on the whole expression);
- comparisons: the convergents p/q of each constant's continued fraction (|q| < 2^62) and whether
  the constant is less than p/q (decided at 400 bits: every convergent differs from the irrational
  constant by more than 2^−200).

Only exact or correctly rounded operations choose the cases (never Python's math or float `**`:
design/ci-incidents.md). Deterministic (charter R1): SplitMix64 of a fixed seed, a stream number and
a counter; the files are the same everywhere.
"""

from __future__ import annotations

import argparse
import math
import sys
from fractions import Fraction
from pathlib import Path

from mpmath import mp, mpf

import elementary as ef
import fpa

ROOT = Path(__file__).resolve().parents[2]
TABLES = ROOT / "include" / "lever" / "notions" / "numbers" / "detail" / "table.hpp"
VECTORS = ROOT / "tests" / "real" / "vectors.hpp"
SEED = 0x4C45_5645_525F_5245            # fixed: "LEVER_RE"
MASK = (1 << 64) - 1
GENERATOR = "tools/references/real.py"


class Stream:
    """Words indexed by (seed, stream number, counter): the n-th draw does not depend on the others."""

    def __init__(self, number: int) -> None:
        self.base = ef.splitmix64(SEED ^ (number << 48))
        self.counter = 0

    def word(self) -> int:
        self.counter += 1
        return ef.splitmix64((self.base + self.counter * 0xD1B5_4A32_D192_ED03) & MASK)

    def below(self, bound: int) -> int:
        return self.word() % bound

    def double(self, low: int, high: int, signed: bool = True) -> Fraction:
        """A binary64 number m · 2^e, |value| in [2^low, 2^high), exactly (a Fraction)."""
        e = low + self.below(high - low)
        m = (1 << 52) | (self.word() & ((1 << 52) - 1))
        v = Fraction(m) * Fraction(2) ** (e - 52)
        return -v if signed and self.word() & 1 else v


def bits64(x: Fraction) -> int:
    return fpa.round_exact(fpa.BINARY64, x, fpa.NEAREST)


def bits32(x: Fraction) -> int:
    return fpa.round_exact(fpa.BINARY32, x, fpa.NEAREST)


def as_float(x: Fraction) -> float:
    """A binary64 value (exact) as a Python float."""
    assert bits64(x) == fpa.round_exact(fpa.BINARY64, x, fpa.UP), "a binary64 number"
    return ef.BINARY64.value(bits64(x))


def square_root(f: fpa.Format, x: Fraction) -> int:
    """√x (x ≥ 0) rounded to nearest: fpa.py's exact square root of a pattern, generalized to x."""
    if x == 0:
        return 0
    k = f.precision + 4 - fpa.floor_log2(x) // 2
    scaled = x * Fraction(4) ** k
    integer = scaled.numerator // scaled.denominator
    r = math.isqrt(integer)                          # exact integer arithmetic
    tail = 0 if (scaled.denominator == 1 and r * r == integer) else 1
    return fpa.round_exact(f, Fraction(r) / Fraction(2) ** k, fpa.NEAREST, tail)


# ---- Constants --------------------------------------------------------------------------------------

CONSTANTS = [
    ("e", "e", lambda: mp.e),
    ("log2e", "log₂ e", lambda: 1 / mp.log(2)),
    ("log10e", "log₁₀ e", lambda: 1 / mp.log(10)),
    ("pi", "π", lambda: mp.pi),
    ("inv_pi", "1/π", lambda: 1 / mp.pi),
    ("inv_sqrtpi", "1/√π", lambda: 1 / mp.sqrt(mp.pi)),
    ("ln2", "ln 2", lambda: mp.log(2)),
    ("ln10", "ln 10", lambda: mp.log(10)),
    ("sqrt2", "√2", lambda: mp.sqrt(2)),
    ("sqrt3", "√3", lambda: mp.sqrt(3)),
    ("inv_sqrt3", "1/√3", lambda: 1 / mp.sqrt(3)),
    ("phi", "the golden ratio (1 + √5)/2", lambda: (1 + mp.sqrt(5)) / 2),
]


def precise(value) -> Fraction:
    """The constant at 400 bits, as an exact Fraction (within 2^−390 relatively)."""
    with mp.workprec(400):
        man, exp = ef.from_mpf(value())
    return Fraction(man) * Fraction(2) ** exp


def constant_tables() -> str:
    out = ["// The named constants (lever::numbers, <lever/numbers>), generated by\n"
           f"// {GENERATOR} with mpmath (charter §2.2): do not edit, run the script; the CI's References\n"
           "// job checks that this file is what it writes. Each entry: the exact value rounded to nearest\n"
           "// in binary64 and in binary32, and whether that rounding lies below the exact value (then the\n"
           "// tightest enclosure is [r, next_up(r)], otherwise [next_down(r), r]). The values are\n"
           "// irrational: never a floating-point number, never a midpoint.\n",
           "#pragma once\n\nnamespace lever::numbers::detail::table {\n\n",
           "struct entry {\n    double binary64;\n    bool binary64_below;\n    float binary32;\n"
           "    bool binary32_below;\n};\n\n"]
    for name, title, value in CONSTANTS:
        r64 = ef.correctly_rounded(ef.BINARY64, value, ())
        r32 = ef.correctly_rounded(ef.BINARY32, value, ())
        exact = precise(value)
        v64 = ef.BINARY64.value(r64)
        v32 = ef.BINARY32.value(r32)
        below64 = Fraction(v64) < exact
        below32 = Fraction(v32) < exact
        assert Fraction(v64) != exact and Fraction(v32) != exact
        out.append(f"// {title}\ninline constexpr entry {name}{{{ef.hexd(v64)}, {str(below64).lower()}, "
                   f"{ef.hexd(v32)}f, {str(below32).lower()}}};\n")
    out.append("\n} // namespace lever::numbers::detail::table\n")
    return "".join(out)


# ---- Arithmetic -------------------------------------------------------------------------------------

def arithmetic_pairs() -> list[tuple[Fraction, Fraction]]:
    s = Stream(1)
    pairs: list[tuple[Fraction, Fraction]] = []
    for i in range(240):
        kind = i % 8
        if kind < 3:                                 # moderate magnitudes
            pairs.append((s.double(-40, 40), s.double(-40, 40)))
        elif kind == 3:                              # nearby: cancellation in x − y
            x = s.double(-20, 20)
            y = x * (1 + Fraction(s.below(1 << 20) - (1 << 19), 1 << 50))
            pairs.append((x, Fraction(ef.BINARY64.value(bits64(y)))))
        elif kind == 4:                              # a tie: x + y exactly halfway (x = 2^k, y = ±2^(k−53))
            k = s.below(200) - 100
            x = Fraction(2) ** k * (1 + Fraction(s.below(1 << 52), 1 << 52))
            y = Fraction(2) ** (fpa.floor_log2(x) - 53) * (1 if s.word() & 1 else -1)
            pairs.append((x, y))
        elif kind == 5:                              # products and quotients near the overflow
            pairs.append((s.double(500, 1023), s.double(400, 1023)))
        elif kind == 6:                              # subnormal products
            pairs.append((s.double(-700, -500), s.double(-600, -500)))
        else:                                        # any binade
            pairs.append((s.double(-1074 + 53, 1023), s.double(-1074 + 53, 1023)))
    return pairs


def arithmetic_results(f: fpa.Format, x: Fraction, y: Fraction) -> list[int]:
    expression = (x + y) / 3 - x * y / 7
    return [fpa.round_exact(f, x + y, fpa.NEAREST), fpa.round_exact(f, x - y, fpa.NEAREST),
            fpa.round_exact(f, x * y, fpa.NEAREST), fpa.round_exact(f, x / y, fpa.NEAREST),
            square_root(f, abs(x)), fpa.round_exact(f, expression, fpa.NEAREST)]


# ---- Functions ----------------------------------------------------------------------------------------

UNARY_DOMAINS = {
    "exp": (-60, 9), "exp2": (-60, 10), "expm1": (-60, 6), "log": (-1000, 1000), "log2": (-1000, 1000),
    "log10": (-1000, 1000), "log1p": (-60, 60), "sin": (-30, 60), "cos": (-30, 60), "tan": (-30, 40),
    "atan": (-60, 60),
}
POSITIVE = ("log", "log2", "log10")

# The functions added later (#128), with their own draws: the exponent range of |x| (sinh … asinh),
# x = 1 + 2^e m (acosh), |x| < 1 (atanh, asin, acos).
LATER_UNARY = {"sinh": (-30, 9), "cosh": (-30, 9), "tanh": (-30, 5), "asinh": (-30, 60), "acosh": (-40, 30),
               "atanh": (-40, 0), "asin": (-40, 0), "acos": (-40, 0)}


def later_cases(name: str, number: int) -> list[tuple[int, int]]:
    s = Stream(number)
    low, high = LATER_UNARY[name]
    cases = []
    while len(cases) < 30:
        x = s.double(low, high, signed=name != "acosh")
        v = ef.BINARY64.value(bits64(1 + x)) if name == "acosh" else as_float(x)  # 1 + x rounded
        if name == "acosh" and v == 1:
            continue
        cases.append((ef.BINARY64.bits(v), ef.reference_unary(ef.BINARY64, name, v)))
    return cases


def function_cases(name: str, number: int) -> list[tuple[int, int]]:
    s = Stream(number)
    low, high = UNARY_DOMAINS[name]
    cases = []
    while len(cases) < 30:
        x = s.double(low, high, signed=name not in POSITIVE)
        if name == "log1p" and x <= -1:
            continue
        if name in ("exp", "exp2", "expm1") and abs(x) > 700:
            continue
        v = as_float(x)
        cases.append((ef.BINARY64.bits(v), ef.reference_unary(ef.BINARY64, name, v)))
    return cases


def binary_cases(name: str, number: int) -> list[tuple[int, int, int]]:
    s = Stream(number)
    cases = []
    while len(cases) < 30:
        if name == "atan2":
            a, b = as_float(s.double(-30, 30)), as_float(s.double(-30, 30))
            cases.append((ef.BINARY64.bits(a), ef.BINARY64.bits(b), ef.reference_atan2(ef.BINARY64, a, b)))
        else:
            a, b = as_float(s.double(-20, 20, signed=False)), as_float(s.double(-6, 5))
            if ef.pow_exact_value(a, b) is not None:
                continue                                 # an exact value: possibly a midpoint
            cases.append((ef.BINARY64.bits(a), ef.BINARY64.bits(b), ef.reference_pow(ef.BINARY64, a, b)))
    return cases


EXPRESSIONS = [
    ("exp(x) sin(y) + 1/3", lambda x, y: mp.exp(x) * mp.sin(y) + mpf(1) / 3, (-20, 5), (-20, 5)),
    ("log(x² + 1) − atan(y)", lambda x, y: mp.log(x * x + 1) - mp.atan(y), (-20, 20), (-20, 20)),
    ("√2 π x / 7", lambda x, y: mp.sqrt(2) * mp.pi * x / 7, (-300, 300), (0, 1)),
    ("cos(x) pow(|y|, 1/3) − e", lambda x, y: mp.cos(x) * mp.power(abs(y), mpf(1) / 3) - mp.e, (-10, 10),
     (-30, 30)),
]


def expression_cases(index: int) -> list[tuple[int, int, int]]:
    _, function, (xl, xh), (yl, yh) = EXPRESSIONS[index]
    s = Stream(100 + index)
    cases = []
    for _ in range(25):
        x, y = as_float(s.double(xl, xh)), as_float(s.double(yl, yh))
        cases.append((ef.BINARY64.bits(x), ef.BINARY64.bits(y), ef.correctly_rounded(ef.BINARY64, function, (x, y))))
    return cases


# ---- Comparisons ----------------------------------------------------------------------------------------

def convergents(x: Fraction, limit: int) -> list[Fraction]:
    out = []
    h0, h1, k0, k1 = 0, 1, 1, 0
    r = x
    while True:
        a = r.numerator // r.denominator
        h0, h1 = h1, a * h1 + h0
        k0, k1 = k1, a * k1 + k0
        if k1 >= limit or abs(h1) >= limit:
            return out
        out.append(Fraction(h1, k1))
        if r == a:
            return out
        r = 1 / (r - a)


def comparison_cases() -> list[tuple[int, int, int, bool]]:
    cases = []
    for index, (_, _, value) in enumerate(CONSTANTS):
        exact = precise(value)
        for c in convergents(exact, 1 << 62)[1:]:
            assert abs(exact - c) > Fraction(1, 1 << 200)
            cases.append((index, c.numerator, c.denominator, exact < c))
    return cases


# ---- Output ---------------------------------------------------------------------------------------------

def vectors() -> str:
    out = ["// Reference vectors of lever::real, generated by tools/references/real.py with Python's\n"
           "// Fraction and mpmath (charter §2.2, rank 1): do not edit, run the script; the CI's References\n"
           "// job checks that this file is what it writes. Bit patterns of the arguments and of the correct\n"
           "// rounding (to nearest, ties to even) of the exact value.\n",
           "#pragma once\n\n#include <cstdint>\n\nnamespace lever::test::real_vectors {\n\n",
           "// x, y, then x + y, x − y, x · y, x / y, √|x|, (x + y)/3 − x·y/7 in binary64 and in binary32.\n",
           "struct arithmetic_case {\n    std::uint64_t x, y;\n    std::uint64_t binary64[6];\n"
           "    std::uint32_t binary32[6];\n};\n\n",
           "struct unary_case { std::uint64_t x, result; };\n",
           "struct binary_case { std::uint64_t first, second, result; };\n\n",
           "// A named constant (its index in the order of <lever/numbers>), a convergent\n"
           "// p/q of its continued fraction, and whether the constant is less than p/q.\n",
           "struct comparison_case { int constant; std::int64_t p, q; bool less; };\n\n",
           "inline constexpr arithmetic_case arithmetic[] = {\n"]
    for x, y in arithmetic_pairs():
        r64 = ", ".join(f"0x{b:016x}u" for b in arithmetic_results(fpa.BINARY64, x, y))
        r32 = ", ".join(f"0x{b:08x}u" for b in arithmetic_results(fpa.BINARY32, x, y))
        out.append(f"    {{0x{bits64(x):016x}u, 0x{bits64(y):016x}u, {{{r64}}}, {{{r32}}}}},\n")
    out.append("};\n\n")
    number = 10
    for name in UNARY_DOMAINS:  # the functions of real, in the order of their streams
        out.append(f"inline constexpr unary_case {name}[] = {{\n")
        out += [f"    {{0x{x:016x}u, 0x{r:016x}u}},\n" for x, r in function_cases(name, number)]
        out.append("};\n\n")
        number += 1
    for name in ("atan2", "pow"):
        out.append(f"// {name}({'y, x' if name == 'atan2' else 'x, y'})\n")
        out.append(f"inline constexpr binary_case {name}[] = {{\n")
        out += [f"    {{0x{a:016x}u, 0x{b:016x}u, 0x{r:016x}u}},\n" for a, b, r in binary_cases(name, number)]
        out.append("};\n\n")
        number += 1
    for name in LATER_UNARY:  # added after the others: each function keeps its stream
        out.append(f"inline constexpr unary_case {name}[] = {{\n")
        out += [f"    {{0x{x:016x}u, 0x{r:016x}u}},\n" for x, r in later_cases(name, number)]
        out.append("};\n\n")
        number += 1
    for index, (title, _, _, _) in enumerate(EXPRESSIONS):
        out.append(f"// {title}\ninline constexpr binary_case expression{index}[] = {{\n")
        out += [f"    {{0x{a:016x}u, 0x{b:016x}u, 0x{r:016x}u}},\n" for a, b, r in expression_cases(index)]
        out.append("};\n\n")
    out.append("inline constexpr comparison_case comparisons[] = {\n")
    out += [f"    {{{i}, {p}, {q}, {str(less).lower()}}},\n" for i, p, q, less in comparison_cases()]
    out.append("};\n\n} // namespace lever::test::real_vectors\n")
    return "".join(out)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed files instead of writing them")
    args = parser.parse_args(argv)
    status = 0
    for path, make in ((TABLES, constant_tables), (VECTORS, vectors)):
        text = make()
        name = path.relative_to(ROOT)
        if args.check:
            committed = path.read_text(encoding="utf-8") if path.exists() else ""
            if committed != text:
                print(f"{name} differs from what {GENERATOR} writes: run the script and commit the result.")
                status = 1
            else:
                print(f"{name} is up to date ({len(text):,} bytes).")
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(text, encoding="utf-8")
            print(f"Wrote {name} ({len(text):,} bytes).")
    return status


if __name__ == "__main__":
    sys.exit(main())
