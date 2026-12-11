#!/usr/bin/env python3
# /// script
# requires-python = ">=3.11"
# dependencies = ["mpmath==1.4.1"]
# ///
"""Reference vectors of the elementary functions on lever::complex<double> (abs, exp, log, sqrt; sin,
cos, tan, asin, acos, atan and their hyperbolic counterparts), computed with mpmath at 200 bits more
than the parts need, an independent arbitrary-precision implementation (charter §2.2).

    uv run tools/references/complex_functions.py           write tests/complex/function_vectors.hpp
    uv run tools/references/complex_functions.py --check   regenerate in memory and compare with the
                                                           committed file (exit 1 if it differs); run by
                                                           the CI's References job

Each exact value is written as a double-double (hi, lo): hi the value rounded to binary64, lo the rest
rounded, so that a test measures the error of a result in units in the last place of the exact value.
Points: the axes and the diagonals, |z| near 1 (the cancellation of log), large and tiny parts
(scaling), parts near the overflow of e^a, and draws over the exponent range; finite points only (the
special cases are written in the tests). The trigonometric and hyperbolic functions and their inverses
have points of their own: near ±1 and ±i (the ends of the cuts), on the axes with signed zeros (a zero
part stands for the limit from its side, evaluated at ±2^−3000), near the overflow of sinh and cosh,
large and tiny parts. The integer powers z^n are exact (Python's fractions), each part rounded to
nearest, ties to even (the float of a Fraction): Gaussian integers, midpoints, the unit circle with large
n, the overflow and the subnormals. Deterministic (charter R1): SplitMix64 of a fixed seed.
"""

from __future__ import annotations

import argparse
import math
from fractions import Fraction
import struct
import sys
from pathlib import Path

import mpmath
from mpmath import mp, mpf, mpc

sys.path.insert(0, str(Path(__file__).resolve().parent))
from integer import Stream  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "tests" / "complex" / "function_vectors.hpp"
mp.prec = 200


def bits(x: float) -> str:
    return f"0x{struct.unpack('<Q', struct.pack('<d', x))[0]:016x}u"


def to_double(x: mpf) -> float:
    """Correctly rounded (mpmath's conversion of a 200-bit value); ±inf beyond the range."""
    with mpmath.workprec(200):
        if mpmath.isinf(x):
            return math.inf if x > 0 else -math.inf
        return float(x)


def split(x: mpf) -> tuple[float, float]:
    hi = to_double(x)
    if math.isinf(hi) or hi == 0:
        return hi, 0.0
    return hi, to_double(x - mpf(hi))


def points() -> list[tuple[float, float]]:
    s = Stream(41)
    result = [(1.0, 0.0), (0.0, 1.0), (-1.0, 0.5), (1.0, 1.0), (-2.0, -3.0), (3.0, 4.0), (0.5, -0.25),
              (1.0, 1e-8), (0.6, 0.8), (0.6, 0.8000000000000002), (1e300, 1e300), (1e-300, 2e-300),
              (5e-324, 1e-320), (700.0, 1.0), (709.5, 2.0), (710.0, 0.5), (-745.0, 1.0), (1e10, -1e-10),
              (-1e-20, 1.0), (2.0, 1e-320)]
    while len(result) < 400:
        shape = s.below(5)
        if shape == 0:                               # |z| near 1
            angle = s.below(1 << 30) / (1 << 30) * 6.283
            r = 1 + (s.below(1 << 20) - (1 << 19)) * 2.0 ** -(20 + s.below(30))
            # cos and sin by mpmath, correctly rounded: math.cos is the platform's libm, whose last bits
            # differ between systems (the file must be the same everywhere).
            result.append((r * to_double(mpmath.cos(angle)), r * to_double(mpmath.sin(angle))))
        elif shape == 1:                             # anywhere in the exponent range
            result.append((math.ldexp(1 + s.below(1 << 52) / 2**52, s.below(2000) - 1000) * s.pick([1, -1]),
                           math.ldexp(1 + s.below(1 << 52) / 2**52, s.below(2000) - 1000) * s.pick([1, -1])))
        elif shape == 2:                             # exp near its overflow and underflow
            result.append((s.pick([700.0, 708.0, 709.7, 710.3, -700.0, -740.0]) + s.below(1000) / 1000,
                           (s.below(1 << 20) - (1 << 19)) / 1e4))
        else:                                        # moderate values
            result.append(((s.below(1 << 30) - (1 << 29)) / (1 << 24), (s.below(1 << 30) - (1 << 29)) / (1 << 24)))
    return result


