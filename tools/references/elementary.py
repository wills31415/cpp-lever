#!/usr/bin/env python3
# /// script
# requires-python = ">=3.11"
# dependencies = ["mpmath==1.4.1"]
# ///
"""Tables and reference vectors of the elementary functions (lever::exp, lever::log, lever::sin…),
computed with mpmath, an independent arbitrary-precision implementation (charter §2.2, rank 1).

    uv run tools/references/elementary.py           write the three files below
    uv run tools/references/elementary.py --check   regenerate in memory and compare with the
                                                    committed files (exit 1 if one differs); run
                                                    by the CI's References job

`uv run` reads the requirements above (inline script metadata, PEP 723): mpmath, pinned. Files:

    include/lever/notions/elementary_functions/detail/exponential_tables.hpp   constants and tables of exp and log
    include/lever/notions/elementary_functions/detail/trigonometric_tables.hpp constants and tables of sin, cos, atan
    tests/elementary_functions/vectors.hpp                             reference vectors, as bit patterns

Tables: every constant is the exact value rounded to nearest (even) in binary64, or truncated to
the stated number of bits; pairs (hi, lo) are double-double values, hi + lo within 2^-106 of the
value; the fixed-point constants of the accurate phase are truncated at 2^-1024 (2^-2560 for 2/π).

Vectors: x and the correctly rounded f(x), in binary64 and binary32, for exp, exp2, expm1, log,
log2, log10, log1p, sin, cos, tan, atan, atan2, pow, sinh, cosh, tanh, asinh, acosh, atanh, asin and
acos. The correct rounding is decided as in
Ziv's method: f is evaluated at a precision P and at 2P; the result is kept when both round alike
and the value at 2P is farther than 2^(24 − 2P) relatively from a midpoint of the format; otherwise
P doubles. Exact values (exp2 of an integer, log2 of a power of two, log10 of a power of ten, pow
with an exact dyadic result, midpoints included) are rounded exactly, from integers. Exceptional values follow IEEE 754 and Annex F of the C standard, by rules written
here (mpmath has neither signed zeros nor NaN payloads). Points: a deterministic spread over each
domain (special values, subnormals, overflow and underflow thresholds, table boundaries, near
multiples of π/2, the worst case of trigonometric reduction 6381956970095103 · 2^797), plus the
hard cases: among a few thousand draws, those whose value lies nearest to a midpoint, which reach
the accurate phase of correct rounding. Deterministic (charter R1): SplitMix64 of a fixed seed, a
stream number and a counter; the files are the same everywhere.
"""

from __future__ import annotations

import argparse
import math
import struct
import sys
from dataclasses import dataclass
from fractions import Fraction
from pathlib import Path

from mpmath import mp, mpf

ROOT = Path(__file__).resolve().parents[2]
EXPONENTIAL_TABLES = ROOT / "include" / "lever" / "notions" / "elementary_functions" / "detail" / "exponential_tables.hpp"
TRIGONOMETRIC_TABLES = ROOT / "include" / "lever" / "notions" / "elementary_functions" / "detail" / "trigonometric_tables.hpp"
VECTORS = ROOT / "tests" / "elementary_functions" / "vectors.hpp"
SEED = 0x4C45_5645_525F_4546            # fixed: "LEVER_EF"
MASK = (1 << 64) - 1
GENERATOR = "tools/references/elementary.py"

mp.prec = 256


# The platform's libm must not choose the cases: `2.0 ** t` (C pow) and math.log may differ by an
# ulp between macOS and glibc, and the vectors then differ from one machine to another. These two
# are correctly rounded through mpmath, hence the same everywhere.
def pow2(t: float) -> float:
    return float(mpf(2) ** mpf(t))


def ln(x: float) -> float:
    return float(mp.log(mpf(x)))


# ---- Counter-based streams --------------------------------------------------------------------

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

    def unit(self) -> float:
        """A double in [0, 1), a multiple of 2^-53."""
        return (self.word() >> 11) * 2.0 ** -53

    def uniform(self, a: float, b: float) -> float:
        return a + (b - a) * self.unit()

    def sign(self) -> float:
        return -1.0 if self.word() & 1 else 1.0

    def integer(self, a: int, b: int) -> int:
        return a + self.word() % (b - a + 1)

    def log_uniform(self, lo: float, hi: float) -> float:
        """± 2^u, u uniform in [lo, hi)."""
        return self.sign() * pow2(self.uniform(lo, hi))


# ---- Formats ----------------------------------------------------------------------------------

@dataclass(frozen=True)
class Format:
    name: str
    width: int          # bits of the pattern
    precision: int      # p
    emin: int
    emax: int
    ctype: str

    @property
    def sign(self) -> int:
        return 1 << (self.width - 1)

    @property
    def infinity(self) -> int:
        return ((1 << (self.width - self.precision)) - 1) << (self.precision - 1)

    @property
    def nan(self) -> int:
        return self.infinity | (1 << (self.precision - 2))

    def bits(self, x: float) -> int:
        if self.width == 64:
            return struct.unpack("<Q", struct.pack("<d", x))[0]
        return struct.unpack("<I", struct.pack("<f", x))[0]

    def value(self, bits: int) -> float:
        """The value of a pattern, as a Python float (exact: binary32 values are doubles)."""
        if self.width == 64:
            return struct.unpack("<d", struct.pack("<Q", bits))[0]
        return struct.unpack("<f", struct.pack("<I", bits))[0]

    def narrow(self, x: float) -> float:
        """x rounded to nearest in the format (struct rounds binary64 to binary32 to nearest)."""
        if self.width == 64 or math.isnan(x) or math.isinf(x):
            return x
        if abs(x) >= 3.4028235677973366e38:
            return math.copysign(math.inf, x)
        return struct.unpack("<f", struct.pack("<f", x))[0]

    def literal(self, bits: int) -> str:
        return f"0x{bits:0{self.width // 4}x}u"


