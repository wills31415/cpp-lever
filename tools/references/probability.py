#!/usr/bin/env python3
# /// script
# requires-python = ">=3.11"
# dependencies = ["mpmath==1.4.1"]
# ///
"""Reference vectors of the probability laws over double (lever::probability::laws), computed with
mpmath and Python's exact rationals, independent implementations (charter §2.2, rank 1).

    uv run tools/references/probability.py           write tests/probability/vectors.hpp
    uv run tools/references/probability.py --check   regenerate in memory and compare with the
                                                     committed file (exit 1 if it differs); run by
                                                     the CI's References job

`uv run` reads the requirements above (PEP 723): mpmath, pinned. The formats, the exact rounding and
the counter-based streams come from tools/references/elementary.py, the incomplete gamma and beta
functions of the references from tools/references/special.py (their own series and continued
fractions, at the working precision).

Each case holds the parameters of a law, an argument, the correct rounding of the value of a function
of the law, and the range of results its published guarantee accepts, as two counts of doubles below
and above the correct rounding (as in tests/special_functions: the tests compare integers only). Guarantees, as
the headers publish them (forward bounds in ulps of the exact value v, Goldberg's ulp of a real):

    exact   the correct rounding (the moments that are rational functions of the parameters, the
            quantiles of the laws on ℤ, a logarithm that elementary rounds correctly)
    0.51    |y − v| < 0.51 ulp(v): masses, densities, distribution and survival functions, the
            quantiles of the laws on ℝ, the skewness of the binomial law
    1       |y − v| < 1 ulp(v): log_pmf, log_pdf, entropy

Values are evaluated at 192 and 384 bits; both must give the same answer, otherwise the precision
doubles. The rational values (masses of the uniform laws, moments) are rounded exactly from Python's
Fraction. A quantile of a law on ℤ is the least k with F(k) ≥ u, decided with F at the working
precision; a case where F(k) lies within 2^-50 of u (relatively) is left out (the library decides F
in double-double, within 2^-60). The gamma family (gamma, χ², beta, Student, Fisher: decision S24)
takes its distribution functions and quantiles from the incomplete gamma and beta functions of
special.py, each on the side that stays small (the other side directly when 1 minus it would
cancel: mpmath's gammainc for Q of a tiny shape), the inverses in the variable that stays below 1/2.
Points: chosen with exact operations only (ldexp, integer
arithmetic, IEEE sums and products: never the platform's libm nor float **), from SplitMix64 of a
fixed seed, a stream number and a counter.
"""

from __future__ import annotations

import argparse
import math
import sys
from fractions import Fraction
from pathlib import Path

from mpmath import mp, mpf

import elementary as ef
import special as sf
from elementary import BINARY64, from_mpf, round_dyadic

ROOT = Path(__file__).resolve().parents[2]
VECTORS = ROOT / "tests" / "probability" / "vectors.hpp"
SEED = 0x4C45_5645_525F_5052            # fixed: "LEVER_PR"
GENERATOR = "tools/references/probability.py"
F = BINARY64
MASK = (1 << 64) - 1
INT64_MIN, INT64_MAX = -(1 << 63), (1 << 63) - 1

EXACT, TIGHT, LOOSE = Fraction(0), Fraction(51, 100), Fraction(1)


class Stream(ef.Stream):
    """The counter-based streams of elementary.py, under this generator's seed."""

    def __init__(self, number: int) -> None:
        self.base = ef.splitmix64(SEED ^ (number << 48))
        self.counter = 0

    def unit53(self) -> float:
        """A double in [0, 1), a multiple of 2^-53 (exactly, by ldexp)."""
        return math.ldexp(self.word() >> 11, -53)

    def open_unit(self) -> float:
        """A double in (0, 1): a multiple of 2^-53 scaled by 2^-e, e in [0, 40], or near 1."""
        while True:
            u = math.ldexp(self.word() >> 11, -53 - self.integer(0, 40))
            if u > 0:
                return u if self.word() & 3 else 1.0 - u    # 1 − u: exact or rounded once (IEEE)


def two(n: int) -> float:
    return math.ldexp(1.0, n)


def spread(s: Stream, centre: float, scale: float, low: int, high: int, count: int, width: float = 6) -> list[int]:
    """Up to `count` integers of [low, high] around centre ± width·scale (scale at least 2), with low,
    high and the centre: the points of a law on ℤ."""
    scale = max(scale, 2.0)
    ks = {low, min(high, max(low, int(centre)))}
    if high - low < 1 << 62:
        ks.add(high)
    for _ in range(4 * count):
        if len(ks) >= count:
            break
        ks.add(max(low, min(high, int(centre + scale * (s.unit53() * 2 * width - width)))))
    return sorted(ks)


# ---- Exact rounding and the accepted ranges --------------------------------------------------------

def fraction_bits(v: Fraction) -> tuple[int, int, int]:
    """The correct rounding of a rational, with (distance, magnitude) as round_dyadic gives them."""
    if v == 0:
        return 0, 0, 0
    n, d = abs(v.numerator), v.denominator
    shift = F.precision + 3 - (n.bit_length() - d.bit_length())
    q, r = divmod(n << shift if shift >= 0 else n, d if shift >= 0 else d << -shift)
    q = 2 * q + (1 if r else 0)                      # a sticky bit below the last one
    man = -q if v < 0 else q
    return round_dyadic(F, man, -shift - 1)


def ulp_of(v: Fraction) -> Fraction:
    return sf.ulp_of(F, v)


def accepted(v, bound: Fraction) -> tuple[int, int, int]:
    """(the correct rounding of v, how many doubles below and above it |y − v| < bound · ulp(v)
    accepts); v an mpf or a Fraction."""
    if isinstance(v, Fraction):
        exact = v
        r = fraction_bits(v)[0]
    else:
        if v == 0:
            return 0, 0, 0
        if mp.mag(v) < F.emin - F.precision - 8:       # far below the subnormals: ±0, without forming
            return (F.sign if v < 0 else 0), 0, 0      # an exact rational of a huge exponent
        man, exp = from_mpf(v)
        r = round_dyadic(F, man, exp)[0]
        exact = Fraction(man) * Fraction(2) ** exp
    if exact == 0:
        return 0, 0, 0
    if bound == 0:
        return r, 0, 0
    if abs(exact) >= Fraction(2) ** (F.emax + 2):   # ±∞ and nothing else
        return r, 0, 0
    tolerance = bound * ulp_of(exact)
    largest = Fraction(F.value(F.infinity - 1))
    if r & (F.sign - 1) == F.infinity:
        near = abs(exact) - largest < tolerance
        return r, (1 if near and exact > 0 else 0), (1 if near and exact < 0 else 0)
    low = sf.first_above(F, exact - tolerance) if exact - tolerance > -largest else -F.infinity
    high = sf.last_below(F, exact + tolerance) if exact + tolerance < largest else F.infinity - 1
    if exact > 0 and low == sf.key(F, F.sign):
        low = 0
    if exact < 0 and high == 0:
        high = sf.key(F, F.sign)
    k = sf.key(F, r)
    assert low <= k <= high, (v, r, low, high)
    return r, k - low, high - k