def row(a: float, b: float) -> str:
    z = mpc(a, b)
    cells = [bits(a), bits(b)]
    for value in (abs(z),):
        cells += [bits(x) for x in split(value)]
    e = mpmath.exp(z)
    for value in (e.real, e.imag):
        cells += [bits(x) for x in split(value)]
    lg = mpmath.log(z)
    cells += [bits(x) for x in split(lg.real)]
    r = mpmath.sqrt(z)
    for value in (r.real, r.imag):
        cells += [bits(x) for x in split(value)]
    return "    {" + ", ".join(cells) + "},"


TRIGONOMETRIC = ("sin", "cos", "tan", "asin", "acos", "atan", "sinh", "cosh", "tanh", "asinh", "acosh", "atanh")
TINY = mpf(2) ** -3000


def trigonometric_points() -> list[tuple[float, float]]:
    s = Stream(43)
    # ±1 ± 0i, the poles of atanh (Annex G: ±∞ ± 0i), are checked by the tests themselves.
    result = [(0.5, 0.25), (2.0, 0.0), (2.0, -0.0), (-2.0, 0.0), (-2.0, -0.0), (0.0, 2.0), (-0.0, 2.0), (0.0, -2.0),
              (-0.0, -2.0), (0.0, 1e-300), (1e-300, -0.0), (0.5, -0.0), (-0.0, 0.5),
              (1e300, 1e300), (-1e300, 2.0), (3.0, -1e-200), (710.0, 1.0), (-710.4, 0.5), (0.5, 710.4), (1.0, 1.0)]
    while len(result) < 400:
        shape = s.below(7)
        sign = lambda: s.pick([1.0, -1.0])
        def magnitude(low: int, high: int) -> float:
            return math.ldexp(1 + s.below(1 << 52) / 2**52, low + s.below(high - low))
        if shape == 0:                               # moderate values
            result.append(((s.below(1 << 30) - (1 << 29)) / (1 << 26), (s.below(1 << 30) - (1 << 29)) / (1 << 26)))
        elif shape == 1:                             # near ±1 (the ends of the cuts of asin, acos, atanh)
            result.append((sign() * (1 + sign() * magnitude(-45, -2)), sign() * magnitude(-60, -2)))
        elif shape == 2:                             # near ±i (atan, asinh)
            result.append((sign() * magnitude(-60, -2), sign() * (1 + sign() * magnitude(-45, -2))))
        elif shape == 3:                             # the axes, signed zeros
            zero = s.pick([0.0, -0.0])
            value = sign() * magnitude(-30, 6)
            result.append((value, zero) if s.below(2) else (zero, value))
        elif shape == 4:                             # anywhere in the exponent range
            result.append((sign() * magnitude(-1000, 1000), sign() * magnitude(-1000, 1000)))
        elif shape == 5:                             # sinh, cosh near their overflow (sin, cos likewise)
            near = sign() * (700 + s.below(11000) / 1000)
            other = (s.below(1 << 20) - (1 << 19)) / 1e5
            result.append((near, other) if s.below(2) else (other, near))
        else:                                        # small parts
            result.append((sign() * magnitude(-60, -3), sign() * magnitude(-60, -3)))
    return result


def limit(x: float) -> mpf:
    """A signed zero as the limit from its side."""
    if x == 0:
        return TINY if math.copysign(1.0, x) > 0 else -TINY
    return mpf(x)


def trigonometric_row(a: float, b: float) -> str:
    small = min([abs(x) for x in (a, b) if x != 0] or [1.0])
    extra = 3100 + 2 * max(0, -math.frexp(small)[1])   # the parts' own scale, and the tiny of the zeros
    big = max(abs(a), abs(b))
    cells = [bits(a), bits(b)]
    with mpmath.workprec(200 + extra + (2 * math.frexp(big)[1] if big > 2**60 else 0)):
        z = mpc(limit(a), limit(b))
        for name in TRIGONOMETRIC:
            if name in ("sin", "cos", "tan") and abs(b) > 720 or name in ("sinh", "cosh", "tanh") and abs(a) > 720:
                v = mpc(mpmath.nan, mpmath.nan)       # beyond the range: not measured
            elif name in ("sin", "cos", "sinh", "cosh") and big > 720:
                v = mpc(mpmath.nan, mpmath.nan)
            else:
                v = getattr(mpmath, name)(z)
            for part in (v.real, v.imag):
                hi, lo = split(part) if not mpmath.isnan(part) else (math.nan, 0.0)
                cells += [f"{{{bits(hi)}, {bits(lo)}}}"]
    return "    {" + ", ".join(cells[:2]) + ", {" + ", ".join(cells[2:]) + "}},"