BINARY64 = Format("binary64", 64, 53, -1022, 1023, "std::uint64_t")
BINARY32 = Format("binary32", 32, 24, -126, 127, "std::uint32_t")
FORMATS = (BINARY64, BINARY32)


def encode(f: Format, negative: bool, n: int, q: int) -> int:
    """The pattern of ±n · 2^q, n · 2^q on the grid of the format (or beyond: ±∞)."""
    s = f.sign if negative else 0
    if n == 0:
        return s
    while n >= 1 << f.precision:               # a carry into the next binade (exact: n even)
        n >>= 1
        q += 1
    least_quantum = f.emin - f.precision + 1
    while n < 1 << (f.precision - 1) and q > least_quantum:
        n <<= 1
        q -= 1
    if n < 1 << (f.precision - 1):             # subnormal
        assert q == least_quantum
        return s | n
    biased = q + f.precision - 1 + f.emax
    if biased >= 2 * f.emax + 1:
        return s | f.infinity
    return s | (biased << (f.precision - 1)) | (n - (1 << (f.precision - 1)))


def round_dyadic(f: Format, man: int, exp: int) -> tuple[int, int, int]:
    """man · 2^exp (man ≠ 0) rounded to nearest, ties to even: (pattern, distance, magnitude), the
    distance to the nearest midpoint and |man|, both in units of 2^exp (magnitude 0: the value is
    representable, half an ulp from every midpoint)."""
    negative = man < 0
    m = -man if negative else man
    e = m.bit_length() - 1 + exp                    # 2^e ≤ |v| < 2^(e+1)
    if e > f.emax:                                  # beyond the range: ±∞, far from any midpoint
        return encode(f, negative, 1, f.emax + 1), m, 0
    if e < f.emin - f.precision:                    # below half the least subnormal: ±0
        return encode(f, negative, 0, 0), m, 0
    q = max(e, f.emin) - (f.precision - 1)          # the quantum 2^q
    shift = q - exp
    if shift <= 0:
        return encode(f, negative, m << -shift, q), m, 0
    n = m >> shift
    rest = m & ((1 << shift) - 1)
    half = 1 << (shift - 1)
    if rest > half or (rest == half and n & 1):
        n += 1
    return encode(f, negative, n, q), abs(rest - half), m


def from_mpf(v) -> tuple[int, int]:
    """(man, exp) with v = man · 2^exp, man signed (mpf.man_exp drops the sign)."""
    sign, man, exp, _ = v._mpf_
    return (-int(man) if sign else int(man)), int(exp)


def round_exact(f: Format, value: Fraction) -> int:
    """An exact dyadic value rounded to nearest, ties to even."""
    if value == 0:
        return 0
    d = value.denominator
    assert d & (d - 1) == 0, "a dyadic rational"
    return round_dyadic(f, value.numerator, -(d.bit_length() - 1))[0]


def correctly_rounded(f: Format, evaluate, args: tuple[float, ...]) -> int:
    """The correct rounding of evaluate(*args), a real value that is not exact (Ziv)."""
    precision = 128
    while precision <= 8192:
        with mp.workprec(precision):
            low = evaluate(*[mpf(a) for a in args])
        with mp.workprec(2 * precision):
            high = evaluate(*[mpf(a) for a in args])
        if low == 0 or high == 0:
            raise ValueError(f"an exact zero from {args}: write a rule")
        a = round_dyadic(f, *from_mpf(low))[0]
        b, distance, magnitude = round_dyadic(f, *from_mpf(high))
        # Decided: the midpoint is farther than 2^(24 − 2P) |v|; magnitude = 0 is representable.
        if a == b and (magnitude == 0 or distance << (2 * precision - 24) > magnitude):
            return b
        precision *= 2
    raise ValueError(f"undecided at 8192 bits: {args}")


def midpoint_distance(f: Format, evaluate, x: float) -> float:
    """How near f(x) lies to a midpoint of the format, in ulps (0 at a midpoint, 1/2 at most)."""
    with mp.workprec(160):
        v = evaluate(mpf(x))
    if v == 0 or not mp.isfinite(v):
        return 1.0
    man, exp = from_mpf(v)
    m = abs(man)
    e = m.bit_length() - 1 + exp
    if e > f.emax or e < f.emin - f.precision:
        return 1.0
    q = max(e, f.emin) - (f.precision - 1)
    shift = q - exp
    if shift <= 0:
        return 0.5
    rest = m & ((1 << shift) - 1)
    if shift > 60:
        rest, shift = rest >> (shift - 60), 60
    return abs(rest / 2.0 ** shift - 0.5)


# ---- Tables -----------------------------------------------------------------------------------

def hexd(x: float) -> str:
    if x == 0:
        return "-0.0" if math.copysign(1, x) < 0 else "0.0"
    return float.hex(x)


def nearest(v) -> float:
    """v (mpf) rounded to nearest, ties to even, in binary64."""
    if v == 0:
        return 0.0
    return BINARY64.value(round_dyadic(BINARY64, *from_mpf(v))[0])


def double_double(v) -> tuple[float, float]:
    hi = nearest(v)
    return hi, nearest(v - mpf(hi))


def truncated(v, kept: int):
    """v rounded to `kept` significant bits (exact, as an mpf)."""
    e = int(mp.floor(mp.log(abs(v), 2)))
    scale = mpf(2) ** (kept - 1 - e)
    return mp.nint(v * scale) / scale


def words(value: int, count: int, per_line: int = 4) -> list[str]:
    ws = [(value >> (64 * (count - 1 - i))) & MASK for i in range(count)]
    return ["        " + " ".join(f"0x{w:016x}u," for w in ws[i:i + per_line]) + "\n" for i in range(0, count, per_line)]