def reference(evaluate, args: tuple, bound: Fraction) -> tuple[int, int, int]:
    """accepted() of evaluate(*args) at P and 2P bits: both must agree, otherwise P doubles."""
    precision = 192
    while precision <= 6144:
        results = []
        for p in (precision, 2 * precision):
            with mp.workprec(p):
                results.append(accepted(evaluate(*args), bound))
        if results[0] == results[1]:
            return results[1]
        precision *= 2
    raise ValueError(f"undecided at 6144 bits: {args}")


def integer_result(k: int) -> tuple[int, int, int]:
    """An exact integer result, as the bits of the double it is (|k| < 2^53)."""
    assert abs(k) < 1 << 53
    return F.bits(float(k)), 0, 0


# ---- The laws: their functions in mpmath and in exact rationals --------------------------------------

def binomial_coefficient_log(n, k):
    return mp.loggamma(n + 1) - mp.loggamma(k + 1) - mp.loggamma(n - k + 1)


def binomial_log_pmf(n: int, p: float, k: int):
    if k == 0:
        return n * mp.log1p(-mpf(p))
    if k == n:
        return n * mp.log(mpf(p))
    return binomial_coefficient_log(n, k) + k * mp.log(mpf(p)) + (n - k) * mp.log1p(-mpf(p))


def binomial_cdf(n: int, p: float, k: int, upper: bool):
    """P(X ≤ k) (or P(X > k)): an exact sum of rationals for n ≤ 200, the incomplete beta function
    beyond (1 − I_p(k + 1, n − k) and I_p(k + 1, n − k))."""
    if n <= 200:
        q = Fraction(p)
        total = sum(Fraction(math.comb(n, j)) * q ** j * (1 - q) ** (n - j) for j in range(k + 1))
        return mpf(1 - total) if upper else mpf(total)
    a, b = mpf(k + 1), mpf(n - k)
    return sf.ibeta_exact(a, b, mpf(p)) if upper else sf.ibetac_exact(a, b, mpf(p))


def poisson_log_pmf(mu: float, k: int):
    return -mpf(mu) + k * mp.log(mpf(mu)) - mp.loggamma(k + 1)


def poisson_cdf(mu: float, k: int, upper: bool):
    return sf.gamma_p_exact(mpf(k + 1), mpf(mu)) if upper else sf.gamma_q_exact(mpf(k + 1), mpf(mu))


def geometric_log_survival(p: float, k: int):
    """log (1 − p)^k."""
    return k * mp.log1p(-mpf(p))


def standard_quantile(p):
    """Φ⁻¹(p) = −√2 erfc⁻¹(2p)."""
    return -mp.sqrt(2) * sf.erfc_inverse(2 * mpf(p))


def least_k(cdf, u: float, start: int, stop: int):
    """The least k in [start, stop] with cdf(k) ≥ u (cdf nondecreasing), or None when a cdf(k) lies
    within 2^-50 of u (relatively): too close for the double-double decision of the library."""
    target = mpf(u)
    lo, hi = start, stop
    while lo < hi:
        mid = (lo + hi) // 2
        if cdf(mid) >= target:
            hi = mid
        else:
            lo = mid + 1
    for k in (lo - 1, lo):
        if k >= start and abs(cdf(k) - target) <= target * mpf(2) ** -50:
            return None
    return lo


# ---- The tables -----------------------------------------------------------------------------------
#
# A table: (name, parameter kinds, the cases). Kinds: 'd' a double, 'i' a 64-bit integer, for the two
# parameters (a, b) of the law and the argument x; a law of one parameter has b = 0.

def discrete_uniform_tables(s: Stream) -> list:
    laws = [(1, 6), (0, 1), (-3, 4), (0, (1 << 53) - 1), (-(1 << 62), 1 << 62), (INT64_MIN, INT64_MAX),
            (10, 10), (-7, 1000003)]
    pmf, cdf, ccdf, log_pmf, moments, quantile = [], [], [], [], [], []
    for a, b in laws:
        n = b - a + 1
        for _ in range(6):
            k = a + s.word() % n if n < 1 << 64 else (s.word() - (1 << 63))
            pmf.append(((a, b, k), accepted(Fraction(1, n), TIGHT)))
            cdf.append(((a, b, k), accepted(Fraction(k - a + 1, n), TIGHT)))
            ccdf.append(((a, b, k), accepted(Fraction(b - k, n), TIGHT)))
            log_pmf.append(((a, b, k), reference(lambda m: -mp.log(mpf(m)), (n,), LOOSE)))
        moments.append(((a, b, 0), accepted(Fraction(a + b, 2), EXACT)))
        moments.append(((a, b, 1), accepted(Fraction(n * n - 1, 12), EXACT)))
        moments.append(((a, b, 2), reference(lambda m: mp.log(mpf(m)), (n,), LOOSE)))
        for _ in range(6):
            u = s.open_unit()
            k = a + max(math.ceil(Fraction(u) * n), 1) - 1
            quantile.append(((a, b, u), (k & MASK, 0, 0)))
    return [("discrete_uniform_pmf", "iii", pmf), ("discrete_uniform_cdf", "iii", cdf),
            ("discrete_uniform_ccdf", "iii", ccdf), ("discrete_uniform_log_pmf", "iii", log_pmf),
            ("discrete_uniform_moments", "iii", moments), ("discrete_uniform_quantile", "iid", quantile)]


def bernoulli_tables(s: Stream) -> list:
    ps = [0.5, 0.3, 0.1, two(-30), 1 - two(-40), two(-1000), 0.75] + [s.open_unit() for _ in range(20)]
    variance, entropy, log_pmf = [], [], []
    for p in ps:
        q = Fraction(p)
        variance.append(((p, 0, 0), accepted(q * (1 - q), EXACT)))
        entropy.append(((p, 0, 0), reference(lambda x: -(mpf(x) * mp.log(mpf(x)) + (1 - mpf(x)) * mp.log1p(-mpf(x))),
                                             (p,), LOOSE)))
        log_pmf.append(((p, 0, 1), reference(lambda x: mp.log(mpf(x)), (p,), EXACT)))
        log_pmf.append(((p, 0, 0), reference(lambda x: mp.log1p(-mpf(x)), (p,), EXACT)))
    return [("bernoulli_variance", "ddi", variance), ("bernoulli_entropy", "ddi", entropy),
            ("bernoulli_log_pmf", "ddi", log_pmf)]