def exact_power(a: float, b: float, n: int) -> tuple[float, float]:
    """The parts of z^n, exact then rounded to nearest (±inf beyond the range)."""
    xr, xi, br, bi = Fraction(1), Fraction(0), Fraction(a), Fraction(b)
    m = abs(n)
    while m:
        if m & 1:
            xr, xi = xr * br - xi * bi, xr * bi + xi * br
        m >>= 1
        if m:
            br, bi = br * br - bi * bi, 2 * br * bi
    if n < 0:
        d = xr * xr + xi * xi
        xr, xi = xr / d, -xi / d

    def rounded(v: Fraction) -> float:
        try:
            return float(v)
        except OverflowError:
            return math.inf if v > 0 else -math.inf
    return rounded(xr), rounded(xi)


def power_points() -> list[tuple[float, float, int]]:
    s = Stream(47)
    result = [(2.0, 3.0, 2), (0.0, 1.0, 2), (1.0, 1.0, 4), (2.0, 3.0, -3), (0.5, -0.25, 17), (3.0, 4.0, -2)]
    lo = math.isqrt(2**53) + 1
    while len(result) < 400:
        shape = s.below(6)
        sign = lambda: s.pick([1.0, -1.0])
        if shape == 0:                               # moderate values
            result.append(((s.below(1 << 30) - (1 << 29)) / (1 << 28), (s.below(1 << 30) - (1 << 29)) / (1 << 28),
                           s.below(25) - 12))
        elif shape == 1:                             # Gaussian integers: exact powers
            result.append((float(s.below(41) - 20), float(s.below(41) - 20), s.below(21) - 8))
        elif shape == 2:                             # near the unit circle, large n
            angle = s.below(1 << 30) / (1 << 30) * 6.283
            r = 1 + (s.below(1 << 20) - (1 << 19)) * 2.0 ** -40
            result.append((r * to_double(mpmath.cos(angle)), r * to_double(mpmath.sin(angle)), s.below(6001) - 3000))
        elif shape == 3:                             # squares that are midpoints (ties to even)
            a = lo + 2 * s.below(1 << 24) | 1
            b = 2 * (1 + s.below(1000))
            scale = s.pick([1.0, 2.0 ** -560, 2.0 ** -537])
            result.append((float(a) * scale, float(b) * scale, 2))
        elif shape == 4:                             # the overflow, the underflow, the subnormals
            result.append(((s.below(1 << 30) - (1 << 29)) / (1 << 28), (s.below(1 << 30) - (1 << 29)) / (1 << 28),
                           s.below(801) - 400))
        else:                                        # the exponent range
            result.append((sign() * math.ldexp(1 + s.below(1 << 52) / 2**52, s.below(120) - 60),
                           sign() * math.ldexp(1 + s.below(1 << 52) / 2**52, s.below(120) - 60), s.below(31) - 15))
    return [(a, b, n) for a, b, n in result if n != 0 and (a, b) != (0.0, 0.0)]


def approximate_power_points() -> list[tuple[float, float, float, float]]:
    s = Stream(53)
    result = [(-4.0, 0.0, 0.5, 0.0), (-4.0, -0.0, 0.5, 0.0), (0.0, 1.0, 0.5, 0.0), (2.0, 3.0, 0.5, 1.0), (1.0, 1.0, 2.5, 0.0)]
    def uniform(width: float) -> float:
        return (s.below(1 << 30) - (1 << 29)) / (1 << 29) * width
    while len(result) < 300:
        shape = s.below(5)
        if shape == 0:                               # moderate values
            result.append((uniform(3), uniform(3), uniform(4), uniform(4)))
        elif shape == 1:                             # real exponents
            result.append((uniform(3), uniform(3), uniform(50), 0.0))
        elif shape == 2:                             # the axes with signed zeros, real exponents
            zero = s.pick([0.0, -0.0])
            value = uniform(10)
            result.append(((value, zero) if s.below(2) else (zero, value)) + (uniform(20), 0.0))
        elif shape == 3:                             # near the unit circle, large exponents
            angle = s.below(1 << 30) / (1 << 30) * 6.283
            r = 1 + (s.below(1 << 20) - (1 << 19)) * 2.0 ** -48
            result.append((r * to_double(mpmath.cos(angle)), r * to_double(mpmath.sin(angle)), uniform(1e4), uniform(10)))
        else:                                        # large and small moduli
            result.append((math.ldexp(1 + s.below(1 << 52) / 2**52, s.below(600) - 300) * s.pick([1, -1]),
                           math.ldexp(1 + s.below(1 << 52) / 2**52, s.below(600) - 300) * s.pick([1, -1]), uniform(2), uniform(2)))
    return result