EXP_BITS = 7                      # x = k ln2 / N + r, N = 2^7 = 128
EXP_N = 1 << EXP_BITS
LOG_BITS = 9                      # c = j / 512
LOG_FIRST, LOG_LAST = 362, 724    # z in [√2/2, √2)  ⇒  j = round(512 z) in [362, 724]
LOG_QUANTUM = 42                  # log(c)_hi a multiple of 2^-42, as e · ln2_hi
TRIG_BITS = 6                     # tables at the points c = i / 64
SINCOS_LAST = 52                  # |r| ≤ π/4 + ε  ⇒  i = round(64 |r|) ≤ 51
ATAN_LAST = 64                    # v in [0, 1]
TWO_OVER_PI_WORDS = 40            # 2/π on 2560 bits


def table_header(what: str, use: str) -> str:
    return (f"// {what}, generated by\n// {GENERATOR} with mpmath (charter §2.2): do not edit, run the script; the\n"
            f"// CI's References job checks that this file is what it writes. {use}\n"
            "// Every double is the exact value rounded to nearest, unless stated otherwise; a pair\n"
            "// (hi, lo) is a double-double value, hi + lo within 2^-106 of the exact value.\n"
            "#pragma once\n\n#include <cstdint>\n\nnamespace lever::elementary_functions::detail {\n\n")


def exponential_tables() -> str:
    with mp.workprec(256):
        ln2 = mp.log(2)
        out = [table_header("Constants and tables of exp and log", "Their use: <lever/notions/elementary_functions/exponential.hpp>.")]
        # exp: x = k ln2/N + r; k ln2/N must be exact for |k| < 2^18: hi on 35 bits.
        ln2_n_hi = truncated(ln2 / EXP_N, 35)
        out += [f"inline constexpr int exp_table_bits = {EXP_BITS};\n",
                f"inline constexpr double exp_inv_ln2_n = {hexd(nearest(EXP_N / ln2))}; // N / ln 2\n",
                f"inline constexpr double exp_ln2_n_hi = {hexd(float(ln2_n_hi))};  // ln 2 / N, on 35 bits\n",
                f"inline constexpr double exp_ln2_n_lo = {hexd(nearest(ln2 / EXP_N - ln2_n_hi))};\n\n",
                "// 2^(j/N) for j = 0 … N − 1, as (hi, lo).\n",
                "inline constexpr double exp_table[][2] = {\n"]
        for j in range(EXP_N):
            hi, lo = double_double(mpf(2) ** (mpf(j) / EXP_N))
            out.append(f"    {{{hexd(hi)}, {hexd(lo)}}},\n")
        out.append("};\n\n")
        # log: x = 2^e z, z = c (1 + r), c = j / 512. e ln2_hi and e ln2_hi + log(c)_hi are exact:
        # both are multiples of 2^-42 (ln2_hi has 42 significant bits, exponent −1), below 2^10.
        ln2_hi = truncated(ln2, 42)
        assert ln2_hi * 2 ** LOG_QUANTUM == mp.nint(ln2_hi * 2 ** LOG_QUANTUM)
        out += [f"inline constexpr int log_table_bits = {LOG_BITS};\n",
                f"inline constexpr int log_table_first = {LOG_FIRST};\n",
                f"inline constexpr double log_ln2_hi = {hexd(float(ln2_hi))}; // ln 2, on 42 bits\n",
                f"inline constexpr double log_ln2_lo = {hexd(nearest(ln2 - ln2_hi))};\n\n",
                f"// For c = j / {2 ** LOG_BITS}, j = {LOG_FIRST} … {LOG_LAST}: ln(c) = hi + lo, hi a multiple of 2^-{LOG_QUANTUM}\n",
                "// (so that e · ln2_hi + hi is exact), lo the rounded rest; then 1/c rounded.\n",
                "inline constexpr double log_table[][3] = {\n"]
        for j in range(LOG_FIRST, LOG_LAST + 1):
            c = mpf(j) / 2 ** LOG_BITS
            exact = mp.log(c)
            hi = float(mp.nint(exact * 2 ** LOG_QUANTUM) / 2 ** LOG_QUANTUM)
            out.append(f"    {{{hexd(hi)}, {hexd(nearest(exact - mpf(hi)))}, {hexd(nearest(1 / c))}}}, // j = {j}\n")
        out.append("};\n\n// Double-double constants (hi + lo).\n")
        for name, value in (("ln2", ln2), ("inv_ln2", 1 / ln2), ("inv_ln10", 1 / mp.log(10))):
            hi, lo = double_double(value)
            out.append(f"inline constexpr double {name}_hi = {hexd(hi)};\n")
            out.append(f"inline constexpr double {name}_lo = {hexd(lo)};\n")
    # The accurate phase (fixed point): ln 2 and ln 10 − 2, truncated at 2^-1024, as 16 words of
    # 64 bits, the most significant first (value = Σ w_i 2^(−64 (i + 1)), plus the integer part).
    for name, value, integer in (("ln2", lambda: mp.log(2), 0), ("ln10", lambda: mp.log(10), 2)):
        with mp.workprec(1300):
            fraction = int(mp.floor((value() - integer) * mpf(2) ** 1024))
        out.append(f"\n// {name} − {integer}, truncated at 2^-1024, in words of 64 bits, the most significant first.\n")
        out.append(f"inline constexpr std::uint64_t {name}_words[16] = {{\n")
        out += [line.replace("        ", "    ", 1) for line in words(fraction, 16)]
        out.append("};\n")
    out.append("\n} // namespace lever::elementary_functions::detail\n")
    return "".join(out)


