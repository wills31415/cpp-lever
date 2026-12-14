#!/usr/bin/env python3
# /// script
# requires-python = ">=3.11"
# dependencies = ["mpmath==1.4.1"]
# ///
"""Tables and reference vectors of the special functions (lever::erf, lever::lgamma…), computed
with mpmath, an independent arbitrary-precision implementation (charter §2.2, rank 1).

    uv run tools/references/special.py           write the files below
    uv run tools/references/special.py --check   regenerate in memory and compare with the
                                                 committed files (exit 1 if one differs); run by
                                                 the CI's References job

`uv run` reads the requirements above (inline script metadata, PEP 723): mpmath, pinned. The
helpers shared with the elementary functions (formats, exact rounding, counter-based streams) come
from tools/references/elementary.py, next to this file. Files:

    include/lever/notions/special_functions/detail/error_function_tables.hpp   constants and tables of erf, erfc and
                                                             their inverses
    include/lever/notions/special_functions/detail/gamma_tables.hpp            constants and tables of lgamma, tgamma
                                                             and digamma
    include/lever/notions/special_functions/detail/incomplete_gamma_tables.hpp constants, lgamma(1 + a) and Temme's
                                                             expansion (incomplete gamma and beta)
    include/lever/notions/special_functions/detail/bessel_tables.hpp           Debye's polynomials (I_ν)
    tests/special_functions/vectors.hpp                                reference vectors of the functions of
                                                             one argument, as bit patterns
    tests/special_functions/parametric_vectors.hpp                     reference vectors of the functions of
                                                             several arguments (incomplete gamma,
                                                             beta, I_ν)

Tables: every constant is the exact value rounded to nearest (even) in binary64; pairs (hi, lo) are
double-double values; each piecewise expansion is checked here against mpmath on its interval (the
bound is asserted before the table is written).

Vectors: the special functions are approximate, each with a published bound on its forward error
(charter §2.1), measured in ulps of the exact value v (Goldberg's ulp of a real number: 2^(e − p + 1)
for 2^e ≤ |v| < 2^(e+1), at least the least subnormal). For every argument x, the file holds the
correct rounding of f(x) and the range of results the bound accepts, as two counts of floating-point
numbers below and above it (0 and 0 for an exact case or an exceptional value): the tests then
compare bit patterns only. The bounds are those published in the headers:

    binary64   |y − v| < 0.51 ulp(v); for lgamma and digamma of a negative argument, or within 2^-58
               of v (near their zeros, the reflection formula is accurate in absolute value only);
               for lbeta, or within 2^-70 of v (near the curve B(a, b) = 1)
    binary32   |y − v| < (1/2 + 2^-28) ulp(v) (the binary64 result rounded once); plus the absolute
               term for lgamma and digamma of a negative argument and for lbeta

Each value is evaluated at 192 and at 384 bits; the two must give the same rounding and the same
range, otherwise the precision doubles. Exceptional values (poles, infinities, NaN, signed zeros)
follow Annex F of the C standard by rules written here, and the rules of the headers for the
functions it does not define. Points: a deterministic spread over each domain (piece boundaries of
the tables, the zeros of lgamma and digamma, subnormal arguments and results, overflow thresholds,
the switches between the regimes of the functions of several arguments, their far tails), chosen
with exact or correctly rounded operations only (charter R3: never the platform's libm), from
SplitMix64 of a fixed seed, a stream number and a counter.
"""

from __future__ import annotations

import argparse
import math
import sys
from fractions import Fraction
from pathlib import Path

from mpmath import mp, mpf

import elementary as ef
from elementary import BINARY32, BINARY64, Format, from_mpf, hexd, nearest, round_dyadic

ROOT = Path(__file__).resolve().parents[2]
ERROR_FUNCTION_TABLES = ROOT / "include" / "lever" / "notions" / "special_functions" / "detail" / "error_function_tables.hpp"
GAMMA_TABLES = ROOT / "include" / "lever" / "notions" / "special_functions" / "detail" / "gamma_tables.hpp"
INCOMPLETE_GAMMA_TABLES = ROOT / "include" / "lever" / "notions" / "special_functions" / "detail" / "incomplete_gamma_tables.hpp"
BESSEL_TABLES = ROOT / "include" / "lever" / "notions" / "special_functions" / "detail" / "bessel_tables.hpp"
VECTORS = ROOT / "tests" / "special_functions" / "vectors.hpp"
PARAMETRIC_VECTORS = ROOT / "tests" / "special_functions" / "parametric_vectors.hpp"
SEED = 0x4C45_5645_525F_5346            # fixed: "LEVER_SF"
GENERATOR = "tools/references/special.py"

mp.prec = 256
INF = math.inf
NAN = math.nan


class Stream(ef.Stream):
    """The counter-based streams of elementary.py, under this generator's seed."""

    def __init__(self, number: int) -> None:
        self.base = ef.splitmix64(SEED ^ (number << 48))
        self.counter = 0


def pow2(t) -> float:
    """2^t correctly rounded (mpmath), t any double: never the platform's libm (C pow)."""
    return ef.pow2(t)


def two(n: int) -> float:
    """2^n exactly, n an integer (ldexp scales; Python's float ** would call C pow)."""
    return math.ldexp(1.0, n)


def double_double(v) -> tuple[float, float]:
    hi = nearest(v)
    return hi, nearest(v - mpf(hi))


def table_header(what: str, use: str) -> str:
    return (f"// {what}, generated by\n// {GENERATOR} with mpmath (charter §2.2): do not edit, run the script; the\n"
            f"// CI's References job checks that this file is what it writes. {use}\n"
            "// Every double is the exact value rounded to nearest; a pair (hi, lo) is a double-double\n"
            "// value, hi + lo within 2^-106 of the exact value.\n"
            "#pragma once\n\nnamespace lever::special_functions::detail {\n\n")


def row(values) -> str:
    return "    {" + ", ".join(hexd(v) for v in values) + "},"


# ---- Error function -----------------------------------------------------------------------------

ERF_SMALL = 0.25                  # |x| < 1/4: series; beyond, erfc(x) = e^(−x²) F(x)
ERFC_SPLIT = 4.0                  # pieces of width 1/8 below 4, 1/2 beyond
ERFC_END = 28.0                   # erfc(x) < 2^-1100 beyond: 0
ERF_SMALL_TERMS = 10              # terms of the series (rest < 2^-66)
ERFC_DEGREE = 15                  # degree of Taylor's expansion of F on a piece
ERFINV_CENTRAL_DEGREE = 14
ERFINV_TAIL_DEGREE = 12
ERFINV_TAIL_CUTS = [None, 3.2, 4.5, 7.0, 12.0, 20.0, None]   # bounds in s = √w; the extreme ones computed


def erfc_pieces() -> list[tuple[float, float]]:
    """Centres and half-widths of the pieces of F, in the order of the table."""
    pieces = []
    x = ERF_SMALL
    while x < ERFC_SPLIT:
        pieces.append((x + 1 / 16, 1 / 16))
        x += 1 / 8
    while x < ERFC_END:
        pieces.append((x + 1 / 4, 1 / 4))
        x += 1 / 2
    return pieces


def erfc_factor(x):
    """F(x) = e^(x²) erfc(x), smooth and slowly varying (about 1/(x√π))."""
    return mp.exp(x * x) * mp.erfc(x)


def erfc_factor_taylor(c, degree: int) -> list:
    """Taylor's coefficients of F at c, from F' = 2xF − 2/√π: (k + 1) f_(k+1) = 2c f_k + 2 f_(k−1). The
    recurrence amplifies the error of f_0 by a factor e^(c²), up to 2^1131: it runs at 1700 bits."""
    with mp.workprec(1700):
        c = mpf(c)
        f = [erfc_factor(c)]
        f.append(2 * c * f[0] - 2 / mp.sqrt(mp.pi))
        for k in range(1, degree):
            f.append((2 * c * f[k] + 2 * f[k - 1]) / (k + 1))
        return [+v for v in f]


def erfc_inverse_exact(z):
    """erfc⁻¹(z), z in (0, 1), by Newton's method on log erfc (accurate for a subnormal z too)."""
    z = mpf(z)
    return mp.findroot(lambda x: mp.log(mp.erfc(x)) - mp.log(z), mp.sqrt(-mp.log(z)))


def erfc_inverse(z):
    z = mpf(z)
    if z < 1:
        return erfc_inverse_exact(z)
    if z == 1:
        return mpf(0)
    return -erfc_inverse_exact(2 - z)