def approximate_power_row(a: float, b: float, c: float, d: float) -> str:
    with mpmath.workprec(3300):
        z = mpc(limit(a), limit(b))
        w = mpc(c, d)
        v = mpmath.power(z, w)
        scale = abs(w * mpmath.log(z))
        cells = [bits(a), bits(b), bits(c), bits(d)]
        for part in (v.real, v.imag):
            hi, lo = split(part)
            cells.append(f"{{{bits(hi)}, {bits(lo)}}}")
        cells.append(bits(to_double(abs(v))))
        cells.append(bits(to_double(scale)))
    return "    {" + ", ".join(cells) + "},"


def f32(x: float) -> float:
    return struct.unpack("<f", struct.pack("<f", x))[0]


def bits32(x: float) -> str:
    return f"0x{struct.unpack('<I', struct.pack('<f', x))[0]:08x}u"


def round32(q: Fraction) -> float:
    """A Fraction rounded to nearest binary32, ties to even (subnormals, ±inf beyond)."""
    if q == 0:
        return 0.0
    sign = -1 if q < 0 else 1
    q = abs(q)
    e = q.numerator.bit_length() - q.denominator.bit_length()
    if Fraction(2) ** e > q:
        e -= 1
    if e > 127:
        return sign * math.inf
    unit = Fraction(2) ** (max(e, -126) - 23)
    n = q / unit
    k = math.floor(n)
    r = n - k
    if r > Fraction(1, 2) or (r == Fraction(1, 2) and k % 2):
        k += 1
    v = k * unit
    return sign * (math.inf if v >= Fraction(2) ** 128 else float(v))


FLOAT_FUNCTIONS = ("exp", "log", "sqrt") + TRIGONOMETRIC


def float_row(a: float, b: float) -> str:
    """The exact values (rounded to double) of the functions at a float point."""
    cells = [bits32(a), bits32(b)]
    with mpmath.workprec(3400):
        z = mpc(limit(a), limit(b))
        values = [mpc(abs(mpc(a, b)), 0)] + [getattr(mpmath, name)(z) for name in FLOAT_FUNCTIONS]
        for i, v in enumerate(values):
            for part in ((v.real,) if i == 0 else (v.real, v.imag)):
                cells.append(bits(to_double(part)))
    return "    {" + cells[0] + ", " + cells[1] + ", {" + ", ".join(cells[2:]) + "}},"


def float_points() -> list[tuple[float, float]]:
    s = Stream(59)
    result = [(f32(a), f32(b)) for a, b in trigonometric_points()[:150] if max(abs(a), abs(b)) < 80 and
              (abs(a) > 1e-30 or a == 0) and (abs(b) > 1e-30 or b == 0)]
    while len(result) < 250:
        result.append((f32((s.below(1 << 30) - (1 << 29)) / (1 << 27)), f32((s.below(1 << 30) - (1 << 29)) / (1 << 27))))
    return result


def float_power_points() -> list[tuple[float, float, int]]:
    s = Stream(61)
    result = []
    while len(result) < 250:
        if s.below(3) == 0:
            a, b = float(s.below(61) - 30), float(s.below(61) - 30)
        else:
            a, b = f32((s.below(1 << 30) - (1 << 29)) / (1 << 28)), f32((s.below(1 << 30) - (1 << 29)) / (1 << 28))
        n = s.below(81) - 40
        if n != 0 and (a, b) != (0.0, 0.0):
            result.append((a, b, n))
    return result