def trigonometric_tables() -> str:
    with mp.workprec(256):
        out = [table_header("Constants and tables of sin, cos, tan, atan and atan2", "Their use:\n// <lever/notions/elementary_functions/trigonometric.hpp>.")]
        half_pi = mp.pi / 2
        # π/2 in five pieces of 33 bits: k · piece is exact for |k| < 2^20.
        parts, rest = [], half_pi
        for _ in range(5):
            part = truncated(rest, 33)
            parts.append(part)
            rest -= part
        out.append("// π/2 = pio2_1 + … + pio2_5 within 2^-165, each piece on 33 bits.\n")
        for n, v in enumerate(parts, start=1):
            out.append(f"inline constexpr double pio2_{n} = {hexd(float(v))};\n")
        out.append(f"inline constexpr double inv_pio2 = {hexd(nearest(2 / mp.pi))}; // 2/π\n\n")
        out.append("// Double-double constants, and the roundings of π/4 and 3π/4.\n")
        for name, v in (("pi", mp.pi), ("pio2", half_pi)):
            hi, lo = double_double(v)
            out.append(f"inline constexpr double {name}_hi = {hexd(hi)};\ninline constexpr double {name}_lo = {hexd(lo)};\n")
        out.append(f"inline constexpr double pio4 = {hexd(nearest(mp.pi / 4))};\n")
        out.append(f"inline constexpr double three_pio4 = {hexd(nearest(3 * mp.pi / 4))};\n\n")
    with mp.workprec(64 * TWO_OVER_PI_WORDS + 256):
        two_over_pi = int(mp.floor((2 / mp.pi) * mpf(2) ** (64 * TWO_OVER_PI_WORDS)))
        half_pi_minus_one = int(mp.floor((mp.pi / 2 - 1) * mpf(2) ** 1024))
    out.append("// 2/π truncated at 2^-2560, in words of 64 bits, the most significant first: Payne–Hanek's\n"
               "// reduction (the first 21 words reach the largest doubles) and the accurate phase.\n")
    out.append(f"inline constexpr std::uint64_t two_over_pi_words[{TWO_OVER_PI_WORDS}] = {{\n")
    out += [line.replace("        ", "    ", 1) for line in words(two_over_pi, TWO_OVER_PI_WORDS)]
    out.append("};\n// π/2 − 1 truncated at 2^-1024, likewise.\n")
    out.append("inline constexpr std::uint64_t half_pi_words[16] = {\n")
    out += [line.replace("        ", "    ", 1) for line in words(half_pi_minus_one, 16)]
    out.append("};\n\n")
    with mp.workprec(256):
        out.append(f"// For c = i / {2 ** TRIG_BITS}, i = 0 … {SINCOS_LAST}: sin(c) = hi + lo, cos(c) = hi + lo.\n")
        out.append("inline constexpr double sincos_table[][4] = {\n")
        for i in range(SINCOS_LAST + 1):
            c = mpf(i) / 2 ** TRIG_BITS
            sh, sl = double_double(mp.sin(c)) if i else (0.0, 0.0)
            ch, cl = double_double(mp.cos(c))
            out.append(f"    {{{hexd(sh)}, {hexd(sl)}, {hexd(ch)}, {hexd(cl)}}}, // i = {i}\n")
        out.append("};\n\n")
        out.append(f"// For c = i / {2 ** TRIG_BITS}, i = 0 … {ATAN_LAST}: atan(c) = hi + lo.\n")
        out.append("inline constexpr double atan_table[][2] = {\n")
        for i in range(ATAN_LAST + 1):
            hi, lo = double_double(mp.atan(mpf(i) / 2 ** TRIG_BITS)) if i else (0.0, 0.0)
            out.append(f"    {{{hexd(hi)}, {hexd(lo)}}}, // i = {i}\n")
        out.append("};\n\n} // namespace lever::elementary_functions::detail\n")
    return "".join(out)


# ---- Exceptional values (IEEE 754, Annex F of the C standard) -----------------------------------

NAN = math.nan
INF = math.inf


def is_odd_integer(y: float) -> bool:
    return math.isfinite(y) and y == math.floor(y) and abs(y) < 2.0 ** 53 and int(y) % 2 == 1


def is_integer(y: float) -> bool:
    return math.isfinite(y) and y == math.floor(y)


def neg(x: float) -> bool:
    return math.copysign(1.0, x) < 0


def special_unary(name: str, x: float):
    """The result for an exceptional argument, or None (then the generic value)."""
    if math.isnan(x):
        return NAN
    # Beyond ±2000, exp and exp2 overflow to +∞ or round to +0, and expm1 to +∞ or −1, by far.
    if name in ("exp", "exp2"):
        return INF if x > 2000 else 0.0 if x < -2000 else 1.0 if x == 0 else None
    if name == "expm1":
        return INF if x > 2000 else -1.0 if x < -2000 else x if x == 0 else None
    if name in ("log", "log2", "log10"):
        if x == 0:
            return -INF
        if x < 0:
            return NAN
        return INF if x == INF else 0.0 if x == 1 else None
    if name == "log1p":
        if x == 0:
            return x
        if x < -1:
            return NAN
        return -INF if x == -1 else INF if x == INF else None
    if name in ("sin", "tan"):
        return NAN if math.isinf(x) else x if x == 0 else None
    if name == "cos":
        return NAN if math.isinf(x) else 1.0 if x == 0 else None
    if name == "atan":
        if math.isinf(x):
            return ("pi", mpf(1) / 2, neg(x))
        return x if x == 0 else None
    # Beyond ±1000, sinh and cosh overflow and tanh rounds to ±1, by far.
    if name == "sinh":
        return x if x == 0 else math.copysign(INF, x) if abs(x) > 1000 else None
    if name == "cosh":
        return 1.0 if x == 0 else INF if abs(x) > 1000 else None
    if name == "tanh":
        return x if x == 0 else math.copysign(1.0, x) if abs(x) > 1000 else None
    if name == "asinh":
        return x if x == 0 or math.isinf(x) else None
    if name == "acosh":
        return NAN if x < 1 else 0.0 if x == 1 else INF if x == INF else None
    if name == "atanh":
        if abs(x) > 1:
            return NAN
        return math.copysign(INF, x) if abs(x) == 1 else x if x == 0 else None
    if name == "asin":
        if abs(x) > 1:
            return NAN
        return ("pi", mpf(1) / 2, neg(x)) if abs(x) == 1 else x if x == 0 else None
    if name == "acos":
        if abs(x) > 1:
            return NAN
        return 0.0 if x == 1 else ("pi", mpf(1), False) if x == -1 else None
    raise ValueError(name)