def error_function_tables() -> str:
    out = [table_header("Constants and tables of erf, erfc, erf_inv and erfc_inv",
                        "Their use: <lever/notions/special_functions/error_function.hpp>.")]
    with mp.workprec(256):
        hi, lo = double_double(2 / mp.sqrt(mp.pi))
        out.append(f"inline constexpr double two_over_sqrt_pi_hi = {hexd(hi)};\n")
        out.append(f"inline constexpr double two_over_sqrt_pi_lo = {hexd(lo)};\n\n")
        out.append(f"// erf(x) = (2/√π) x (1 + x² Q(x²)) for |x| < {ERF_SMALL}: Q(u) = Σ q_n u^(n−1),\n")
        out.append("// q_n = (−1)^n / (n! (2n + 1)).\n")
        out.append("inline constexpr double erf_small_q[] = {\n")
        for n in range(1, ERF_SMALL_TERMS + 1):
            out.append(f"    {hexd(nearest(mpf((-1) ** n) / (mp.factorial(n) * (2 * n + 1))))},\n")
        out.append("};\n")
        out.append(f"inline constexpr double erf_small_q1_lo = {hexd(double_double(mpf(-1) / 3)[1])}; // −1/3 − q_1\n\n")
    pieces = erfc_pieces()
    out.append(f"inline constexpr int erfc_degree = {ERFC_DEGREE};\n")
    out.append(f"inline constexpr int erfc_fine_pieces = {sum(1 for c, _ in pieces if c < ERFC_SPLIT)};\n\n")
    out.append("// F(x) = e^(x²) erfc(x) by pieces: F(c + t) = Σ a_k t^k, the rest below 2^-66 relatively. Each row:\n")
    out.append("// a_0 (hi, lo), a_1 (hi, lo), a_2 … a_15. Pieces of width 1/8 from 1/4 to 4, then of width 1/2\n")
    out.append("// up to 28; c in the middle.\n")
    out.append("inline constexpr double erfc_table[][4 + erfc_degree - 1] = {\n")
    for c, half in pieces:
        a = erfc_factor_taylor(c, ERFC_DEGREE)
        with mp.workprec(256):
            worst = mpf(0)
            for step in range(-16, 17):
                t = mpf(half) * step / 16
                approx = sum(a[k] * t ** k for k in range(ERFC_DEGREE + 1))
                worst = max(worst, abs(approx / erfc_factor(mpf(c) + t) - 1))
            assert worst < mpf(2) ** -66, (c, worst)
            values = list(double_double(a[0])) + list(double_double(a[1])) + [nearest(v) for v in a[2:]]
        out.append(row(values) + f" // c = {c}\n")
    out.append("};\n\n")
    out.append(erf_inverse_tables())
    out.append("} // namespace lever::special_functions::detail\n")
    return "".join(out)


def erf_inverse_tables() -> str:
    """The initial approximation of erf⁻¹(y) = y P, within 2^-35: P(w) in the centre, P(√w) in the
    tails, w = −log((1 − y)(1 + y)) (Giles's variable), each polynomial fitted by Chebyshev's
    method in u in [−1, 1]."""
    out = []
    with mp.workprec(256):
        hi, lo = double_double(mp.sqrt(mp.pi) / 2)
    out.append(f"inline constexpr double half_sqrt_pi_hi = {hexd(hi)};\n")
    out.append(f"inline constexpr double half_sqrt_pi_lo = {hexd(lo)};\n\n")
    with mp.workprec(120):
        def central(u):
            w = (u + 1) * mpf(5) / 2
            y = mp.sqrt(-mp.expm1(-w))
            return mp.erfinv(y) / y if y != 0 else mp.sqrt(mp.pi) / 2
        coefficients, error = mp.chebyfit(central, [mpf(-1), mpf(1)], ERFINV_CENTRAL_DEGREE + 1, error=True)
        assert error < mpf(2) ** -34, error
        out.append("// erf⁻¹(y) = y P: in the centre, w in [0, 5], u = (w − 5/2)/(5/2); coefficients from the\n")
        out.append("// highest degree.\n")
        out.append("inline constexpr double erfinv_central[] = {\n")
        out += [f"    {hexd(nearest(c))},\n" for c in coefficients]
        out.append("};\n\n")

        def tail(s):
            q = mp.exp(-s * s)
            z = q / (1 + mp.sqrt(1 - q))
            return erfc_inverse_exact(z) / (1 - z)
        cuts = list(ERFINV_TAIL_CUTS)
        cuts[0] = mp.sqrt(5)
        cuts[-1] = mp.sqrt(mp.log(2) * 1075)
        out.append("// In the tails: s = √w in [√5, √(1075 ln 2)], six pieces [a, b], u = (s − m)/h.\n")
        out.append("inline constexpr double erfinv_tail_bounds[] = {")
        out.append(", ".join(hexd(nearest(mpf(c))) for c in cuts) + "};\n")
        out.append(f"inline constexpr double erfinv_tail[][{ERFINV_TAIL_DEGREE + 1}] = {{\n")
        for a, b in zip(cuts, cuts[1:]):
            a, b = mpf(nearest(mpf(a))), mpf(nearest(mpf(b)))
            mid, half = (a + b) / 2, (b - a) / 2
            coefficients, error = mp.chebyfit(lambda u: tail(mid + half * u), [mpf(-1), mpf(1)],
                                               ERFINV_TAIL_DEGREE + 1, error=True)
            assert error / abs(tail(a)) < mpf(2) ** -35, (a, b, error)
            out.append(row([nearest(c) for c in coefficients]) + "\n")
        out.append("};\n")
    return "".join(out)


# ---- Gamma function and digamma -----------------------------------------------------------------

LGAMMA_FIRST, LGAMMA_LAST = 4, 80        # pieces centred on c = k/8: [0.4375, 10.0625)
LGAMMA_DEGREE = 26
LGAMMA_WIDE = (8, 16)                    # the zeros 1 and 2: their pieces also cover their neighbours
STIRLING_TERMS = 10
DIGAMMA_ROOT_DEGREE = 24
DIGAMMA_ROOT_HALF_WIDTH = mpf(1) / 8
DIGAMMA_ASYMPTOTIC_FROM = 10
DIGAMMA_ASYMPTOTIC_TERMS = 14


def digamma_root():
    with mp.workprec(256):
        return mp.findroot(mp.digamma, mpf("1.4616321449683623"))


def gamma_tables() -> str:
    out = [table_header("Constants and tables of lgamma, tgamma and digamma",
                        "Their use: <lever/notions/special_functions/gamma.hpp>.")]
    with mp.workprec(256):
        for name, v in (("log_pi", mp.log(mp.pi)), ("half_log_two_pi", mp.log(2 * mp.pi) / 2)):
            hi, lo = double_double(v)
            out.append(f"inline constexpr double {name}_hi = {hexd(hi)};\ninline constexpr double {name}_lo = {hexd(lo)};\n")
        out.append("\n// Stirling's series: lgamma(x) = (x − 1/2) log x − x + log(2π)/2 + Σ B_2k / (2k (2k − 1) x^(2k−1)).\n")
        out.append("inline constexpr double stirling[] = {\n")
        for k in range(1, STIRLING_TERMS + 1):
            out.append(f"    {hexd(nearest(mp.bernoulli(2 * k) / (2 * k * (2 * k - 1))))},\n")
        out.append("};\n\n")
        out.append(f"inline constexpr int lgamma_first = {LGAMMA_FIRST};\n")
        out.append(f"inline constexpr int lgamma_degree = {LGAMMA_DEGREE};\n\n")
        out.append("// lgamma(c + t) = Σ a_k t^k for c = k/8, |t| ≤ 1/16, the rest below 2^-66 relatively: a_0 = lgamma(c),\n")
        out.append("// a_1 = ψ(c), a_k = ψ^(k−1)(c)/k!. Each row: a_0, a_1, a_2 (hi, lo each), a_3 … a_26. The centres 1\n")
        out.append("// and 2, zeros of lgamma, give a_0 = 0 exactly; their pieces extend to |t| ≤ 3/16 (k = 7 to 9\n")
        out.append("// and 15 to 17): near a zero, starting from a neighbouring centre would cancel a_0 against a_1 t\n")
        out.append("// and magnify the rounding errors.\n")
        out.append("inline constexpr double lgamma_table[][6 + lgamma_degree - 2] = {\n")
        for k in range(LGAMMA_FIRST, LGAMMA_LAST + 1):
            c = mpf(k) / 8
            a = [mp.loggamma(c), mp.digamma(c)] + [mp.polygamma(n - 1, c) / mp.factorial(n) for n in range(2, LGAMMA_DEGREE + 1)]
            half = mpf(3) / 16 if k in LGAMMA_WIDE else mpf(1) / 16
            worst = mpf(0)
            for step in range(-16, 17):
                t = half * step / 16
                exact = mp.loggamma(c + t)
                if exact != 0:
                    approx = sum(a[n] * t ** n for n in range(LGAMMA_DEGREE + 1))
                    worst = max(worst, abs(approx - exact) / abs(exact))
            assert worst < mpf(2) ** -66, (k, worst)
            values = list(double_double(a[0])) + list(double_double(a[1])) + list(double_double(a[2]))
            values += [nearest(v) for v in a[3:]]
            out.append(row(values) + f" // c = {k}/8\n")
        out.append("};\n\n")

        root = digamma_root()
        r1 = nearest(root)
        r2 = nearest(root - mpf(r1))
        r3 = nearest(root - mpf(r1) - mpf(r2))
        out.append("// x₀, the positive zero of ψ, in three parts.\n")
        out.append(f"inline constexpr double digamma_root_hi = {hexd(r1)};\n")
        out.append(f"inline constexpr double digamma_root_lo = {hexd(r2)};\n")
        out.append(f"inline constexpr double digamma_root_lo2 = {hexd(r3)};\n\n")
        gamma_hi, gamma_lo = double_double(mp.euler)
        out.append("// Euler's constant γ = −ψ(1).\n")
        out.append(f"inline constexpr double euler_gamma_hi = {hexd(gamma_hi)};\n")
        out.append(f"inline constexpr double euler_gamma_lo = {hexd(gamma_lo)};\n\n")
        c = [None] + [mp.polygamma(k, root) / mp.factorial(k) for k in range(1, DIGAMMA_ROOT_DEGREE + 1)]
        worst = mpf(0)
        for step in range(-32, 33):
            t = DIGAMMA_ROOT_HALF_WIDTH * step / 32
            if t == 0:
                continue
            exact = mp.digamma(root + t)
            approx = sum(c[k] * t ** k for k in range(1, DIGAMMA_ROOT_DEGREE + 1))
            worst = max(worst, abs(approx - exact) / abs(exact))
        assert worst < mpf(2) ** -66, worst
        out.append(f"inline constexpr int digamma_root_degree = {DIGAMMA_ROOT_DEGREE};\n")
        out.append(f"inline constexpr double digamma_root_half_width = {hexd(float(DIGAMMA_ROOT_HALF_WIDTH))};\n")
        out.append("// ψ(x₀ + t) = Σ c_k t^k, |t| ≤ 1/8 (the rest below 2^-66 relatively): c_1, c_2 in double-double\n")
        out.append("// (hi, lo), then c_3 … c_24.\n")
        values = list(double_double(c[1])) + list(double_double(c[2])) + [nearest(v) for v in c[3:]]
        out.append("inline constexpr double digamma_root_taylor[] = {\n")
        out += [f"    {hexd(v)},\n" for v in values]
        out.append("};\n\n")
        y = mpf(DIGAMMA_ASYMPTOTIC_FROM)
        k = DIGAMMA_ASYMPTOTIC_TERMS + 1
        rest = abs(mp.bernoulli(2 * k) / (2 * k) / y ** (2 * k)) / mp.digamma(y)
        assert rest < mpf(2) ** -66, rest
        out.append(f"inline constexpr double digamma_asymptotic_from = {hexd(float(y))};\n")
        out.append("// B_2k / (2k), k = 1 …: ψ(y) = log y − 1/(2y) − Σ c_k y^(−2k) for y ≥ 10 (the rest below 2^-66\n")
        out.append("// relatively).\n")
        out.append("inline constexpr double digamma_asymptotic[] = {\n")
        out += [f"    {hexd(nearest(mp.bernoulli(2 * j) / (2 * j)))},\n" for j in range(1, DIGAMMA_ASYMPTOTIC_TERMS + 1)]
        out.append("};\n\n} // namespace lever::special_functions::detail\n")
    return "".join(out)