def generate() -> str:
    header = """\
// Reference vectors of the elementary functions on lever::complex<double>, generated by
// tools/references/complex_functions.py with mpmath at 200 bits (charter §2.2). Do not edit: run the
// script to regenerate; the CI's References job checks that this file is what the script writes. Each
// exact value as a double-double (hi, lo), bit patterns.
#pragma once

#include <cstdint>

namespace lever::test::complex_function_vectors {

struct value { std::uint64_t hi, lo; };
// z = a + bi: |z|, Re e^z, Im e^z, Re log z (Im log z = atan2(b, a), correctly rounded elsewhere), Re √z, Im √z.
struct case_ { std::uint64_t a, b; value abs, exp_re, exp_im, log_re, sqrt_re, sqrt_im; };

inline constexpr case_ cases[] = {
"""
    rows = []
    for a, b in points():
        # Brace the pairs: {a, b, {hi, lo} × 6}.
        r = row(a, b)
        cells = r.strip().strip("{},").split(", ")
        rows.append("    {" + ", ".join(cells[:2] + [f"{{{cells[i]}, {cells[i + 1]}}}" for i in range(2, 14, 2)]) + "},")
    trigonometric = """
// z = a + bi: Re and Im of sin, cos, tan, asin, acos, atan, sinh, cosh, tanh, asinh, acosh, atanh z (a
// zero part is the limit from its side; NaN: not measured, beyond the range of the parts).
struct trigonometric_case { std::uint64_t a, b; value parts[24]; };

inline constexpr trigonometric_case trigonometric_cases[] = {
"""
    rows2 = [trigonometric_row(a, b) for a, b in trigonometric_points()]
    power = """
// z = a + bi and n: the parts of z^n, exact then rounded to nearest, ties to even.
struct power_case { std::uint64_t a, b; std::int64_t n; std::uint64_t re, im; };

inline constexpr power_case power_cases[] = {
"""
    rows3 = []
    for a, b, n in power_points():
        re, im = exact_power(a, b, n)
        rows3.append(f"    {{{bits(a)}, {bits(b)}, {n}, {bits(re)}, {bits(im)}}},")
    approximate = """
// z = a + bi and w = c + di: the parts of z^w (the principal value; a zero part of z is the limit from
// its side), |z^w| and |w log z|.
struct approximate_power_case { std::uint64_t a, b, c, d; value re, im; std::uint64_t modulus, scale; };

inline constexpr approximate_power_case approximate_power_cases[] = {
"""
    rows4 = [approximate_power_row(*p) for p in approximate_power_points()]
    floats = """
// Over float: z = a + bi (binary32 patterns) and the exact values, rounded to double, of |z| and of the
// two parts of exp, log, sqrt, sin, cos, tan, asin, acos, atan, sinh, cosh, tanh, asinh, acosh, atanh z.
struct float_case { std::uint32_t a, b; std::uint64_t values[31]; };

inline constexpr float_case float_cases[] = {
"""
    rows5 = [float_row(a, b) for a, b in float_points()]
    float_powers = """
// Over float: z = a + bi and n, the parts of z^n exact then rounded to binary32.
struct float_power_case { std::uint32_t a, b; std::int64_t n; std::uint32_t re, im; };

inline constexpr float_power_case float_power_cases[] = {
"""
    rows6 = []
    for a, b, n in float_power_points():
        xr, xi, br, bi = Fraction(1), Fraction(0), Fraction(a), Fraction(b)
        m = abs(n)
        while m:
            if m & 1:
                xr, xi = xr * br - xi * bi, xr * bi + xi * br
            m >>= 1
            if m:
                br, bi = br * br - bi * bi, 2 * br * bi
        if n < 0:
            d = xr * xr + xi * xi
            xr, xi = xr / d, -xi / d
        rows6.append(f"    {{{bits32(a)}, {bits32(b)}, {n}, {bits32(round32(xr))}, {bits32(round32(xi))}}},")
    return (header + "\n".join(rows) + "\n};\n" + trigonometric + "\n".join(rows2) + "\n};\n" + power +
            "\n".join(rows3) + "\n};\n" + approximate + "\n".join(rows4) + "\n};\n" + floats + "\n".join(rows5) +
            "\n};\n" + float_powers + "\n".join(rows6) + "\n};\n\n} // namespace lever::test::complex_function_vectors\n")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed file instead of writing it")
    args = parser.parse_args(argv)
    text_ = generate()
    if args.check:
        committed = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if committed != text_:
            print(f"{OUTPUT.relative_to(ROOT)} differs from what tools/references/complex_functions.py writes: "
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