def special_atan2(y: float, x: float):
    if math.isnan(x) or math.isnan(y):
        return NAN
    s = neg(y)
    if y == 0:
        return math.copysign(0.0, y) if not neg(x) else ("pi", mpf(1), s)
    if x == 0:
        return ("pi", mpf(1) / 2, s)
    if math.isinf(y):
        if x == INF:
            return ("pi", mpf(1) / 4, s)
        if x == -INF:
            return ("pi", mpf(3) / 4, s)
        return ("pi", mpf(1) / 2, s)
    if x == INF:
        return math.copysign(0.0, y)
    if x == -INF:
        return ("pi", mpf(1), s)
    return None


def special_pow(x: float, y: float):
    if y == 0 or x == 1:
        return 1.0
    if math.isnan(x) or math.isnan(y):
        return NAN
    if math.isinf(y):
        if abs(x) == 1:
            return 1.0
        return 0.0 if (abs(x) < 1) == (y > 0) else INF
    odd = is_odd_integer(y)
    if x == 0:
        if y < 0:
            return math.copysign(INF, x) if odd else INF
        return x if odd else 0.0
    if math.isinf(x):
        if x > 0:
            return 0.0 if y < 0 else INF
        if y < 0:
            return -0.0 if odd else 0.0
        return -INF if odd else INF
    if x < 0 and not is_integer(y):
        return NAN
    return None


def pow_exact_value(x: float, y: float) -> Fraction | None:
    """|x|^y exactly when it is a dyadic rational that the script can find: y = Y · 2^s with
    s ≥ −6, an exact 2^−s-th root, and a result of at most 4096 bits; None otherwise."""
    ax = Fraction(abs(x))
    ay = Fraction(y)
    s = 0
    while ay.denominator != 1:
        ay *= 2
        s -= 1
        if s < -6:
            return None
    root = ax
    for _ in range(-s):
        num, den = root.numerator, root.denominator
        rn, rd = math.isqrt(num), math.isqrt(den)
        if rn * rn != num or rd * rd != den:
            return None
        root = Fraction(rn, rd)
    n = int(ay)
    if abs(n) > 4096 or (abs(n) * max(root.numerator.bit_length(), root.denominator.bit_length()) > 8192):
        return None
    value = root ** n
    d = value.denominator
    return value if d & (d - 1) == 0 else None    # 3^−2 = 1/9 is no dyadic rational


# ---- Functions --------------------------------------------------------------------------------

def mp_pow(x, y):
    return mp.power(abs(x), y)


UNARY = {
    "exp": mp.exp,
    "exp2": lambda x: mp.power(2, x),
    "expm1": mp.expm1,
    "log": mp.log,
    "log2": lambda x: mp.log(x, 2),
    "log10": mp.log10,
    "log1p": mp.log1p,
    "sin": mp.sin,
    "cos": mp.cos,
    "tan": mp.tan,
    "atan": mp.atan,
    "sinh": mp.sinh,
    "cosh": mp.cosh,
    "tanh": mp.tanh,
    "asinh": mp.asinh,
    "acosh": mp.acosh,
    "atanh": mp.atanh,
    "asin": mp.asin,
    "acos": mp.acos,
}


def reference_unary(f: Format, name: str, x: float) -> int:
    rule = special_unary(name, x)
    if rule is None:
        if name in ("log", "log2", "log10") and x > 0:
            exact = exact_logarithm(name, x)
            if exact is not None:
                return round_exact(f, exact)
        if name == "exp2" and is_integer(x):
            return round_exact(f, Fraction(2) ** int(x))
        return correctly_rounded(f, UNARY[name], (x,))
    return apply_rule(f, rule)


def exact_logarithm(name: str, x: float) -> Fraction | None:
    """log2 of a power of two and log10 of a power of ten are integers (exact results)."""
    fx = Fraction(x)
    if name == "log2" and fx.numerator & (fx.numerator - 1) == 0 and fx.denominator & (fx.denominator - 1) == 0:
        return Fraction((fx.numerator.bit_length() - 1) - (fx.denominator.bit_length() - 1))
    if name == "log10" and fx.denominator == 1:
        n, k = fx.numerator, 0
        while n % 10 == 0:
            n //= 10
            k += 1
        if n == 1:
            return Fraction(k)
    return None


def apply_rule(f: Format, rule) -> int:
    if isinstance(rule, tuple):                      # ("pi", factor, negative)
        _, factor, negative = rule
        pattern = correctly_rounded(f, lambda: mp.pi * factor, ())
        return pattern | (f.sign if negative else 0)
    if math.isnan(rule):
        return f.nan
    return f.bits(rule)


def reference_atan2(f: Format, y: float, x: float) -> int:
    rule = special_atan2(y, x)
    if rule is not None:
        return apply_rule(f, rule)
    return correctly_rounded(f, mp.atan2, (y, x))


def reference_pow(f: Format, x: float, y: float) -> int:
    rule = special_pow(x, y)
    if rule is not None:
        return apply_rule(f, rule)
    negative = x < 0 and is_odd_integer(y)
    exact = pow_exact_value(x, y)
    if exact is not None:
        pattern = round_exact(f, exact)
    else:
        pattern = correctly_rounded(f, mp_pow, (x, y))
    return pattern | (f.sign if negative else 0)


# ---- Points -----------------------------------------------------------------------------------

def specials(f: Format) -> list[float]:
    tiny = f.value(1)
    smallest_normal = 2.0 ** f.emin
    largest = f.value(f.infinity - 1)
    values = [0.0, tiny, smallest_normal, f.value(f.bits(smallest_normal) - 1), largest, 1.0, 0.5, 2.0, INF, NAN]
    return values + [-v for v in values if not math.isnan(v)]


def neighbours(f: Format, x: float) -> list[float]:
    x = f.narrow(x)
    b = f.bits(abs(x))
    out = [x]
    for d in (-1, 1):
        if 0 < b + d < f.infinity:
            out.append(math.copysign(f.value(b + d), x))
    return out