def binomial_tables(s: Stream) -> list:
    laws = [(1, 0.5), (5, 0.3), (20, 0.3), (37, 0.1), (100, 0.5), (200, 0.01), (1000, 0.3), (1000, 0.999),
            (100000, 0.25), (1000000, two(-10)), (37, 1 - two(-30))]
    laws += [(s.integer(2, 5000), s.open_unit()) for _ in range(6)]
    pmf, log_pmf, cdf, ccdf, moments, quantile = [], [], [], [], [], []
    for n, p in laws:
        q = Fraction(p)
        mean = n * p
        sd = math.sqrt(mean * (1 - p))               # IEEE sqrt: correctly rounded
        for k in spread(s, mean, sd, 0, n, 12):
            if n <= 200:                              # exactly
                pmf.append(((n, p, k), accepted(math.comb(n, k) * q ** k * (1 - q) ** (n - k), TIGHT)))
            else:
                pmf.append(((n, p, k), reference(lambda: mp.exp(binomial_log_pmf(n, p, k)), (), TIGHT)))
            log_pmf.append(((n, p, k), reference(lambda: binomial_log_pmf(n, p, k), (), LOOSE)))
            if k < n:
                cdf.append(((n, p, k), reference(lambda: binomial_cdf(n, p, k, False), (), TIGHT)))
                ccdf.append(((n, p, k), reference(lambda: binomial_cdf(n, p, k, True), (), TIGHT)))
        moments.append(((n, p, 0), accepted(n * q, EXACT)))
        moments.append(((n, p, 1), accepted(n * q * (1 - q), EXACT)))
        moments.append(((n, p, 2), accepted((1 - 6 * q * (1 - q)) / (n * q * (1 - q)), EXACT)))
        moments.append(((n, p, 3), reference(lambda: (1 - 2 * mpf(p)) / mp.sqrt(n * mpf(p) * (1 - mpf(p))), (), TIGHT)))
        for _ in range(4):
            u = s.open_unit()
            with mp.workprec(256):
                k = least_k(lambda j: binomial_cdf(n, p, j, False) if j < n else mpf(1), u, 0, n)
            if k is not None:
                quantile.append(((n, p, u), integer_result(k)))
    return [("binomial_pmf", "idi", pmf), ("binomial_log_pmf", "idi", log_pmf), ("binomial_cdf", "idi", cdf),
            ("binomial_ccdf", "idi", ccdf), ("binomial_moments", "idi", moments),
            ("binomial_quantile", "idd", quantile)]


def geometric_tables(s: Stream) -> list:
    ps = [0.5, 0.2, 0.9, two(-20), 1 - two(-30), 1 / 3, 0.01] + [s.open_unit() for _ in range(8)]
    pmf, log_pmf, cdf, ccdf, moments, quantile = [], [], [], [], [], []
    for p in ps:
        q = Fraction(p)
        mean = float((1 - q) / q)
        ks = {0, 1, 2}
        for _ in range(7):
            ks.add(min(int(mean * s.unit53() * 8), 1 << 40))
        dyadic_failure = (1 - q).numerator == 1     # 1 − p a power of two: exact powers, cheaply
        for k in sorted(ks):
            if k <= 3000 or dyadic_failure:           # exactly
                pmf.append(((p, 0, k), accepted(q * (1 - q) ** k, TIGHT)))
                cdf.append(((p, 0, k), accepted(1 - (1 - q) ** (k + 1), TIGHT)))
                ccdf.append(((p, 0, k), accepted((1 - q) ** (k + 1), TIGHT)))
            else:
                pmf.append(((p, 0, k), reference(lambda: mpf(p) * mp.exp(geometric_log_survival(p, k)), (), TIGHT)))
                cdf.append(((p, 0, k), reference(lambda: -mp.expm1(geometric_log_survival(p, k + 1)), (), TIGHT)))
                ccdf.append(((p, 0, k), reference(lambda: mp.exp(geometric_log_survival(p, k + 1)), (), TIGHT)))
            log_pmf.append(((p, 0, k), reference(lambda: mp.log(mpf(p)) + geometric_log_survival(p, k), (), LOOSE)))
        moments.append(((p, 0, 0), accepted((1 - q) / q, EXACT)))
        moments.append(((p, 0, 1), accepted((1 - q) / (q * q), EXACT)))
        moments.append(((p, 0, 2), accepted(6 + q * q / (1 - q), EXACT)))
        moments.append(((p, 0, 3), reference(lambda: -((1 - mpf(p)) * mp.log1p(-mpf(p)) + mpf(p) * mp.log(mpf(p))) / mpf(p),
                                             (), LOOSE)))
        for _ in range(4):
            u = s.open_unit()
            with mp.workprec(256):
                t = mp.log1p(-mpf(u)) / mp.log1p(-mpf(p))   # the quantile is ⌈t⌉ − 1
                if abs(t - mp.nint(t)) > mpf(2) ** -50 * t and t < 2 ** 62:
                    quantile.append(((p, 0, u), integer_result(int(mp.ceil(t)) - 1)))
    return [("geometric_pmf", "ddi", pmf), ("geometric_log_pmf", "ddi", log_pmf), ("geometric_cdf", "ddi", cdf),
            ("geometric_ccdf", "ddi", ccdf), ("geometric_moments", "ddi", moments),
            ("geometric_quantile", "ddd", quantile)]