# ---- Incomplete gamma: Temme's uniform expansion and lgamma(1 + a) ------------------------------

TEMME_FROM = 50                   # a ≥ 50 and |η| ≤ 1
TEMME_ETA = 1
TEMME_TERMS = 12                  # c_0 … c_12 (rest below 2^-78 measured, a ≥ 50)
TEMME_SERIES_DEGREE = 60          # degree of the exact series in η
LGAMMA1P_TERMS = 40               # lgamma(1 + a) = Σ_{k≥1} l_k a^k, 0 < a ≤ 1/4


def _series_mul(a: list, b: list, n: int) -> list:
    r = [Fraction(0)] * (n + 1)
    for i, x in enumerate(a[:n + 1]):
        if x:
            for j, y in enumerate(b[:n + 1 - i]):
                r[i + j] += x * y
    return r


def _series_inv(a: list, n: int) -> list:
    r = [Fraction(0)] * (n + 1)
    r[0] = 1 / a[0]
    for k in range(1, n + 1):
        r[k] = -sum(a[j] * r[k - j] for j in range(1, min(k, len(a) - 1) + 1)) / a[0]
    return r


def temme_coefficients() -> list:
    """c_k(η) = Σ_n d_kn η^n, in exact rationals (DLMF 8.12.8 to 8.12.10)."""
    m_degree = TEMME_SERIES_DEGREE
    # η = μ √(2 f(μ)/μ²), μ = λ − 1, f(μ) = μ − ln(1 + μ): the series g(μ)/μ, then the reversion
    # μ = η m(η).
    h = [Fraction(2 * (-1) ** j, j) for j in range(2, m_degree + 3)]
    gm = [Fraction(0)] * (m_degree + 1)
    gm[0] = Fraction(1)
    for k in range(1, m_degree + 1):
        gm[k] = (h[k] - sum(gm[j] * gm[k - j] for j in range(1, k))) / 2
    m = [Fraction(1)] + [Fraction(0)] * m_degree
    for _ in range(m_degree + 1):
        mu = [Fraction(0)] + m[:m_degree]
        comp = [Fraction(0)] * (m_degree + 1)
        power = [Fraction(1)] + [Fraction(0)] * m_degree
        for k in range(m_degree + 1):
            if gm[k]:
                for i in range(m_degree + 1):
                    comp[i] += gm[k] * power[i]
            power = _series_mul(power, mu, m_degree)
        new = _series_inv(comp, m_degree)
        if new == m:
            break
        m = new
    # g_k: Γ(z) ~ e^(−z) z^z √(2π/z) Σ g_k z^(−k), Σ g_k t^k = exp(Σ_j B_2j t^(2j−1) / (2j (2j − 1))).
    terms = TEMME_TERMS
    st = [Fraction(0)] * (terms + 1)
    for j in range(1, terms // 2 + 2):
        if 2 * j - 1 <= terms:
            num, den = mp.bernfrac(2 * j)
            st[2 * j - 1] = Fraction(int(num), int(den)) / (2 * j * (2 * j - 1))
    g = [Fraction(1)] + [Fraction(0)] * terms
    ds = [(k + 1) * st[k + 1] for k in range(terms)]
    for k in range(1, terms + 1):
        g[k] = sum(ds[j] * g[k - 1 - j] for j in range(k)) / k
    im = _series_inv(m, m_degree)
    c = [[im[k + 1] for k in range(m_degree)]]                 # c_0 = (1/m − 1)/η
    for k in range(1, terms + 1):
        prev = c[-1]
        d = [(i + 1) * prev[i + 1] for i in range(len(prev) - 1)]
        num = [d[i] + (-1) ** k * g[k] * im[i] for i in range(len(d))]
        assert num[0] == 0, k
        c.append(num[1:])
    return c


def fraction_value(v: Fraction):
    return mpf(v.numerator) / v.denominator


def incomplete_gamma_tables() -> str:
    out = [table_header("Constants and tables of the incomplete gamma and beta functions and of Loader's\n// decomposition",
                        "Their use: <lever/notions/special_functions/incomplete_gamma.hpp>, <lever/notions/special_functions/beta.hpp>,\n// <lever/notions/special_functions/detail/loader.hpp>.")]
    with mp.workprec(256):
        for name, v in (("one_twelfth", mpf(1) / 12), ("inv_sqrt_two_pi", 1 / mp.sqrt(2 * mp.pi)),
                        ("inv_sqrt_pi", 1 / mp.sqrt(mp.pi)), ("sqrt_two", mp.sqrt(2))):
            hi, lo = double_double(v)
            out.append(f"inline constexpr double {name}_hi = {hexd(hi)};\ninline constexpr double {name}_lo = {hexd(lo)};\n")
        # lgamma(1 + a) = −γ a + Σ_{k≥2} (−1)^k ζ(k) a^k / k
        coefficients = [-mp.euler] + [(-1) ** k * mp.zeta(k) / k for k in range(2, LGAMMA1P_TERMS + 1)]
        for a in (mpf(1) / 4, mpf(1) / 1000, mpf(10) ** -30):
            approx = sum(cf * a ** (k + 1) for k, cf in enumerate(coefficients))
            assert abs(approx - mp.loggamma(1 + a)) / abs(mp.loggamma(1 + a)) < mpf(2) ** -70, a
        out.append("\n// lgamma(1 + a) = Σ_{k≥1} l_k a^k for 0 < a ≤ 1/4 (the rest below 2^-70 relatively),\n")
        out.append("// l_1 = −γ, l_k = (−1)^k ζ(k)/k; in double-double (hi, lo).\n")
        out.append(f"inline constexpr double lgamma1p_series[{LGAMMA1P_TERMS}][2] = {{\n")
        for cf in coefficients:
            out.append(row(double_double(cf)) + "\n")
        out.append("};\n\n")
        c = temme_coefficients()
        degrees = []
        for k, ck in enumerate(c):
            # the degree: the rest Σ_{n>N} |d_kn| (|η| ≤ 1) · a^-k below 2^-74 for a ≥ TEMME_FROM
            factor = mpf(TEMME_FROM) ** -k
            n = len(ck) - 1
            tail = 0
            while n > 0 and (tail + abs(fraction_value(ck[n]))) * factor < mpf(2) ** -74:
                tail += abs(fraction_value(ck[n]))
                n -= 1
            assert n < len(ck) - 1 or k == 0, (k, n)
            degrees.append(n)
        width = max(degrees) + 1
        out.append(f"inline constexpr double temme_from = {hexd(float(TEMME_FROM))};\n")
        out.append(f"inline constexpr double temme_eta = {hexd(float(TEMME_ETA))};\n")
        out.append(f"inline constexpr int temme_terms = {TEMME_TERMS + 1};\n")
        out.append(f"inline constexpr int temme_width = {width};\n")
        out.append("// Temme's uniform expansion (DLMF 8.12):\n")
        out.append("//     Q(a, x) = erfc(η √(a/2))/2 + e^(−aη²/2) / √(2πa) Σ_k c_k(η) a^(−k),\n")
        out.append("//     η = sign(λ − 1) √(2 (λ − 1 − log λ)), λ = x/a,\n")
        out.append("// c_k(η) = Σ_n d_kn η^n (exact rationals, rounded), truncated for |η| ≤ 1, a ≥ 50 (the rest\n")
        out.append("// below 2^-74). The degrees by k, then d_0n in double-double and d_kn (k ≥ 1).\n")
        out.append("inline constexpr int temme_degree[] = {" + ", ".join(str(d) for d in degrees) + "};\n")
        out.append(f"inline constexpr double temme_c0[{degrees[0] + 1}][2] = {{\n")
        for v in c[0][:degrees[0] + 1]:
            out.append(row(double_double(fraction_value(v))) + "\n")
        out.append("};\n")
        out.append(f"inline constexpr double temme_c[{TEMME_TERMS}][{width}] = {{\n")
        for k in range(1, TEMME_TERMS + 1):
            values = [nearest(fraction_value(v)) for v in c[k][:degrees[k] + 1]] + [0.0] * (width - degrees[k] - 1)
            out.append(row(values) + "\n")
        out.append("};\n\n} // namespace lever::special_functions::detail\n")
    return "".join(out)


# ---- Modified Bessel function I_ν: Debye's uniform expansion (DLMF 10.41.3), ν ≥ BESSEL_DEBYE_FROM --

BESSEL_DEBYE_FROM = 50
BESSEL_DEBYE_TERMS = 28           # u_0 … u_27 (the rest below 2^-112, checked, ν ≥ 50)
BESSEL_HANKEL_FROM = 60           # Hankel's expansion for x ≥ max(60, ν²/2), ν < 50


def debye_polynomials(count: int) -> list[dict]:
    """u_k(t), DLMF 10.41.10: u_(k+1) = ½ t²(1 − t²) u_k' + ⅛ ∫₀ᵗ (1 − 5s²) u_k(s) ds, in rationals."""

    def derivative(q: dict) -> dict:
        return {e - 1: c * e for e, c in q.items() if e > 0}

    def multiply(a: dict, b: dict) -> dict:
        r: dict = {}
        for e1, c1 in a.items():
            for e2, c2 in b.items():
                r[e1 + e2] = r.get(e1 + e2, 0) + c1 * c2
        return r

    u = [{0: Fraction(1)}]
    while len(u) < count + 1:
        r = multiply({2: Fraction(1, 2), 4: Fraction(-1, 2)}, derivative(u[-1]))
        for e, c in multiply({0: Fraction(1), 2: Fraction(-5)}, u[-1]).items():
            r[e + 1] = r.get(e + 1, 0) + c / (e + 1) / 8
        u.append({e: c for e, c in r.items() if c != 0})
    return u


def bessel_tables() -> str:
    u = debye_polynomials(BESSEL_DEBYE_TERMS)
    with mp.workprec(256):
        worst = max(abs(sum(fraction_value(c) * mpf(t) ** e for e, c in u[BESSEL_DEBYE_TERMS].items()))
                    for t in [i / mpf(400) for i in range(401)])
        rest = worst / mpf(BESSEL_DEBYE_FROM) ** BESSEL_DEBYE_TERMS
        assert rest < mpf(2) ** -112, rest
        out = [table_header("Tables of the modified Bessel function I_ν", "Their use: <lever/notions/special_functions/bessel.hpp>."),
               f"inline constexpr double bessel_debye_from = {BESSEL_DEBYE_FROM};\n",
               f"inline constexpr int bessel_debye_terms = {BESSEL_DEBYE_TERMS};\n",
               f"inline constexpr double bessel_hankel_from = {BESSEL_HANKEL_FROM};\n\n",
               "// Debye's polynomials u_k(t) = Σ_j c_kj t^(k + 2j), j = 0 … k, k = 0 … terms − 1: c_kj (hi, lo)\n",
               "// at k(k + 1)/2 + j. The rest after u_(terms − 1) is below 2^-112 for ν ≥ 50.\n",
               "inline constexpr double bessel_debye[][2] = {\n"]
        for k in range(BESSEL_DEBYE_TERMS):
            for j in range(k + 1):
                c = u[k].get(k + 2 * j, 0)
                out.append(row(double_double(fraction_value(c)) if c != 0 else (0.0, 0.0)) + "\n")
        out.append("};\n\n} // namespace lever::special_functions::detail\n")
    return "".join(out)


# ---- Accepted results -----------------------------------------------------------------------------
#
# A result y is accepted when |y − v| < tolerance, the bound of the function: a range of consecutive
# floating-point numbers, found on the ordered keys of the patterns (−0 just below +0), so that the
# tests compare integers only.

DOUBLE_BOUND = Fraction(51, 100)                   # ulps of v
FLOAT_BOUND = Fraction(1, 2) + Fraction(1, 2 ** 28)
NEAR_ZEROS = Fraction(1, 2 ** 58)                  # absolutely: lgamma and digamma of x < 0


def key(f: Format, pattern: int) -> int:
    magnitude = pattern & (f.sign - 1)
    return -magnitude - 1 if pattern & f.sign else magnitude


def pattern_of(f: Format, k: int) -> int:
    return k if k >= 0 else f.sign | (-k - 1)


def key_value(f: Format, k: int) -> Fraction:
    return Fraction(f.value(pattern_of(f, k)))


def first_above(f: Format, w: Fraction) -> int:
    """The least key of a finite number > w, −(largest finite) < w < largest finite."""
    lo, hi = -f.infinity, f.infinity - 1           # the keys of −(largest finite) and +(largest finite)
    while lo < hi:
        mid = (lo + hi) // 2
        if key_value(f, mid) > w:
            hi = mid
        else:
            lo = mid + 1
    return lo


def last_below(f: Format, w: Fraction) -> int:
    """The greatest key of a finite number < w, −(largest finite) < w < largest finite."""
    lo, hi = -f.infinity, f.infinity - 1
    while lo < hi:
        mid = (lo + hi + 1) // 2
        if key_value(f, mid) < w:
            lo = mid
        else:
            hi = mid - 1
    return lo


def ulp_of(f: Format, v: Fraction) -> Fraction:
    """Goldberg's ulp of the real v ≠ 0: 2^(max(e, emin) − p + 1), 2^e ≤ |v| < 2^(e+1)."""
    a = abs(v)
    e = a.numerator.bit_length() - a.denominator.bit_length()
    if Fraction(2) ** e > a:
        e -= 1
    return Fraction(2) ** (max(e, f.emin) - f.precision + 1)


def accepted(f: Format, v, absolute: Fraction | None) -> tuple[int, int, int]:
    """(the correct rounding of v, how many numbers below and above it the bound accepts)."""
    man, exp = from_mpf(v)
    r = round_dyadic(f, man, exp)[0]
    if abs(man).bit_length() + exp > f.emax + 2:   # |v| ≥ 2^(emax + 2): ±∞ and nothing else
        return r, 0, 0
    if abs(man).bit_length() + exp < f.emin - f.precision - 1 and absolute is None:
        return r, 0, 0                             # |v| < 2^(emin − p − 1): ±0 and nothing else
    exact = Fraction(man) * Fraction(2) ** exp
    tolerance = (DOUBLE_BOUND if f is BINARY64 else FLOAT_BOUND) * ulp_of(f, exact)
    if absolute is not None:                       # binary64: either bound; binary32: the sum (derived)
        tolerance = max(tolerance, absolute) if f is BINARY64 else tolerance + absolute
    largest = Fraction(f.value(f.infinity - 1))
    if r & (f.sign - 1) == f.infinity:             # beyond the overflow threshold: ±∞, or ±largest if near
        near = abs(exact) - largest < tolerance
        return r, (1 if near and exact > 0 else 0), (1 if near and exact < 0 else 0)
    low = first_above(f, exact - tolerance) if exact - tolerance > -largest else -f.infinity
    high = last_below(f, exact + tolerance) if exact + tolerance < largest else f.infinity - 1
    # A zero result has the sign of v, unless the accepted range crosses zero.
    if exact > 0 and low == key(f, f.sign):
        low = 0
    if exact < 0 and high == 0:
        high = key(f, f.sign)
    k = key(f, r)
    assert low <= k <= high, (v, r, low, high)
    return r, k - low, high - k


def reference(f: Format, evaluate, args: tuple, absolute: Fraction | None) -> tuple[int, int, int]:
    """accepted() of evaluate(*args) at P and 2P bits: both must agree, otherwise P doubles."""
    precision = 192
    while precision <= 6144:
        results = []
        for p in (precision, 2 * precision):
            with mp.workprec(p):
                results.append(accepted(f, evaluate(*[mpf(a) for a in args]), absolute))
        if results[0] == results[1]:
            return results[1]
        precision *= 2
    raise ValueError(f"undecided at 6144 bits: {args}")


# ---- The functions and their exceptional values ---------------------------------------------------

def is_integer(x: float) -> bool:
    return math.isfinite(x) and x == math.floor(x)


def negative(x: float) -> bool:
    return math.copysign(1.0, x) < 0


def log_abs_gamma(x):
    return mp.re(mp.loggamma(x))                   # log |Γ(x)|, real for x < 0 too


def erf_inverse(y):
    if abs(y) < mpf(1) / 2:
        return mp.erfinv(y)
    v = erfc_inverse_exact(1 - abs(y))             # 1 − |y| exact
    return v if y > 0 else -v


FUNCTIONS = {
    "erf": mp.erf,
    "erfc": mp.erfc,
    "erf_inv": erf_inverse,
    "erfc_inv": erfc_inverse,
    "lgamma": log_abs_gamma,
    "tgamma": mp.gamma,
    "digamma": mp.digamma,
}


def special(f: Format, name: str, x: float):
    """The result given by a rule (Annex F of C; a float, NaN included), or None: computed."""
    if math.isnan(x):
        return NAN
    beyond = 2 * mpf(f.value(f.infinity - 1))      # every value above rounds to +∞
    # Beyond 40, erfc(x) < 2^-2300: erf rounds to ±1, erfc to +0 or 2, and nothing else lies within
    # the bound (mpmath overflows on the largest arguments).
    if name == "erf":
        if x == 0 or abs(x) >= 40:
            return x if x == 0 else math.copysign(1.0, x)
    elif name == "erfc":
        if abs(x) >= 40:
            return 0.0 if x > 0 else 2.0
    elif name == "erf_inv":
        if abs(x) > 1:
            return NAN
        if abs(x) == 1:
            return math.copysign(INF, x)
        if x == 0:
            return x
    elif name == "erfc_inv":
        if x < 0 or x > 2:
            return NAN
        if x == 0:
            return INF
        if x == 2:
            return -INF
        if x == 1:
            return 0.0
    elif name == "lgamma":
        if math.isinf(x) or x == 0 or (x < 0 and is_integer(x)):
            return INF
        if x in (1.0, 2.0):
            return 0.0
        if x > 0 and log_abs_gamma(mpf(x)) > beyond:
            return INF
    elif name == "tgamma":
        if x == INF:
            return INF
        if x == -INF or (x < 0 and is_integer(x)):
            return NAN
        if x == 0:
            return -INF if negative(x) else INF
        if x > 0 and mp.gamma(mpf(x)) > beyond:
            return INF
    elif name == "digamma":
        if x == INF:
            return INF
        if x == -INF or (x < 0 and is_integer(x)):
            return NAN
        if x == 0:
            return INF if negative(x) else -INF
    else:
        raise ValueError(name)
    return None


def case(f: Format, name: str, x: float) -> tuple[int, int, int, int]:
    """(x, the correct rounding of f(x), how many numbers below and above it are accepted)."""
    xb = f.bits(x) if not math.isnan(x) else f.nan
    rule = special(f, name, x)
    if rule is not None:
        return xb, (f.nan if math.isnan(rule) else f.bits(rule)), 0, 0
    absolute = NEAR_ZEROS if name in ("lgamma", "digamma") and x < 0 else None
    return (xb,) + reference(f, FUNCTIONS[name], (x,), absolute)


# ---- Points ---------------------------------------------------------------------------------------

def neighbours(f: Format, x: float) -> list[float]:
    return ef.neighbours(f, x)


def zeros(function, starts) -> list:
    with mp.workprec(256):
        return [mp.findroot(function, mpf(start)) for start in starts]


def near_zeros(f: Format, roots) -> list[float]:
    """Each root rounded, its neighbours, and points 2^-20 to 2^-45 away (2^-10 to 2^-20 in binary32)."""
    xs = []
    for root in roots:
        base = f.value(round_dyadic(f, *from_mpf(root))[0])
        xs += neighbours(f, base)
        for e in ((20, 30, 40, 45) if f is BINARY64 else (10, 14, 17, 20)):
            xs += [base + two(-e), base - two(-e)]
    return xs


def edges(f: Format) -> list[float]:
    tiny = f.value(1)
    smallest_normal = two(f.emin)
    largest = f.value(f.infinity - 1)
    values = [0.0, tiny, smallest_normal, largest, 1.0, 0.5, 2.0, INF, NAN]
    return values + [-v for v in values if not math.isnan(v)]


def points(name: str, f: Format, s: Stream) -> list[float]:
    """The deterministic spread of the arguments of a function in a format."""
    double = f is BINARY64
    count = (lambda k: k) if double else (lambda k: k * 2 // 5)
    xs: list = []
    if name == "erf":
        xs += [s.log_uniform(-40 if double else -20, -1) for _ in range(count(300))]
        xs += [s.uniform(-6, 6) for _ in range(count(700))]
        for c, half in erfc_pieces()[:46:3]:                     # piece boundaries
            for b in (c - half, c + half):
                xs += neighbours(f, b) + [-b]
        xs += [-f.value(1), 1e-300 if double else 1e-40, 5.9, 6.0, math.nextafter(0.25, 0)]
    elif name == "erfc":
        xs += [s.uniform(-6, 28) for _ in range(count(700))]
        xs += [s.uniform(26, 27.3) if double else s.uniform(9.0, 10.05) for _ in range(count(150))]   # subnormal results
        xs += [s.uniform(-0.5, 0.5) for _ in range(count(150))]
        xs += [s.log_uniform(-40 if double else -20, -1) for _ in range(count(150))]
        for c, half in erfc_pieces()[::3]:
            for b in (c - half, c + half):
                xs += neighbours(f, b)
        xs += [-6.0, -5.9, 0.25, -0.25, 27.0, 27.2, 27.3, 28.0, 30.0, 1e300]
    elif name == "erf_inv":
        xs += [s.uniform(-1, 1) for _ in range(count(700))]
        xs += [s.sign() * (1 - two(-k)) for k in range(1, 54 if double else 25)]
        xs += [s.log_uniform(-60 if double else -30, -1) for _ in range(count(150))]
        xs += [0.5, -0.5, math.nextafter(0.5, 1), math.nextafter(0.5, 0), 1e-300 if double else 1e-40, 1.5, -INF]
    elif name == "erfc_inv":
        xs += [s.uniform(0, 2) for _ in range(count(400))]
        xs += [pow2(-s.uniform(1, 1074 if double else 149)) for _ in range(count(400))]
        xs += [2 - two(-k) for k in range(1, 53 if double else 24)]
        xs += [0.5, 1.5, math.nextafter(2.0, 0), math.nextafter(1.0, 0), math.nextafter(1.0, 2), -0.5, 2.5]
    elif name == "lgamma":
        xs += [pow2(s.uniform(-60, 1000) if double else s.uniform(-30, 120)) for _ in range(count(500))]
        xs += [s.uniform(0, 12) for _ in range(count(600))]
        for base in (1.0, 2.0):
            xs += [base + s.sign() * pow2(-s.uniform(1, 52 if double else 23)) for _ in range(count(80))]
        for k in range(LGAMMA_FIRST, LGAMMA_LAST + 1, 3):     # piece boundaries
            xs += neighbours(f, (k + 0.5) / 8)
        xs += [1e-300 if double else 1e-40, 1.5, 2.5, 10.0625, 1e300 if double else 1e30, 3.0, 4.0]
        xs += [float.fromhex("0x1.754d9278b51a7p+1014"), float.fromhex("0x1.754d9278b51a8p+1014")] if double else []
        while sum(1 for x in xs if x < 0) < count(500):        # negative arguments
            x = s.uniform(-30, 0)
            if x != math.floor(x):
                xs.append(x)
        xs += [-pow2(s.uniform(-60, 50) if double else s.uniform(-30, 20)) for _ in range(count(150))]
        roots = zeros(lambda t: log_abs_gamma(t), (-2.457, -2.747, -3.143, -3.955, -4.039, -4.999, -5.0001, -6.0001, -9.0001))
        xs += near_zeros(f, roots)
        xs += [-0.5, -1.5, -2.5, -1e-300 if double else -1e-40, -two(51) - 0.5 if double else -two(22) - 0.5]
    elif name == "tgamma":
        top = 171.62 if double else 35.04
        xs += [s.uniform(0, top) for _ in range(count(600))]
        xs += [pow2(s.uniform(-60, 0) if double else s.uniform(-30, 0)) for _ in range(count(150))]
        xs += [float(n) for n in range(1, 172 if double else 36, 1 if double else 1)]
        xs += [n + 0.5 for n in range(0, 170 if double else 34, 3)]
        bottom = -184 if double else -40
        while sum(1 for x in xs if x < 0) < count(400):
            x = s.uniform(bottom, 0)
            if x != math.floor(x):
                xs.append(x)
        for n in range(1, -bottom, 7):                           # near the poles
            xs += [-n + pow2(-s.uniform(1, 40 if double else 20)), -n - pow2(-s.uniform(1, 40 if double else 20))]
        xs += [float.fromhex("0x1.5d38bf87a0771p-3"), float.fromhex("0x1.573fae561f647p+7"),
               float.fromhex("0x1.573fae561f648p+7"), -0.5, -1.5, 0.5, 1e-300 if double else 1e-40, -1e-300 if double else -1e-40]
    elif name == "digamma":
        root = digamma_root()
        r = f.value(round_dyadic(f, *from_mpf(root))[0])
        xs += [s.uniform(0, 30) for _ in range(count(400))]
        xs += [pow2(s.uniform(-1000, 1000) if double else s.uniform(-120, 120)) for _ in range(count(200))]
        xs += [r + s.uniform(-0.2, 0.2) for _ in range(count(100))]
        xs += [r * (1 + s.sign() * pow2(-s.uniform(10, 53 if double else 24))) for _ in range(count(50))]
        xs += neighbours(f, r) + neighbours(f, 10.0) + [1.0, 2.0, 0.5, 1e-300 if double else 1e-40]
        while sum(1 for x in xs if x < 0) < count(500):
            x = s.uniform(-30, 0)
            if x != math.floor(x):
                xs.append(x)
        xs += [-pow2(s.uniform(-60, 50) if double else s.uniform(-30, 20)) for _ in range(count(150))]
        xs += near_zeros(f, zeros(mp.digamma, (-0.5, -1.6, -2.6, -3.6, -9.7)))
        xs += [-1e-300 if double else -1e-40, -two(51) - 0.5 if double else -two(22) - 0.5]
    else:
        raise ValueError(name)
    return xs + edges(f)


NAMES = ("erf", "erfc", "erf_inv", "erfc_inv", "lgamma", "tgamma", "digamma")


def vectors_of(name: str, f: Format, number: int) -> list[tuple[int, int, int, int]]:
    s = Stream(number)
    seen, cases = set(), []
    for x in points(name, f, s):
        x = f.narrow(x)
        b = f.bits(x) if not math.isnan(x) else f.nan
        if b in seen:
            continue
        seen.add(b)
        cases.append(case(f, name, f.value(b)))
    return cases


def vectors() -> str:
    out = ["// Reference vectors of the special functions, generated by tools/references/special.py with\n"
           "// mpmath (charter §2.2, rank 1): do not edit, run the script; the CI's References job checks that\n"
           "// this file is what it writes. Each case: the bit pattern of the argument, of the correct rounding\n"
           "// of the result (a NaN is written as the quiet NaN 0x7ff8… / 0x7fc… and matches any NaN), and how\n"
           "// many floating-point numbers below and above it the published bound of the function accepts (0\n"
           "// and 0 for an exact case or an exceptional value, where the result must have these bits).\n",
           "#pragma once\n\n#include <cstdint>\n\nnamespace lever::test::special_vectors {\n\n",
           "template <class U>\nstruct bounded_case {\n    U x, rounded;\n    std::int64_t below, above;\n};\n\n"]
    number = 1
    for name in NAMES:
        for f in (BINARY64, BINARY32):
            suffix = "64" if f is BINARY64 else "32"
            out.append(f"inline constexpr bounded_case<{f.ctype}> {name}{suffix}[] = {{\n")
            out += [f"    {{{f.literal(x)}, {f.literal(r)}, {below}, {above}}},\n"
                    for x, r, below, above in vectors_of(name, f, number)]
            out.append("};\n\n")
            number += 1
    out.append("} // namespace lever::test::special_vectors\n")
    return "".join(out)


# ---- Functions of several arguments: incomplete gamma, beta, Bessel -------------------------------
#
# The exact values are computed with mpmath at the working precision of reference(), P and 2P bits,
# which must agree: series and continued fractions summed to that precision (the incomplete gamma and
# beta functions, where mpmath's gammainc and betainc fail to converge or take minutes for large
# parameters), loggamma for the beta function, besseli for I_ν. The inverses are solved here by
# Newton's method on the logarithm of the side asked for, to the working precision.

_igamma_cache: dict = {}


def igamma_pair(a, x):
    """(P(a, x), Q(a, x)): the series of P for x < a + 1, Legendre's continued fraction of Q otherwise
    (Lentz), the other side 1 minus it; each summed until its terms fall below 2^-(P + 16) of the sum.
    (mpmath's gammainc does not converge for a of the order of 10^6.)"""
    key = (mp.prec, a, x)
    if key in _igamma_cache:
        return _igamma_cache[key]
    eps = mpf(2) ** -(mp.prec + 16)
    if x < a + 1:
        term = total = mpf(1)
        n = 1
        while True:
            term *= x / (a + n)
            total += term
            if term < total * eps:
                break
            n += 1
        p = mp.exp(a * mp.log(x) - x - mp.loggamma(a + 1)) * total
        result = (p, 1 - p)
    else:
        f = c = x + 1 - a
        d = mpf(0)
        n = 1
        while True:
            an = -n * (n - a)
            bn = x + 2 * n + 1 - a
            d = 1 / (bn + an * d)
            c = bn + an / c
            delta = c * d
            f *= delta
            if abs(delta - 1) < eps:
                break
            n += 1
        q = mp.exp(a * mp.log(x) - x - mp.loggamma(a)) / f
        result = (1 - q, q)
    _igamma_cache[key] = result
    return result


def gamma_p_exact(a, x):
    return igamma_pair(a, x)[0]


def gamma_q_exact(a, x):
    return igamma_pair(a, x)[1]


def gamma_inverse_exact(a, t, upper: bool):
    """The x with P(a, x) = t (Q(a, x) = t when upper): a bracket and a bisection in u = log x, then
    Newton's method (d log F/du = ± x f(x)/F, f the density)."""
    lt = mp.log(t)
    sign = -1 if upper else 1                       # log P increases with u, log Q decreases

    def side(u):
        x = mp.exp(u)
        return gamma_q_exact(a, x) if upper else gamma_p_exact(a, x)

    def residual(u):                                # > 0: x too large
        v = side(u)
        if v > 0:
            return sign * (mp.log(v) - lt)
        return mpf(10) ** 9 if upper else -mpf(10) ** 9

    # The start: P ≈ xᵃ/Γ(a + 1) in the lower tail, Q ≈ e^(−x) x^(a−1)/Γ(a) in the upper one.
    u0 = (lt + mp.loggamma(a + 1)) / a if not upper else mp.log(max(a, mpf(1)) - lt)
    lo, hi, width = u0 - 1, u0 + 1, mpf(2)
    while residual(lo) > 0:
        lo -= width
        width *= 2
    width = mpf(2)
    while residual(hi) < 0:
        hi += width
        width *= 2
    while hi - lo > mpf(2) ** -8:
        mid = (lo + hi) / 2
        if residual(mid) > 0:
            hi = mid
        else:
            lo = mid
    u = (lo + hi) / 2
    for _ in range(100):
        x = mp.exp(u)
        v = side(u)
        density = mp.exp(a * mp.log(x) - x - mp.loggamma(a))     # x f(x)
        step = (mp.log(v) - lt) / (sign * density / v)
        u -= step
        # The residual carries the rounding errors of the working precision, magnified by 1/slope
        # (up to 2^30 here): the iteration stops at 2^-(P − 40) relatively, far beyond the 2^-60 that
        # decide a rounding, and reference() checks the result at 2P.
        if abs(step) < mpf(2) ** -(mp.prec - 40) * max(1, abs(u)):
            return mp.exp(u)
    raise ValueError(f"gamma inverse: no convergence at {a}, {t}")


def log_beta_exact(a, b):
    """lgamma(a) + lgamma(b) − lgamma(a + b), the terms computed with as many more bits as their
    magnitude has: they cancel (lgamma(2^1024) is about 2^1033, and log B(2^1024, 2) about −1420; at
    the working precision alone, P and 2P bits would agree on a meaningless 0)."""
    extra = int(mp.log(abs(mp.loggamma(a + b)) + 1, 2)) + 16 if max(a, b) > 1 else 0
    with mp.extraprec(extra):
        value = mp.loggamma(a) + mp.loggamma(b) - mp.loggamma(a + b)
    return +value


_ibeta_cache: dict = {}


def ibeta_pair(a, b, x):
    """(Iₓ(a, b), 1 − Iₓ(a, b)): the continued fraction of Iₓ(a, b) (Lentz) for x < (a + 1)/(a + b +
    2), that of I_(1−x)(b, a) otherwise, the other side 1 minus it; when that side is too small for the
    working precision, mpmath's betainc (a hypergeometric series: far too slow for large parameters,
    where the fraction converges fast)."""
    key = (mp.prec, a, b, x)
    if key in _ibeta_cache:
        return _ibeta_cache[key]
    y = 1 - x
    prefix = mp.exp(a * mp.log(x) + b * mp.log(y) - log_beta_exact(a, b))
    tiny, eps = mpf(2) ** -(3 * mp.prec), mpf(2) ** -(mp.prec + 10)

    def fraction(a, b, x):
        c, d = mpf(1), 1 - (a + b) * x / (a + 1)
        d = 1 / (d if abs(d) > tiny else tiny)
        h = d
        m = 1
        while True:
            for num in (m * (b - m) * x / ((a + 2 * m - 1) * (a + 2 * m)),
                        -(a + m) * (a + b + m) * x / ((a + 2 * m) * (a + 2 * m + 1))):
                d = 1 + num * d
                d = 1 / (d if abs(d) > tiny else tiny)
                c = 1 + num / c
                c = c if abs(c) > tiny else tiny
                delta = c * d
                h *= delta
            if abs(delta - 1) < eps:
                return h
            m += 1

    if x < (a + 1) / (a + b + 2):
        i = prefix * fraction(a, b, x) / a
        result = (i, 1 - i)
        derived = 1
    else:
        j = prefix * fraction(b, a, y) / b
        result = (1 - j, j)
        derived = 0
    if result[derived] < mpf(2) ** -(mp.prec // 2):
        if derived == 0:
            result = (mp.betainc(a, b, 0, x, regularized=True), result[1])
        else:
            result = (result[0], mp.betainc(a, b, x, 1, regularized=True))
    _ibeta_cache[key] = result
    return result


def ibeta_exact(a, b, x):
    return ibeta_pair(a, b, x)[0]


def ibetac_exact(a, b, x):
    return ibeta_pair(a, b, x)[1]


def ibeta_inverse_exact(a, b, t, complement: bool):
    """The x with Iₓ(a, b) = t (1 − Iₓ(a, b) = t when complement), in the variable u = x or 1 − x
    (the parameters exchanged) that stays below 1/2, on the side asked for (1 − t never formed): a
    bisection in log u, then Newton's method."""
    half = mpf(1) / 2
    in_x = ibetac_exact(a, b, half) <= t if complement else t <= ibeta_exact(a, b, half)
    aa, bb = (a, b) if in_x else (b, a)
    upper = complement if in_x else not complement   # the side 1 − Iᵤ(aa, bb)
    lt = mp.log(t)
    sign = -1 if upper else 1

    def side(v):
        u = mp.exp(v)
        return ibetac_exact(aa, bb, u) if upper else ibeta_exact(aa, bb, u)

    def residual(v):
        f = side(v)
        return sign * (mp.log(f) - lt) if f > 0 else -mpf(10) ** 9

    lo, hi = mpf(-64), mp.log(half)
    if residual(hi) <= 0:                           # t = I at 1/2 (up to the working precision)
        return half
    while residual(lo) > 0:                         # the bracket, widened
        if lo < -2 ** 20:                           # u < e^(−2^20): x rounds to 0 or 1 alike
            return mp.exp(lo) if in_x else 1 - mp.exp(lo)
        hi, lo = lo, 2 * lo
    while hi - lo > mpf(2) ** -8:
        mid = (lo + hi) / 2
        if residual(mid) > 0:
            hi = mid
        else:
            lo = mid
    v = (lo + hi) / 2
    lb = log_beta_exact(aa, bb)
    for _ in range(100):
        u = mp.exp(v)
        f = side(v)
        density = mp.exp(aa * mp.log(u) + (bb - 1) * mp.log(1 - u) - lb)   # u f(u)
        step = (mp.log(f) - lt) / (sign * density / f)
        v -= step
        if abs(step) < mpf(2) ** -(mp.prec - 40) * max(1, abs(v)):   # as for gamma_inverse_exact
            u = mp.exp(v)
            return u if in_x else 1 - u
    raise ValueError(f"beta inverse: no convergence at {a}, {b}, {t}")


def bessel_exact(nu, x):
    return mp.besseli(nu, x, maxterms=10 ** 7)


PARAMETRIC = {
    "gamma_p": (2, gamma_p_exact),
    "gamma_q": (2, gamma_q_exact),
    "gamma_p_inv": (2, lambda a, p: gamma_inverse_exact(a, p, False) if p <= mpf(1) / 2 else gamma_inverse_exact(a, 1 - p, True)),
    "gamma_q_inv": (2, lambda a, q: gamma_inverse_exact(a, q, True) if q <= mpf(1) / 2 else gamma_inverse_exact(a, 1 - q, False)),
    "beta": (2, lambda a, b: mp.exp(log_beta_exact(a, b))),
    "lbeta": (2, log_beta_exact),
    "ibeta": (3, ibeta_exact),
    "ibetac": (3, ibetac_exact),
    "ibeta_inv": (3, lambda a, b, p: ibeta_inverse_exact(a, b, p, False)),
    "ibetac_inv": (3, lambda a, b, q: ibeta_inverse_exact(a, b, q, True)),
    "cyl_bessel_i": (2, bessel_exact),
}
PARAMETRIC_NAMES = tuple(PARAMETRIC)
NEAR_ONE = Fraction(1, 2 ** 70)                    # absolutely: lbeta near the curve B(a, b) = 1


def special_parametric(name: str, args: tuple):
    """The result given by a rule (a float, NaN included), or None: computed."""
    if any(math.isnan(v) for v in args):
        return NAN
    if name in ("gamma_p", "gamma_q"):
        a, x = args
        upper = name == "gamma_q"
        if not a > 0 or not x >= 0 or (a == INF and x == INF):
            return NAN
        if x == 0 or a == INF:
            return 1.0 if upper else 0.0
        if x == INF:
            return 0.0 if upper else 1.0
    elif name in ("gamma_p_inv", "gamma_q_inv"):
        a, p = args
        if not a > 0 or a == INF or not 0 <= p <= 1:
            return NAN
        if p in (0.0, 1.0):
            return (0.0 if p == 0 else INF) if name == "gamma_p_inv" else (INF if p == 0 else 0.0)
    elif name in ("beta", "lbeta"):
        a, b = args
        if not a > 0 or not b > 0:
            return NAN
        if INF in (a, b):
            return 0.0 if name == "beta" else -INF
        if name == "lbeta" and 1.0 in (a, b):
            return None                            # −log b, computed
    elif name in ("ibeta", "ibetac"):
        a, b, x = args
        complement = name == "ibetac"
        if not a > 0 or not b > 0 or not 0 <= x <= 1 or (a == INF and b == INF):
            return NAN
        if x == 0 or (a == INF and x < 1):
            return 1.0 if complement else 0.0
        if x == 1 or b == INF:
            return 0.0 if complement else 1.0
    elif name in ("ibeta_inv", "ibetac_inv"):
        a, b, p = args
        if not a > 0 or not b > 0 or INF in (a, b) or not 0 <= p <= 1:
            return NAN
        if p in (0.0, 1.0):
            return p if name == "ibeta_inv" else 1.0 - p
    elif name == "cyl_bessel_i":
        nu, x = args
        integer = math.isfinite(nu) and nu == math.floor(nu)
        if (nu < 0 or x < 0) and not integer:
            return NAN
        sign = -1.0 if x < 0 and integer and abs(nu) < two(53) and int(abs(nu)) % 2 == 1 else 1.0
        nu, x = abs(nu), abs(x)
        if x == 0:
            return sign * (1.0 if nu == 0 else 0.0)
        if nu == INF:
            return sign * 0.0
        if x == INF:
            return sign * INF
    else:
        raise ValueError(name)
    return None


def parametric_case(f: Format, name: str, args: tuple) -> tuple:
    """(the arguments, the correct rounding of the value, how many numbers below and above it are
    accepted), as patterns."""
    patterns = tuple(f.bits(v) if not math.isnan(v) else f.nan for v in args)
    rule = special_parametric(name, args)
    if rule is not None:
        return patterns + ((f.nan if math.isnan(rule) else f.bits(rule)), 0, 0)
    _, evaluate = PARAMETRIC[name]
    if name == "cyl_bessel_i":                      # I_n(−x) = (−1)ⁿ I_n(x), I_(−n) = I_n
        nu, x = args
        odd = x < 0 and abs(nu) < two(53) and int(abs(nu)) % 2 == 1
        evaluate = (lambda n, y, e=evaluate, odd=odd: -e(abs(n), abs(y)) if odd else e(abs(n), abs(y)))
    absolute = NEAR_ONE if name == "lbeta" else None
    return patterns + reference(f, evaluate, args, absolute)


def gamma_points(f: Format, s: Stream, count: int) -> list[tuple]:
    """(a, x): a anywhere from 2^-60 to 2^20, x around a, near the edges of Temme's region, in the far
    tails, a small with x anywhere."""
    out = []
    for i in range(count):
        kind = i % 6
        if kind == 0:                               # a anywhere, x around a
            a = pow2(s.uniform(-30, 20))
            x = a * pow2(s.uniform(-4, 4))
        elif kind == 1:                             # near x = a (Temme, the switch)
            a = pow2(s.uniform(0, 20))
            x = a + s.uniform(-6, 6) * math.sqrt(a)
        elif kind == 2:                             # small a
            a = pow2(s.uniform(-60, -2))
            x = pow2(s.uniform(-20, 3))
        elif kind == 3:                             # the edge of Temme's region (a ≈ 50, |η| ≈ 1)
            a = s.uniform(40, 70)
            x = a * (s.uniform(0.25, 0.35), s.uniform(2.2, 2.5), s.uniform(0.9, 1.1))[s.integer(0, 2)]
        elif kind == 4:                             # far tails
            a = pow2(s.uniform(-5, 10))
            x = a * pow2(s.uniform(-60, -5) if s.word() & 1 else s.uniform(3, 7))
        else:                                       # a moderate, x anywhere
            a = s.uniform(0.25, 60)
            x = s.uniform(0, 3 * a + 10)
        a, x = f.narrow(a), f.narrow(x)
        if 0 < a < INF and 0 < x < INF:
            out.append((a, x))
    return out


def probability(f: Format, s: Stream, smallest: int) -> float:
    """A probability in (0, 1): uniform, a lower tail down to 2^-smallest, or near 1/2."""
    u = s.unit()
    if u < 0.4:
        return s.unit()
    if u < 0.8:
        return pow2(-s.uniform(1, smallest))
    return 0.5 + s.sign() * pow2(-s.uniform(2, 50 if f is BINARY64 else 22))


def gamma_inverse_points(f: Format, s: Stream, count: int) -> list[tuple]:
    out = []
    for i in range(count):
        a = f.narrow(pow2(s.uniform(-30, 12)) if i % 3 else s.uniform(0.2, 80))
        t = f.narrow(probability(f, s, 1000 if f is BINARY64 else 140))
        if 0 < a < INF and 0 < t < 1:
            out.append((a, t))
    return out


def beta_points(f: Format, s: Stream, count: int) -> list[tuple]:
    """(a, b): anywhere from 2^-40 to 2^40, and moderate."""
    out = []
    for i in range(count):
        if i % 4 == 3:
            a, b = s.uniform(0.01, 30), s.uniform(0.01, 30)
        else:
            a, b = pow2(s.uniform(-40, 40)), pow2(s.uniform(-40, 40))
        a, b = f.narrow(a), f.narrow(b)
        if 0 < a < INF and 0 < b < INF:
            out.append((a, b))
    return out


def ibeta_points(f: Format, s: Stream, count: int, largest: float = 20) -> list[tuple]:
    """(a, b, x): parameters from 2^-30 to 2^largest, x uniform, in either tail, or within six standard
    deviations of the mean."""
    out = []
    for i in range(count):
        kind = i % 4
        if kind == 0:
            a, b = pow2(s.uniform(-20, largest)), pow2(s.uniform(-20, largest))
        elif kind == 1:
            a, b = s.uniform(0.1, 60), s.uniform(0.1, 60)
        elif kind == 2:
            a, b = pow2(s.uniform(-30, 0)), pow2(s.uniform(-5, min(15, largest)))
        else:
            a = pow2(s.uniform(3, largest))
            b = a * pow2(s.uniform(-3, 3))
        if s.word() & 1:
            a, b = b, a
        u = s.unit()
        if u < 0.3:
            x = s.unit()
        elif u < 0.5:
            x = pow2(-s.uniform(1, 60))
        elif u < 0.7:
            x = 1 - pow2(-s.uniform(1, 53))
        else:
            n = a + b
            x = a / n + s.uniform(-6, 6) * math.sqrt(a * b / (n * n * (n + 1)))
        a, b, x = f.narrow(a), f.narrow(b), f.narrow(x)
        if 0 < a < INF and 0 < b < INF and 0 < x < 1:
            out.append((a, b, x))
    return out


def ibeta_inverse_points(f: Format, s: Stream, count: int) -> list[tuple]:
    out = []
    for a, b, _ in ibeta_points(f, s, count, largest=12):
        t = f.narrow(probability(f, s, 600 if f is BINARY64 else 140))
        if 0 < t < 1:
            out.append((a, b, t))
    return out


def bessel_points(f: Format, s: Stream, count: int, low: float, high: float) -> list[tuple]:
    """(ν, x): ν an integer, anything below 50, around 50 (the switch to Debye), large; x log-uniform
    or around ν; the result within [e^low, e^high] (estimated at 53 bits by mpmath)."""
    out = []
    while len(out) < count:
        u = s.unit()
        if u < 0.3:
            nu = float(s.integer(0, 60))
        elif u < 0.6:
            nu = pow2(s.uniform(-20, 5.64))
        elif u < 0.75:
            nu = s.uniform(45, 55)
        else:
            nu = pow2(s.uniform(5.64, 13))         # mpmath's besseli: seconds per value beyond
        x = pow2(s.uniform(-30, 11)) if s.unit() < 0.6 or nu < 1 else nu * pow2(s.uniform(-3, 2))
        nu, x = f.narrow(nu), f.narrow(x)
        if not (0 < x < INF and 0 <= nu < INF):
            continue
        with mp.workprec(53):
            n, y = mpf(nu), mpf(x)
            if nu >= 1:
                z = y / n
                q = mp.sqrt(1 + z * z)
                estimate = n * (q + mp.log(z / (1 + q))) - mp.log(2 * mp.pi * n) / 2 - mp.log(q) / 2
            else:
                estimate = max(y - mp.log(2 * mp.pi * y) / 2, n * mp.log(y / 2) - mp.loggamma(n + 1))
        if low < estimate < high:
            out.append((nu, x))
    return out


def parametric_points(name: str, f: Format, s: Stream) -> list[tuple]:
    """The deterministic spread of the arguments of a function of several arguments in a format."""
    double = f is BINARY64
    count = (lambda k: k) if double else (lambda k: k * 3 // 10)
    tiny, largest = f.value(1), f.value(f.infinity - 1)
    if name in ("gamma_p", "gamma_q"):
        pts = gamma_points(f, s, count(1000))
        pts += [(2.5, 0.0), (2.5, INF), (INF, 5.0), (INF, INF), (-1.0, 2.0), (0.0, 2.0), (1.0, -1.0), (NAN, 1.0),
                (1.0, NAN), (1.0, tiny), (tiny, 1.0), (0.5, 0.5), (50.0, 50.0), (50.0, 15.0), (50.0, 118.0),
                (1.0, 700.0 if double else 80.0), (3.0, 1e-300 if double else 1e-38)]
    elif name in ("gamma_p_inv", "gamma_q_inv"):
        pts = gamma_inverse_points(f, s, count(250))
        pts += [(2.5, 0.0), (2.5, 1.0), (2.5, 1.5), (-1.0, 0.5), (INF, 0.5), (NAN, 0.5), (2.5, NAN), (1.0, 0.5),
                (1.0, tiny), (0.5, 0.5), (1e-10 if double else 1e-6, 0.3)]
    elif name in ("beta", "lbeta"):
        pts = beta_points(f, s, count(500))
        pts += [(1.0, 1.0), (2.0, 3.0), (1.0, 7.5), (0.5, 0.5), (0.0, 1.0), (-1.0, 2.0), (INF, 2.0), (2.0, INF),
                (NAN, 1.0), (1.0, NAN), (1.0, tiny), (tiny, tiny), (largest, 2.0), (largest, largest)]
        if name == "lbeta":                         # near the curve B(a, b) = 1: B(1, 1) = B(2, 1/2)… = 1
            pts += [(2.0, b) for b in neighbours(f, 0.5)] + [(a, 1.5) for a in neighbours(f, 0.5)]
    elif name in ("ibeta", "ibetac"):
        pts = ibeta_points(f, s, count(900))
        pts += [(2.0, 3.0, 0.0), (2.0, 3.0, 1.0), (-1.0, 2.0, 0.5), (1.0, 2.0, 1.5), (1.0, NAN, 0.5),
                (INF, 2.0, 0.5), (2.0, INF, 0.5), (INF, INF, 0.5), (INF, 2.0, 1.0), (1.0, 1.0, 0.5),
                (0.5, 0.5, 0.5), (3.0, 1.0, 0.1), (1.0, 1.0, tiny)]
    elif name in ("ibeta_inv", "ibetac_inv"):
        pts = ibeta_inverse_points(f, s, count(220))
        pts += [(2.0, 3.0, 0.0), (2.0, 3.0, 1.0), (-1.0, 3.0, 0.5), (1.0, 3.0, 2.0), (1.0, NAN, 0.5),
                (INF, 3.0, 0.5), (1.0, 1.0, 0.25), (0.5, 0.5, 0.5), (2.0, 3.0, 0.5)]
    elif name == "cyl_bessel_i":
        pts = bessel_points(f, s, count(1000), -700.0 if double else -100.0, 700.0 if double else 88.0)
        pts += [(0.0, 0.0), (1.0, 0.0), (0.5, 0.0), (0.0, 1.0), (INF, 2.0), (2.0, INF), (INF, INF),
                (NAN, 1.0), (1.0, NAN), (-0.5, 1.0), (0.5, -1.0), (-2.0, 1.5), (3.0, -1.5), (2.0, -1.5),
                (-3.0, -2.5), (60.0, 1e-300 if double else 1e-38)]
    else:
        raise ValueError(name)
    return [tuple(f.narrow(v) for v in p) for p in pts]


def parametric_vectors_of(name: str, f: Format, number: int) -> list[tuple]:
    s = Stream(number)
    seen, cases = set(), []
    for args in parametric_points(name, f, s):
        patterns = tuple(f.bits(v) if not math.isnan(v) else f.nan for v in args)
        if patterns in seen:
            continue
        seen.add(patterns)
        cases.append(parametric_case(f, name, tuple(f.value(p) for p in patterns)))
    return cases


def parametric_vectors() -> str:
    out = ["// Reference vectors of the special functions of several arguments, generated by\n"
           "// tools/references/special.py with mpmath (charter §2.2, rank 1): do not edit, run the script;\n"
           "// the CI's References job checks that this file is what it writes. Each case: the bit patterns of\n"
           "// the arguments (a, x for two; a, b, x for three), of the correct rounding of the result (a NaN is\n"
           "// written as the quiet NaN 0x7ff8… / 0x7fc… and matches any NaN), and how many floating-point\n"
           "// numbers below and above it the published bound of the function accepts (0 and 0 for an exact\n"
           "// case or an exceptional value, where the result must have these bits).\n",
           "#pragma once\n\n#include <cstdint>\n\nnamespace lever::test::special_vectors {\n\n",
           "template <class U>\nstruct bounded_case2 {\n    U a, x, rounded;\n    std::int64_t below, above;\n};\n\n",
           "template <class U>\nstruct bounded_case3 {\n    U a, b, x, rounded;\n    std::int64_t below, above;\n};\n\n"]
    number = 1 + 2 * len(NAMES)
    for name in PARAMETRIC_NAMES:
        arity, _ = PARAMETRIC[name]
        for f in (BINARY64, BINARY32):
            suffix = "64" if f is BINARY64 else "32"
            out.append(f"inline constexpr bounded_case{arity}<{f.ctype}> {name}{suffix}[] = {{\n")
            for c in parametric_vectors_of(name, f, number):
                out.append("    {" + ", ".join(f.literal(p) for p in c[:arity + 1]) + f", {c[-2]}, {c[-1]}}},\n")
            out.append("};\n\n")
            number += 1
    out.append("} // namespace lever::test::special_vectors\n")
    return "".join(out)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed files instead of writing them")
    parser.add_argument("--tables-only", action="store_true", help="write or check the tables only")
    args = parser.parse_args(argv)
    outputs = [(ERROR_FUNCTION_TABLES, error_function_tables), (GAMMA_TABLES, gamma_tables),
               (INCOMPLETE_GAMMA_TABLES, incomplete_gamma_tables), (BESSEL_TABLES, bessel_tables)]
    if not args.tables_only:
        outputs += [(VECTORS, vectors), (PARAMETRIC_VECTORS, parametric_vectors)]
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