def random_finite(f: Format, s: Stream) -> float:
    while True:
        b = s.word() & ((1 << f.width) - 1)
        x = f.value(b)
        if math.isfinite(x):
            return x


def spread(name: str, f: Format, s: Stream) -> list:
    """The deterministic spread of points of a function in a format."""
    double = f is BINARY64
    n = 1 if double else 0.5
    xs: list = []
    count = lambda k: int(k * n)
    if name in ("exp", "exp2", "expm1"):
        top = {"exp": 709.8 if double else 88.8, "exp2": 1024.0 if double else 128.0, "expm1": 709.8 if double else 88.8}[name]
        bottom = {"exp": -745.2 if double else -103.98, "exp2": -1075.0 if double else -150.0, "expm1": -40.0 if double else -18.0}[name]
        xs += [s.uniform(bottom, top) for _ in range(count(260))]
        xs += [s.log_uniform(-60 if double else -30, 9.5 if double else 6.5) for _ in range(count(140))]
        if name != "expm1":
            xs += [s.uniform(bottom, bottom + (37 if double else 25)) for _ in range(count(60))]   # subnormal results
        else:
            xs += [s.uniform(-1, 1) for _ in range(count(80))]
        ln2 = ln(2.0)
        step = ln2 / EXP_N if name != "exp2" else 1 / EXP_N
        for k in range(-8, 9):                                     # boundaries of the subintervals
            xs += neighbours(f, k * step + step / 2)
        xs += [top, bottom, 1.0, -1.0, 10.0, -10.0]
        if name == "exp2":
            xs += [float(k) for k in range(-1074 if double else -149, 1024 if double else 128, 41 if double else 7)]
        if double and name == "exp":
            xs += [float.fromhex("0x1.62e42fefa39efp+9"), float.fromhex("0x1.62e42fefa39f0p+9"),
                   float.fromhex("-0x1.74910d52d3051p+9"), float.fromhex("-0x1.74910d52d3052p+9")]
    elif name in ("log", "log2", "log10"):
        xs += [abs(random_finite(f, s)) for _ in range(count(260))]
        xs += [1 + s.log_uniform(-60 if double else -24, -1) for _ in range(count(160))]
        xs += [s.uniform(0.5, 2.0) for _ in range(count(80))]
        for j in range(LOG_FIRST, LOG_LAST + 1, 17):                # boundaries of the subintervals
            xs += neighbours(f, (j + 0.5) / 2 ** LOG_BITS)
        xs += neighbours(f, math.sqrt(2)) + neighbours(f, 1.0) + [math.e, 10.0, 3.0, -1.0]
        if name == "log2":
            xs += [2.0 ** k for k in range(-1074 if double else -149, 1024 if double else 128, 37 if double else 5)]
        if name == "log10":
            xs += [10.0 ** k for k in range(0, 23 if double else 11)]
    elif name == "log1p":
        xs += [s.log_uniform(-60 if double else -30, -1) for _ in range(count(240))]
        xs += [s.uniform(-1, 10) for _ in range(count(100))]
        xs += [-1 + 2.0 ** -s.uniform(1, 52 if double else 23) for _ in range(count(60))]
        xs += [abs(random_finite(f, s)) for _ in range(count(80))]
        xs += [-0.5, 1.0, 1e30, -1.0, -2.0]
    elif name in ("sin", "cos", "tan"):
        xs += [s.uniform(-10, 10) for _ in range(count(240))]
        xs += [s.log_uniform(-40 if double else -20, 0) for _ in range(count(80))]
        xs += [s.uniform(-2.0 ** 20, 2.0 ** 20) for _ in range(count(80))]
        xs += [random_finite(f, s) for _ in range(count(120))]
        with mp.workprec(256):
            for k_max, times in ((2 ** 20, count(30)), (2 ** 60 if double else 2 ** 100, count(20))):
                for _ in range(times):
                    k = s.integer(1, k_max)
                    near = BINARY64.value(round_dyadic(BINARY64, *from_mpf(k * mp.pi / 2))[0])
                    xs += neighbours(f, near)
        xs += [6381956970095103 * 2.0 ** 797 if double else 3.0e38, 1e22, math.pi / 4, 2.0 ** 20, 3.0]
    elif name == "atan":
        xs += [s.log_uniform(-60 if double else -30, 60 if double else 30) for _ in range(count(280))]
        xs += [s.uniform(-2, 2) for _ in range(count(100))]
        xs += [2.0 ** 60, 2.0 ** 61, 1e300 if double else 1e30]
        for i in range(0, 65, 9):                                  # boundaries of the table
            xs += neighbours(f, (i + 0.5) / 64)
    elif name in ("sinh", "cosh", "tanh"):
        top = {"sinh": 710.48 if double else 89.42, "cosh": 710.48 if double else 89.42, "tanh": 23.0 if double else 10.0}[name]
        xs += [s.sign() * s.uniform(0, top) for _ in range(count(240))]
        xs += [s.log_uniform(-40 if double else -20, 3) for _ in range(count(160))]
        xs += [s.uniform(-1, 1) for _ in range(count(60))]
        xs += [random_finite(f, s) for _ in range(count(40))]
        # The edges of the ways of the fast phase (2^−27, 2^−26, 2^−4, 22, 40) and of the overflow.
        for edge in (2.0 ** -27, 2.0 ** -26, 2.0 ** -4, 19.06, 22.0, 40.0):
            xs += neighbours(f, edge) + neighbours(f, -edge)
        if double:
            xs += neighbours(f, float.fromhex("0x1.633ce8fb9f87dp+9")) + neighbours(f, 710.0) + [709.78, -710.4]
        else:
            xs += neighbours(f, float.fromhex("0x1.65a9f8p+6")) + [88.72, -89.0]
    elif name == "asinh":
        e = 1000 if double else 120
        xs += [s.log_uniform(-40 if double else -20, e) for _ in range(count(300))]
        xs += [s.uniform(-3, 3) for _ in range(count(100))]
        xs += [random_finite(f, s) for _ in range(count(60))]
        for edge in (2.0 ** -26, 2.0 ** -4, 1.5, 2.0 ** 28):                 # the edges of the ways
            xs += neighbours(f, edge) + neighbours(f, -edge)
    elif name == "acosh":
        e = 1000 if double else 120
        xs += [1 + abs(s.log_uniform(-52 if double else -23, 0)) for _ in range(count(200))]
        xs += [abs(s.log_uniform(0, e)) for _ in range(count(160))]
        xs += [s.uniform(1, 3) for _ in range(count(80))]
        xs += [abs(random_finite(f, s)) for _ in range(count(40))]
        for edge in (1 + 2.0 ** -8, 1 + 2.0 ** -4, 2.0, 2.0 ** 28):
            xs += neighbours(f, edge)
        xs += neighbours(f, 1.0) + [0.5, -1.0, 0.0]
    elif name == "atanh":
        xs += [s.log_uniform(-40 if double else -20, 0) for _ in range(count(240))]
        xs += [s.sign() * (1 - abs(s.log_uniform(-53 if double else -24, -1))) for _ in range(count(160))]
        xs += [s.uniform(-1, 1) for _ in range(count(80))]
        for edge in (2.0 ** -27, 2.0 ** -4, 0.5):
            xs += neighbours(f, edge) + neighbours(f, -edge)
        xs += neighbours(f, 1.0) + neighbours(f, -1.0) + [2.0, -3.0]
    elif name in ("asin", "acos"):
        xs += [s.log_uniform(-40 if double else -20, 0) for _ in range(count(200))]
        xs += [s.sign() * (1 - abs(s.log_uniform(-53 if double else -24, -1))) for _ in range(count(160))]
        xs += [s.uniform(-1, 1) for _ in range(count(100))]
        for edge in (2.0 ** -27, 2.0 ** -26, 2.0 ** -4, 0.5, math.sqrt(0.5)):   # the edges of the ways
            xs += neighbours(f, edge) + neighbours(f, -edge)
        xs += neighbours(f, 1.0) + neighbours(f, -1.0) + [2.0, -3.0]
    else:
        raise ValueError(name)
    return xs + specials(f)