def poisson_tables(s: Stream) -> list:
    mus = [0.5, 3.5, 10.0, 37.25, 1000.0, 100000.0, two(-20), 700.5] + [ef.pow2(s.uniform(-10, 16)) for _ in range(5)]
    pmf, log_pmf, cdf, ccdf, moments, quantile = [], [], [], [], [], []
    for mu in mus:
        sd = math.sqrt(mu)
        for k in sorted(set(spread(s, mu, sd, 0, 1 << 62, 10, 8)) | {1}):
            pmf.append(((mu, 0, k), reference(lambda: mp.exp(poisson_log_pmf(mu, k)), (), TIGHT)))
            log_pmf.append(((mu, 0, k), reference(lambda: poisson_log_pmf(mu, k), (), LOOSE)))
            cdf.append(((mu, 0, k), reference(lambda: poisson_cdf(mu, k, False), (), TIGHT)))
            ccdf.append(((mu, 0, k), reference(lambda: poisson_cdf(mu, k, True), (), TIGHT)))
        moments.append(((mu, 0, 2), accepted(1 / Fraction(mu), EXACT)))
        for _ in range(4):
            u = s.open_unit()
            with mp.workprec(256):
                k = least_k(lambda j: poisson_cdf(mu, j, False), u, 0, int(mu + 40 * sd + 100))
            if k is not None:
                quantile.append(((mu, 0, u), integer_result(k)))
    return [("poisson_pmf", "ddi", pmf), ("poisson_log_pmf", "ddi", log_pmf), ("poisson_cdf", "ddi", cdf),
            ("poisson_ccdf", "ddi", ccdf), ("poisson_moments", "ddi", moments), ("poisson_quantile", "ddd", quantile)]


def uniform_tables(s: Stream) -> list:
    laws = [(0.0, 1.0), (2.0, 6.0), (0.1, 0.7), (-1e300, 1e300), (-sys.float_info.max, sys.float_info.max),
            (1.0, 1.0 + two(-40)), (-3.5, two(-1060))]
    pdf, cdf, ccdf, quantile, cquantile, logs, moments = [], [], [], [], [], [], []
    for a, b in laws:
        fa, fb = Fraction(a), Fraction(b)
        for _ in range(8):
            t = s.unit53()
            x = a + (b - a) * t if math.isfinite(b - a) else a * (1 - t) + b * t   # IEEE: a point in [a, b]
            x = min(max(x, a), b)
            if x == b:
                continue
            fx = Fraction(x)
            pdf.append(((a, b, x), accepted(1 / (fb - fa), TIGHT)))
            if x > a:
                cdf.append(((a, b, x), accepted((fx - fa) / (fb - fa), TIGHT)))
                ccdf.append(((a, b, x), accepted((fb - fx) / (fb - fa), TIGHT)))
        for _ in range(6):
            p = s.open_unit()
            quantile.append(((a, b, p), accepted(fa + Fraction(p) * (fb - fa), TIGHT)))
            cquantile.append(((a, b, p), accepted(fb - Fraction(p) * (fb - fa), TIGHT)))
        logs.append(((a, b, 0), reference(lambda: mp.log(mpf(b) - mpf(a)), (), LOOSE)))
        moments.append(((a, b, 0), accepted((fa + fb) / 2, EXACT)))
        moments.append(((a, b, 1), accepted((fb - fa) ** 2 / 12, EXACT)))
    return [("uniform_pdf", "ddd", pdf), ("uniform_cdf", "ddd", cdf), ("uniform_ccdf", "ddd", ccdf),
            ("uniform_quantile", "ddd", quantile), ("uniform_cquantile", "ddd", cquantile),
            ("uniform_entropy", "ddd", logs), ("uniform_moments", "ddd", moments)]


def exponential_tables(s: Stream) -> list:
    rates = [1.0, 2.0, 0.1, 3.0, two(-30), two(30), 1e-300, 1e300] + [ef.pow2(s.uniform(-40, 40)) for _ in range(6)]
    pdf, log_pdf, cdf, ccdf, quantile, cquantile, moments = [], [], [], [], [], [], []
    for lam in rates:
        L = mpf(lam)
        for _ in range(10):
            y = ef.pow2(s.uniform(-60, 9))            # λx spread over [2^-60, 512]
            x = y / lam
            if not (0 < x < math.inf):
                continue
            pdf.append(((lam, 0, x), reference(lambda: L * mp.exp(-L * mpf(x)), (), TIGHT)))
            log_pdf.append(((lam, 0, x), reference(lambda: mp.log(L) - L * mpf(x), (), LOOSE)))
            cdf.append(((lam, 0, x), reference(lambda: -mp.expm1(-L * mpf(x)), (), TIGHT)))
            ccdf.append(((lam, 0, x), reference(lambda: mp.exp(-L * mpf(x)), (), TIGHT)))
        for _ in range(6):
            p = s.open_unit()
            quantile.append(((lam, 0, p), reference(lambda: -mp.log1p(-mpf(p)) / L, (), TIGHT)))
            cquantile.append(((lam, 0, p), reference(lambda: -mp.log(mpf(p)) / L, (), TIGHT)))
        moments.append(((lam, 0, 0), accepted(1 / Fraction(lam), EXACT)))
        moments.append(((lam, 0, 1), accepted(1 / Fraction(lam) ** 2, EXACT)))
        moments.append(((lam, 0, 2), reference(lambda: mp.log(2) / L, (), TIGHT)))
        moments.append(((lam, 0, 3), reference(lambda: 1 - mp.log(L), (), LOOSE)))
    return [("exponential_pdf", "ddd", pdf), ("exponential_log_pdf", "ddd", log_pdf), ("exponential_cdf", "ddd", cdf),
            ("exponential_ccdf", "ddd", ccdf), ("exponential_quantile", "ddd", quantile),
            ("exponential_cquantile", "ddd", cquantile), ("exponential_moments", "ddd", moments)]


def normal_tables(s: Stream) -> list:
    laws = [(0.0, 1.0), (1.0, 2.0), (-3.0, 0.5), (1e10, 1e-3), (0.0, two(-500)), (100.0, 1e200), (0.1, 0.3)]
    laws += [(s.uniform(-100, 100), ef.pow2(s.uniform(-20, 20))) for _ in range(4)]
    pdf, log_pdf, cdf, ccdf, quantile, cquantile, moments = [], [], [], [], [], [], []
    for mu, sigma in laws:
        M, S = mpf(mu), mpf(sigma)
        for _ in range(12):
            z = s.uniform(-38, 38) if s.word() & 1 else s.uniform(-4, 4)
            x = mu + sigma * z                        # IEEE: a point near μ + σz
            if not math.isfinite(x):
                continue
            pdf.append(((mu, sigma, x), reference(lambda: mp.exp(-((mpf(x) - M) / S) ** 2 / 2) / (S * mp.sqrt(2 * mp.pi)), (), TIGHT)))
            log_pdf.append(((mu, sigma, x), reference(lambda: -((mpf(x) - M) / S) ** 2 / 2 - mp.log(S) - mp.log(2 * mp.pi) / 2,
                                                      (), LOOSE)))
            cdf.append(((mu, sigma, x), reference(lambda: mp.erfc(-(mpf(x) - M) / (S * mp.sqrt(2))) / 2, (), TIGHT)))
            ccdf.append(((mu, sigma, x), reference(lambda: mp.erfc((mpf(x) - M) / (S * mp.sqrt(2))) / 2, (), TIGHT)))
        for _ in range(8):
            p = s.open_unit()
            if p == 0.5:
                continue
            quantile.append(((mu, sigma, p), reference(lambda: M + S * standard_quantile(p), (), TIGHT)))
            cquantile.append(((mu, sigma, p), reference(lambda: M - S * standard_quantile(p), (), TIGHT)))
        moments.append(((mu, sigma, 1), accepted(Fraction(sigma) ** 2, EXACT)))
        moments.append(((mu, sigma, 3), reference(lambda: mp.log(S) + (1 + mp.log(2 * mp.pi)) / 2, (), LOOSE)))
    return [("normal_pdf", "ddd", pdf), ("normal_log_pdf", "ddd", log_pdf), ("normal_cdf", "ddd", cdf),
            ("normal_ccdf", "ddd", ccdf), ("normal_quantile", "ddd", quantile), ("normal_cquantile", "ddd", cquantile),
            ("normal_moments", "ddd", moments)]