def spread_binary(name: str, f: Format, s: Stream) -> list:
    double = f is BINARY64
    n = 1 if double else 0.5
    count = lambda k: int(k * n)
    e = 60 if double else 30
    pts: list = []
    if name == "atan2":
        pts += [(s.log_uniform(-e, e), s.log_uniform(-e, e)) for _ in range(count(360))]
        pts += [(random_finite(f, s), random_finite(f, s)) for _ in range(count(80))]
        for _ in range(count(60)):                                 # |y| ≈ |x|
            x = s.sign() * s.uniform(0.1, 10)
            pts.append((s.sign() * abs(x) * (1 + s.uniform(-1e-6, 1e-6)), x))
        values = [0.0, -0.0, 1.0, -1.0, INF, -INF, NAN, f.value(1), -f.value(1), 2.0 ** 900 if double else 2.0 ** 100]
        pts += [(a, b) for a in values for b in values]
    elif name == "pow":
        for _ in range(count(300)):                                # y log x within the range
            x = pow2(s.uniform(-1000 if double else -120, 1000 if double else 120)) * s.uniform(1, 2)
            bound = (700 if double else 85) / max(abs(ln(x)), 1e-300)
            pts.append((x, s.sign() * min(pow2(s.uniform(-20, 20)), bound)))
        for _ in range(count(80)):                                 # x near 1, y large
            x = 1 + s.log_uniform(-50 if double else -22, -2)
            pts.append((x, s.sign() * pow2(s.uniform(0, 40 if double else 20))))
        for _ in range(count(60)):                                 # negative bases, integer exponents
            pts.append((-s.uniform(0.25, 4), float(s.integer(-60, 60))))
        for _ in range(count(40)):                                 # results beyond the range
            pts.append((s.uniform(2, 10), s.sign() * s.uniform(1100, 1200) if double else s.sign() * s.uniform(140, 200)))
        # Exact results and exact midpoints: m² and m³ on p + 1 bits, x^(3/2) from squares.
        p = f.precision
        for _ in range(count(20)):
            m = 2 * s.integer(1 << ((p + 1) // 2 - 1), (1 << ((p + 1) // 2)) - 1) // 2 + 1
            if (m * m).bit_length() == p + 1:
                pts.append((float(m) * 2.0 ** s.integer(-10, 10), 2.0))
            c = 2 * s.integer(1 << ((p + 1) // 3 - 1), (1 << ((p + 1) // 3)) - 1) // 2 + 1
            if (c * c * c).bit_length() <= p + 1:
                pts.append((float(c), 3.0))
                pts.append((float(c * c), 1.5))
            pts.append((float(s.integer(2, 1 << 20)) ** 2, 0.5))
        values = [0.0, -0.0, 1.0, -1.0, 2.0, -2.0, 0.5, -0.5, 3.0, -3.0, INF, -INF, NAN, f.value(1)]
        pts += [(a, b) for a in values for b in values]
    else:
        raise ValueError(name)
    return pts


def hard_cases(name: str, f: Format, s: Stream, draws: int, keep: int) -> list[float]:
    """Among `draws` points of the domain, the `keep` whose value lies nearest to a midpoint."""
    double = f is BINARY64
    def sample() -> float:
        if name == "exp":
            return s.uniform(-708.3, 709.7) if double else s.uniform(-87.3, 88.7)
        if name == "exp2":
            return s.uniform(-1022, 1023.9) if double else s.uniform(-126, 127.9)
        if name == "expm1":
            return s.log_uniform(-54, 9.4) if double else s.log_uniform(-25, 6.4)
        if name in ("log", "log2", "log10"):
            return s.uniform(0.1, 10.0) * 2.0 ** s.integer(-1000, 1000) if double else s.uniform(0.1, 10.0) * 2.0 ** s.integer(-120, 120)
        if name == "log1p":
            return pow2(s.uniform(-54, 9.4)) if s.word() & 1 else -(pow2(s.uniform(-54, -0.02)))
        if name in ("sin", "cos", "tan"):
            return s.uniform(-2.0 ** 20, 2.0 ** 20) if s.word() % 10 < 7 else s.sign() * s.uniform(1, 2) * 2.0 ** s.integer(-20, 1000 if double else 120)
        if name == "atan":
            return s.log_uniform(-27, 60) if double else s.log_uniform(-12, 30)
        if name in ("sinh", "cosh"):
            return s.log_uniform(-26, 9.47) if double else s.log_uniform(-12, 6.48)
        if name == "tanh":
            return s.log_uniform(-27, 4.4) if double else s.log_uniform(-12, 3.3)
        if name == "asinh":
            return s.log_uniform(-26, 1000) if double else s.log_uniform(-12, 120)
        if name == "acosh":
            return 1 + abs(s.log_uniform(-52, 0)) if s.word() & 1 else abs(s.log_uniform(1, 1000 if double else 120))
        if name == "atanh":
            return s.log_uniform(-27, -0.01) if s.word() & 1 else s.sign() * (1 - abs(s.log_uniform(-53 if double else -24, -1)))
        if name in ("asin", "acos"):
            return s.log_uniform(-27, -0.01) if s.word() & 1 else s.sign() * (1 - abs(s.log_uniform(-53 if double else -24, -1)))
        raise ValueError(name)
    xs = [f.narrow(sample()) for _ in range(draws)]
    scored = sorted((midpoint_distance(f, UNARY[name], x), i) for i, x in enumerate(xs) if math.isfinite(x))
    return [xs[i] for _, i in scored[:keep]]


UNARY_NAMES = ("exp", "exp2", "expm1", "log", "log2", "log10", "log1p", "sin", "cos", "tan", "atan", "sinh", "cosh",
               "tanh", "asinh", "acosh", "atanh", "asin", "acos")
BINARY_NAMES = ("atan2", "pow")
# The order of the streams: each function keeps its number when another is added (at the end).
NAMES = ("exp", "exp2", "expm1", "log", "log2", "log10", "log1p", "sin", "cos", "tan", "atan", "atan2", "pow", "sinh",
         "cosh", "tanh", "asinh", "acosh", "atanh", "asin", "acos")
HARD = {BINARY64: (100000, 60), BINARY32: (4000, 40)}   # (draws, kept): the kept binary64 ones lie
# within about 2^-11 ulp of a midpoint, where the fast phase (2^-64 relatively) leaves the decision
# to the accurate phase.


def unary_vectors(name: str, f: Format, number: int) -> list[tuple[int, int]]:
    s = Stream(number)
    draws, keep = HARD[f]
    xs = [f.narrow(x) for x in spread(name, f, s)] + hard_cases(name, f, s, draws, keep)
    seen, cases = set(), []
    for x in xs:
        b = f.bits(x) if not math.isnan(x) else f.nan
        if b in seen:
            continue
        seen.add(b)
        cases.append((b, reference_unary(f, name, f.value(b))))
    return cases


def binary_vectors(name: str, f: Format, number: int) -> list[tuple[int, int, int]]:
    s = Stream(number)
    seen, cases = set(), []
    for a, b in spread_binary(name, f, s):
        a, b = f.narrow(a), f.narrow(b)
        ab = f.bits(a) if not math.isnan(a) else f.nan
        bb = f.bits(b) if not math.isnan(b) else f.nan
        if (ab, bb) in seen:
            continue
        seen.add((ab, bb))
        va, vb = f.value(ab), f.value(bb)
        result = reference_atan2(f, va, vb) if name == "atan2" else reference_pow(f, va, vb)
        cases.append((ab, bb, result))
    return cases


def vectors() -> str:
    out = ["// Reference vectors of the elementary functions, generated by tools/references/elementary.py\n"
           "// with mpmath (charter §2.2, rank 1): do not edit, run the script; the CI's References job\n"
           "// checks that this file is what it writes. Each case is a bit pattern of the argument(s) and of\n"
           "// the correctly rounded result (to nearest, ties to even); a NaN result is written as the\n"
           "// quiet NaN 0x7ff8… / 0x7fc… and matches any NaN. Binary cases: atan2(y, x) and pow(x, y), the\n"
           "// arguments in that order.\n",
           "#pragma once\n\n#include <cstdint>\n\nnamespace lever::test::elementary_vectors {\n\n",
           "template <class U>\nstruct unary_case { U x, result; };\n",
           "template <class U>\nstruct binary_case { U first, second, result; };\n\n"]
    number = 1
    for name in NAMES:
        for f in FORMATS:
            suffix = "64" if f is BINARY64 else "32"
            if name in UNARY_NAMES:
                cases = unary_vectors(name, f, number)
                out.append(f"inline constexpr unary_case<{f.ctype}> {name}{suffix}[] = {{\n")
                out += [f"    {{{f.literal(x)}, {f.literal(r)}}},\n" for x, r in cases]
            else:
                cases = binary_vectors(name, f, number)
                out.append(f"inline constexpr binary_case<{f.ctype}> {name}{suffix}[] = {{\n")
                out += [f"    {{{f.literal(a)}, {f.literal(b)}, {f.literal(r)}}},\n" for a, b, r in cases]
            out.append("};\n\n")
            number += 1
    out.append("} // namespace lever::test::elementary_vectors\n")
    return "".join(out)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed files instead of writing them")
    parser.add_argument("--tables-only", action="store_true", help="write or check the tables only")
    args = parser.parse_args(argv)
    outputs = [(EXPONENTIAL_TABLES, exponential_tables), (TRIGONOMETRIC_TABLES, trigonometric_tables)]
    if not args.tables_only:
        outputs.append((VECTORS, vectors))
    status = 0
    for path, make in outputs:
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