# ---- The gamma family (design/decisions.md S24) -----------------------------------------------------

def igamma_side(a, t, upper: bool):
    """P(a, t) (Q(a, t) when upper), each accurate relatively: igamma_pair computes one side and takes
    the other as 1 minus it; when the side asked for is that difference and it is too small for the
    working precision (Q for a tiny shape), mpmath's gammainc gives it directly."""
    p, q = sf.igamma_pair(a, t)
    value = q if upper else p
    derived = upper if t < a + 1 else not upper
    if derived and value < mpf(2) ** -(mp.prec // 2):
        value = mp.gammainc(a, t, mp.inf, regularized=True) if upper else mp.gammainc(a, 0, t, regularized=True)
    return value


def gamma_inverse(a, p: float, upper: bool):
    """The t with P(a, t) = p (Q(a, t) = p when upper), solved on the smaller side (1 − p exact)."""
    if p > 0.5:
        return sf.gamma_inverse_exact(a, mpf(1 - Fraction(p)), not upper)
    return sf.gamma_inverse_exact(a, mpf(p), upper)


def gamma_log_pdf(a: float, lam: float, x: float):
    A, L, X = mpf(a), mpf(lam), mpf(x)
    return A * mp.log(L) + (A - 1) * mp.log(X) - L * X - mp.loggamma(A)


def gamma_entropy(a: float, lam: float):
    A = mpf(a)
    with mp.extraprec(int(mp.log(A + 1, 2)) + 16):   # a + log Γ(a) + (1 − a) ψ(a) cancels
        value = A - mp.log(mpf(lam)) + mp.loggamma(A) + (1 - A) * mp.digamma(A)
    return +value


def tail_probabilities(s: Stream, count: int, tiny: int) -> list[float]:
    """`count` probabilities of (0, 1) (open_unit), and `tiny` of them as far as 2^-1074."""
    ps = [s.open_unit() for _ in range(count)]
    ps += [ef.pow2(-s.uniform(60, 1074)) for _ in range(tiny)]
    return sorted({p for p in ps if 0 < p < 1})


def gamma_tables(s: Stream) -> list:
    laws = [(2.5, 2.0), (0.3, 1.0), (1.0, 3.0), (1e6, 1.0), (0.999, 1e3), (1e-3, 0.2), (50.0, 1e-200), (7.25, 1e100),
            (3.0, 2.0), (1e-300, 1.0), (two(-60), 1.0), (1000.5, 0.01), (1e-3, 1.0), (60.0, 1.0)]
    laws += [(ef.pow2(s.uniform(-10, 14)), ef.pow2(s.uniform(-30, 30))) for _ in range(4)]
    pdf, log_pdf, cdf, ccdf, quantile, cquantile, moments = [], [], [], [], [], [], []
    for a, lam in laws:
        xs = []
        for _ in range(10):
            t = a * ef.pow2(s.uniform(-20, 3)) if s.word() & 3 else ef.pow2(s.uniform(-60, 1))
            xs.append(t / lam)                        # IEEE: a point near t/λ
        if a < 1:
            xs += [two(-1070) / lam, 1e-310 / lam]    # λx below 2^-1000
        for x in xs:
            if not (0 < x < math.inf):
                continue
            pdf.append(((a, lam, x), reference(lambda: mp.exp(gamma_log_pdf(a, lam, x)), (), TIGHT)))
            log_pdf.append(((a, lam, x), reference(lambda: gamma_log_pdf(a, lam, x), (), LOOSE)))
            cdf.append(((a, lam, x), reference(lambda: igamma_side(mpf(a), mpf(x) * mpf(lam), False), (), TIGHT)))
            ccdf.append(((a, lam, x), reference(lambda: igamma_side(mpf(a), mpf(x) * mpf(lam), True), (), TIGHT)))
        if two(-30) <= a <= 2 ** 12:                   # the range of the inverses of P and Q (S18)
            for p in tail_probabilities(s, 4, 1):
                quantile.append(((a, lam, p), reference(lambda: gamma_inverse(mpf(a), p, False) / mpf(lam), (), TIGHT)))
                cquantile.append(((a, lam, p), reference(lambda: gamma_inverse(mpf(a), p, True) / mpf(lam), (), TIGHT)))
        fa, fl = Fraction(a), Fraction(lam)
        moments.append(((a, lam, 0), accepted(fa / fl, EXACT)))
        moments.append(((a, lam, 1), accepted(fa / fl ** 2, EXACT)))
        moments.append(((a, lam, 2), accepted((fa - 1) / fl if a > 1 else Fraction(0), EXACT)))
        moments.append(((a, lam, 3), reference(lambda: 2 / mp.sqrt(mpf(a)), (), TIGHT)))
        moments.append(((a, lam, 4), accepted(6 / fa, EXACT)))
        moments.append(((a, lam, 5), reference(lambda: gamma_entropy(a, lam), (), LOOSE)))
    return [("gamma_pdf", "ddd", pdf), ("gamma_log_pdf", "ddd", log_pdf), ("gamma_cdf", "ddd", cdf),
            ("gamma_ccdf", "ddd", ccdf), ("gamma_quantile", "ddd", quantile), ("gamma_cquantile", "ddd", cquantile),
            ("gamma_moments", "ddd", moments)]


def chi_squared_tables(s: Stream) -> list:
    ks = [1.0, 3.0, 10.0, 0.5, 100.0, 2500.0, two(-59), two(21)] + [ef.pow2(s.uniform(-4, 12)) for _ in range(3)]
    pdf, log_pdf, cdf, ccdf, quantile, cquantile, moments = [], [], [], [], [], [], []
    for k in ks:
        h = k / 2                                     # exact
        for _ in range(8):
            x = k * ef.pow2(s.uniform(-20, 3))
            if not (0 < x < math.inf):
                continue
            pdf.append(((k, 0, x), reference(lambda: mp.exp(gamma_log_pdf(h, 0.5, x)), (), TIGHT)))
            log_pdf.append(((k, 0, x), reference(lambda: gamma_log_pdf(h, 0.5, x), (), LOOSE)))
            cdf.append(((k, 0, x), reference(lambda: igamma_side(mpf(h), mpf(x) / 2, False), (), TIGHT)))
            ccdf.append(((k, 0, x), reference(lambda: igamma_side(mpf(h), mpf(x) / 2, True), (), TIGHT)))
        if k <= 2 ** 13:
            for p in tail_probabilities(s, 3, 1):
                quantile.append(((k, 0, p), reference(lambda: 2 * gamma_inverse(mpf(h), p, False), (), TIGHT)))
                cquantile.append(((k, 0, p), reference(lambda: 2 * gamma_inverse(mpf(h), p, True), (), TIGHT)))
        fk = Fraction(k)
        moments.append(((k, 0, 1), accepted(2 * fk, EXACT)))
        moments.append(((k, 0, 2), accepted(max(fk - 2, Fraction(0)), EXACT)))
        moments.append(((k, 0, 3), reference(lambda: mp.sqrt(8 / mpf(k)), (), TIGHT)))
        moments.append(((k, 0, 4), accepted(12 / fk, EXACT)))
        moments.append(((k, 0, 5), reference(lambda: gamma_entropy(h, 0.5), (), LOOSE)))
    return [("chi_squared_pdf", "ddd", pdf), ("chi_squared_log_pdf", "ddd", log_pdf), ("chi_squared_cdf", "ddd", cdf),
            ("chi_squared_ccdf", "ddd", ccdf), ("chi_squared_quantile", "ddd", quantile),
            ("chi_squared_cquantile", "ddd", cquantile), ("chi_squared_moments", "ddd", moments)]


def beta_log_pdf(a: float, b: float, x: float):
    A, B, X = mpf(a), mpf(b), mpf(x)
    return (A - 1) * mp.log(X) + (B - 1) * mp.log1p(-X) - sf.log_beta_exact(A, B)


def beta_entropy(a: float, b: float):
    A, B = mpf(a), mpf(b)
    with mp.extraprec(int(mp.log(A + B + 1, 2)) + 16):   # (a + b − 2) ψ(a + b) cancels with the rest
        value = sf.log_beta_exact(A, B) - (A - 1) * mp.digamma(A) - (B - 1) * mp.digamma(B) + (A + B - 2) * mp.digamma(A + B)
    return +value


def beta_inverse(a: float, b: float, p: float, complement: bool):
    """The x with I_x(a, b) = p (1 − I_x(a, b) = p when complement), solved on the smaller side."""
    if p > 0.5:
        return sf.ibeta_inverse_exact(mpf(a), mpf(b), mpf(1 - Fraction(p)), not complement)
    return sf.ibeta_inverse_exact(mpf(a), mpf(b), mpf(p), complement)


def beta_tables(s: Stream) -> list:
    laws = [(2.0, 5.0), (0.5, 0.5), (1.5, 1e8), (30.0, 70.0), (1e-3, 2.0), (2.5, 1e-2), (1e5, 3e5), (1.0, 1.0),
            (1.0, 3.0), (0.2, 50.0), (2.0, 2.0), (12.0, 0.7), (two(-30), 3.0), (3.0, 1.0)]
    laws += [(ef.pow2(s.uniform(-6, 10)), ef.pow2(s.uniform(-6, 10))) for _ in range(4)]
    pdf, log_pdf, cdf, ccdf, quantile, cquantile, moments = [], [], [], [], [], [], []
    for a, b in laws:
        xs = []
        for _ in range(8):
            u = s.word() % 10
            xs.append(s.unit53() if u < 4 else ef.pow2(s.uniform(-60, -1)) if u < 7 else 1 - ef.pow2(s.uniform(-53, -1)))
        m = a / (a + b)                               # IEEE
        xs += [m * f for f in (0.5, 1.0, 2.0)]
        for x in xs:
            if not (0 < x < 1):
                continue
            pdf.append(((a, b, x), reference(lambda: mp.exp(beta_log_pdf(a, b, x)), (), TIGHT)))
            log_pdf.append(((a, b, x), reference(lambda: beta_log_pdf(a, b, x), (), LOOSE)))
            cdf.append(((a, b, x), reference(lambda: sf.ibeta_exact(mpf(a), mpf(b), mpf(x)), (), TIGHT)))
            ccdf.append(((a, b, x), reference(lambda: sf.ibetac_exact(mpf(a), mpf(b), mpf(x)), (), TIGHT)))
        if max(a, b) <= 2 ** 12:
            for p in tail_probabilities(s, 3, 1):
                quantile.append(((a, b, p), reference(lambda: beta_inverse(a, b, p, False), (), TIGHT)))
                cquantile.append(((a, b, p), reference(lambda: beta_inverse(a, b, p, True), (), TIGHT)))
        fa, fb = Fraction(a), Fraction(b)
        n = fa + fb
        moments.append(((a, b, 0), accepted(fa / n, EXACT)))
        moments.append(((a, b, 1), accepted(fa * fb / (n * n * (n + 1)), EXACT)))
        if a > 1 and b > 1:
            moments.append(((a, b, 2), accepted((fa - 1) / (n - 2), EXACT)))
        moments.append(((a, b, 3), reference(lambda: 2 * (mpf(b) - mpf(a)) * mp.sqrt(mpf(a) + mpf(b) + 1)
                                             / ((mpf(a) + mpf(b) + 2) * mp.sqrt(mpf(a) * mpf(b))), (), TIGHT)))
        moments.append(((a, b, 4), accepted(6 * ((fa - fb) ** 2 * (n + 1) - fa * fb * (n + 2)) / (fa * fb * (n + 2) * (n + 3)), EXACT)))
        if (a, b) != (1.0, 1.0):                      # 0: a relative bound would ask for 0 exactly
            moments.append(((a, b, 5), reference(lambda: beta_entropy(a, b), (), LOOSE)))
    return [("beta_pdf", "ddd", pdf), ("beta_log_pdf", "ddd", log_pdf), ("beta_cdf", "ddd", cdf),
            ("beta_ccdf", "ddd", ccdf), ("beta_quantile", "ddd", quantile), ("beta_cquantile", "ddd", cquantile),
            ("beta_moments", "ddd", moments)]


def student_tail(nu: float, t: float):
    """P(T > |t|) = I_x(ν/2, ½)/2, x = ν/(ν + t²)."""
    n, tt = mpf(nu), mpf(t) ** 2
    return sf.ibeta_exact(n / 2, mpf(1) / 2, n / (n + tt)) / 2


def student_log_pdf(nu: float, t: float):
    n = mpf(nu)
    c = mp.loggamma((n + 1) / 2) - mp.loggamma(n / 2) - mp.log(n * mp.pi) / 2
    return c - (n + 1) / 2 * mp.log1p(mpf(t) ** 2 / n)


def student_quantile(nu: float, p: float):
    """The t with P(T ≤ t) = p: I_x(ν/2, ½) = 2 min(p, 1 − p), t² = ν (1 − x)/x."""
    tail = min(Fraction(p), 1 - Fraction(p))
    n = mpf(nu)
    x = sf.ibeta_inverse_exact(n / 2, mpf(1) / 2, mpf(2 * tail), False)
    t = mp.sqrt(n * (1 - x) / x)
    return -t if p < 0.5 else t


def student_entropy(nu: float):
    n = mpf(nu)
    h, half = n / 2, mpf(1) / 2
    with mp.extraprec(int(mp.log(n + 1, 2)) + 16):
        value = (h + half) * (mp.digamma(h + half) - mp.digamma(h)) + mp.log(n) / 2 + \
                (mp.loggamma(h) + mp.loggamma(half) - mp.loggamma(h + half))
    return +value


def student_t_tables(s: Stream) -> list:
    nus = [1.0, 2.0, 5.0, 0.5, 30.0, 1e3, 3.7, 1e4, two(-20), two(30), 4.0] + [ef.pow2(s.uniform(-4, 10)) for _ in range(3)]
    pdf, log_pdf, cdf, ccdf, quantile, cquantile, moments = [], [], [], [], [], [], []
    for nu in nus:
        for _ in range(8):
            t = s.sign() * ef.pow2(s.uniform(-30, 30))
            pdf.append(((nu, 0, t), reference(lambda: mp.exp(student_log_pdf(nu, t)), (), TIGHT)))
            log_pdf.append(((nu, 0, t), reference(lambda: student_log_pdf(nu, t), (), LOOSE)))
            cdf.append(((nu, 0, t), reference(lambda: student_tail(nu, t) if t < 0 else 1 - student_tail(nu, t), (), TIGHT)))
            ccdf.append(((nu, 0, t), reference(lambda: student_tail(nu, t) if t > 0 else 1 - student_tail(nu, t), (), TIGHT)))
        if nu <= 2 ** 13:
            for p in tail_probabilities(s, 3, 1):
                if p == 0.5:
                    continue
                quantile.append(((nu, 0, p), reference(lambda: student_quantile(nu, p), (), TIGHT)))
                cquantile.append(((nu, 0, p), reference(lambda: -student_quantile(nu, p), (), TIGHT)))
        fn = Fraction(nu)
        if nu > 2:
            moments.append(((nu, 0, 1), accepted(fn / (fn - 2), EXACT)))
        if nu > 4:
            moments.append(((nu, 0, 4), accepted(6 / (fn - 4), EXACT)))
        moments.append(((nu, 0, 5), reference(lambda: student_entropy(nu), (), LOOSE)))
    return [("student_t_pdf", "ddd", pdf), ("student_t_log_pdf", "ddd", log_pdf), ("student_t_cdf", "ddd", cdf),
            ("student_t_ccdf", "ddd", ccdf), ("student_t_quantile", "ddd", quantile),
            ("student_t_cquantile", "ddd", cquantile), ("student_t_moments", "ddd", moments)]


def fisher_f_side(d1: float, d2: float, x: float, upper: bool):
    """P(X ≤ x) = I_u(a, b) (or 1 − I_u(a, b)), u = d₁x/(d₁x + d₂), a = d₁/2, b = d₂/2: in the variable
    u, or w = 1 − u = d₂/(d₁x + d₂) with the parameters exchanged, whichever stays below 1/2."""
    D1, D2, X = mpf(d1), mpf(d2), mpf(x)
    s = D1 * X + D2
    a, b = D1 / 2, D2 / 2
    if D1 * X <= D2:
        u = D1 * X / s
        return sf.ibetac_exact(a, b, u) if upper else sf.ibeta_exact(a, b, u)
    w = D2 / s
    return sf.ibeta_exact(b, a, w) if upper else sf.ibetac_exact(b, a, w)


def fisher_f_log_pdf(d1: float, d2: float, x: float):
    D1, D2, X = mpf(d1), mpf(d2), mpf(x)
    a, b = D1 / 2, D2 / 2
    return a * mp.log(D1 / D2) + (a - 1) * mp.log(X) - (a + b) * mp.log1p(D1 * X / D2) - sf.log_beta_exact(a, b)


def fisher_f_quantile(d1: float, d2: float, p: float, upper: bool):
    """x = d₂u/(d₁(1 − u)), u solved by beta_inverse in the variable that stays below 1/2."""
    a, b = mpf(d1) / 2, mpf(d2) / 2
    half = mpf(1) / 2
    target = Fraction(p) if not upper else 1 - Fraction(p)   # I_u(a, b) = target
    small = mpf(float(min(target, 1 - target)))              # exact: p, or 1 − p when it is ≤ 1/2
    above = target > Fraction(1, 2)                          # the side 1 − I_u(a, b) is the smaller
    in_u = small >= sf.ibetac_exact(a, b, half) if above else small <= sf.ibeta_exact(a, b, half)
    if in_u:
        u = sf.ibeta_inverse_exact(a, b, small, above)
        return mpf(d2) * u / (mpf(d1) * (1 - u))
    w = sf.ibeta_inverse_exact(b, a, small, not above)       # I_w(b, a) = 1 − target
    return mpf(d2) * (1 - w) / (mpf(d1) * w)


def fisher_f_entropy(d1: float, d2: float):
    a, b = mpf(d1) / 2, mpf(d2) / 2
    with mp.extraprec(int(mp.log(a + b + 1, 2)) + 16):
        value = mp.log(b / a) + sf.log_beta_exact(a, b) + (1 - a) * mp.digamma(a) - (1 + b) * mp.digamma(b) + \
            (a + b) * mp.digamma(a + b)
    return +value


def fisher_f_tables(s: Stream) -> list:
    laws = [(5.0, 10.0), (1.0, 1.0), (2.0, 7.0), (30.0, 3.0), (0.5, 40.0), (100.0, 200.0), (2.0, 2.0), (9.0, 12.5),
            (two(-20), 3.0), (4.0, two(30))]
    laws += [(ef.pow2(s.uniform(-3, 12)), ef.pow2(s.uniform(-3, 12))) for _ in range(3)]
    pdf, log_pdf, cdf, ccdf, quantile, cquantile, moments = [], [], [], [], [], [], []
    for d1, d2 in laws:
        for _ in range(8):
            x = ef.pow2(s.uniform(-30, 30))
            pdf.append(((d1, d2, x), reference(lambda: mp.exp(fisher_f_log_pdf(d1, d2, x)), (), TIGHT)))
            log_pdf.append(((d1, d2, x), reference(lambda: fisher_f_log_pdf(d1, d2, x), (), LOOSE)))
            cdf.append(((d1, d2, x), reference(lambda: fisher_f_side(d1, d2, x, False), (), TIGHT)))
            ccdf.append(((d1, d2, x), reference(lambda: fisher_f_side(d1, d2, x, True), (), TIGHT)))
        if max(d1, d2) <= 2 ** 13:
            for p in tail_probabilities(s, 3, 1):
                quantile.append(((d1, d2, p), reference(lambda: fisher_f_quantile(d1, d2, p, False), (), TIGHT)))
                cquantile.append(((d1, d2, p), reference(lambda: fisher_f_quantile(d1, d2, p, True), (), TIGHT)))
        f1, f2 = Fraction(d1), Fraction(d2)
        if d2 > 2:
            moments.append(((d1, d2, 0), accepted(f2 / (f2 - 2), EXACT)))
        if d2 > 4:
            moments.append(((d1, d2, 1), accepted(2 * f2 ** 2 * (f1 + f2 - 2) / (f1 * (f2 - 2) ** 2 * (f2 - 4)), EXACT)))
        if d1 > 2:
            moments.append(((d1, d2, 2), accepted((f1 - 2) / f1 * f2 / (f2 + 2), EXACT)))
        if d2 > 6:
            moments.append(((d1, d2, 3), reference(lambda: (2 * mpf(d1) + mpf(d2) - 2) * mp.sqrt(8 * (mpf(d2) - 4))
                                                   / ((mpf(d2) - 6) * mp.sqrt(mpf(d1) * (mpf(d1) + mpf(d2) - 2))), (), TIGHT)))
        if d2 > 8:
            moments.append(((d1, d2, 4), accepted(12 * (f1 * (5 * f2 - 22) * (f1 + f2 - 2) + (f2 - 4) * (f2 - 2) ** 2)
                                                  / (f1 * (f2 - 6) * (f2 - 8) * (f1 + f2 - 2)), EXACT)))
        moments.append(((d1, d2, 5), reference(lambda: fisher_f_entropy(d1, d2), (), LOOSE)))
    return [("fisher_f_pdf", "ddd", pdf), ("fisher_f_log_pdf", "ddd", log_pdf), ("fisher_f_cdf", "ddd", cdf),
            ("fisher_f_ccdf", "ddd", ccdf), ("fisher_f_quantile", "ddd", quantile), ("fisher_f_cquantile", "ddd", cquantile),
            ("fisher_f_moments", "ddd", moments)]


FAMILIES = [discrete_uniform_tables, bernoulli_tables, binomial_tables, geometric_tables, poisson_tables,
            uniform_tables, exponential_tables, normal_tables, gamma_tables, chi_squared_tables, beta_tables,
            student_t_tables, fisher_f_tables]


def word_of(kind: str, v) -> int:
    if kind == "i":
        return int(v) & MASK
    return F.bits(float(v))


def vectors() -> str:
    out = ["// Reference vectors of the probability laws over double, generated by\n"
           f"// {GENERATOR} with mpmath and exact rationals (charter §2.2, rank 1): do not edit, run the\n"
           "// script; the CI's References job checks that this file is what it writes. Each case: the\n"
           "// parameters a, b of the law and the argument x as 64-bit words (a double's bit pattern, or a\n"
           "// two's complement integer, as the table's comment says), the bit pattern of the correct\n"
           "// rounding of the value, and how many doubles below and above it the published guarantee\n"
           "// accepts (0 and 0: the correct rounding). A table of moments holds in x the number of the\n"
           "// moment: 0 mean, 1 variance, 2 excess kurtosis or entropy, 3 skewness or entropy (the laws of\n"
           "// S23, see each); for the gamma family (S24): 0 mean, 1 variance, 2 mode, 3 skewness, 4 excess\n"
           "// kurtosis, 5 entropy.\n",
           "#pragma once\n\n#include <cstdint>\n\nnamespace lever::test::probability_vectors {\n\n",
           "struct law_case {\n    std::uint64_t a, b, x, rounded;\n    std::int64_t below, above;\n};\n\n"]
    for number, family in enumerate(FAMILIES, 1):
        for name, kinds, cases in family(Stream(number)):
            names = {"d": "double", "i": "integer"}
            out.append(f"// {name}: a {names[kinds[0]]}, b {names[kinds[1]]}, x {names[kinds[2]]}\n")
            out.append(f"inline constexpr law_case {name}[] = {{\n")
            for args, (rounded, below, above) in cases:
                words = [word_of(k, v) for k, v in zip(kinds, args)]
                out.append("    {" + ", ".join(F.literal(w) for w in words) + f", {F.literal(rounded)}, {below}, {above}}},\n")
            out.append("};\n\n")
    out.append("} // namespace lever::test::probability_vectors\n")
    return "".join(out)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed file instead of writing it")
    args = parser.parse_args(argv)
    text = vectors()
    name = VECTORS.relative_to(ROOT)
    if args.check:
        committed = VECTORS.read_text(encoding="utf-8") if VECTORS.exists() else ""
        if committed != text:
            print(f"{name} differs from what {GENERATOR} writes: run the script and commit the result.")
            return 1
        print(f"{name} is up to date ({len(text):,} bytes).")
        return 0
    VECTORS.parent.mkdir(parents=True, exist_ok=True)
    VECTORS.write_text(text, encoding="utf-8")
    print(f"Wrote {name} ({len(text):,} bytes).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
