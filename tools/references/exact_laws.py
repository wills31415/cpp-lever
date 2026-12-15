#!/usr/bin/env python3
"""Reference vectors of the exact discrete laws of design/decisions.md S85 (hypergeometric, negative
binomial, beta-binomial over lever::rational), computed with Python's fractions.Fraction and
math.comb, an independent exact implementation (charter §2.2, rank 1).

    exact_laws.py           write tests/probability/exact_laws_vectors.hpp
    exact_laws.py --check   regenerate in memory and compare with the committed file (exit 1 if
                            they differ); run by the CI's References job

The masses are computed here by other formulas than the library's:

- hypergeometric(N, K, n): C(K, k) C(N − K, n − k) / C(N, n) with math.comb (the library takes the
  binomial coefficients of lever::combinatorics, then each mass from the previous one);
- negative binomial(r, p): C(k + r − 1, k) p^r (1 − p)^k with math.comb;
- beta-binomial(n, α, β): as the mixture it is, E[C(n, k) P^k (1 − P)^(n − k)] for P of the beta law
  (α, β), expanded as Σⱼ C(n − k, j) (−1)^j E[P^(k + j)] with E[P^m] = Π_{i < m} (α + i)/(α + β + i)
  (the library multiplies rising factorials instead).

For each law: the masses and the distribution function at 8 consecutive points from below the
support, the quantiles at u = 1/7, 1/2, 9/10, the mean and the variance (computed from the masses
here, summed over the support — the negative binomial's over 0, …, 2000, with the closed forms checked
against the partial sums). Deterministic (charter R1): fixed parameters, then draws of SplitMix64 of a
fixed seed (tools/references/integer.py). Standard library only.
"""

from __future__ import annotations

import argparse
import sys
from fractions import Fraction
from math import comb
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from integer import Stream  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "tests" / "probability" / "exact_laws_vectors.hpp"
POINTS = 8
US = [Fraction(1, 7), Fraction(1, 2), Fraction(9, 10)]
HYPERGEOMETRIC, NEGATIVE_BINOMIAL, BETA_BINOMIAL = 0, 1, 2


def hypergeometric(N: int, K: int, n: int):
    def pmf(k: int) -> Fraction:
        if k < 0 or k > n or k > K or n - k > N - K:
            return Fraction(0)
        return Fraction(comb(K, k) * comb(N - K, n - k), comb(N, n))
    return pmf, max(0, n - (N - K)), min(n, K)


def negative_binomial(r: int, p: Fraction):
    def pmf(k: int) -> Fraction:
        if k < 0:
            return Fraction(0)
        if r == 0:
            return Fraction(1 if k == 0 else 0)
        return comb(k + r - 1, k) * p**r * (1 - p) ** k
    return pmf, 0, None


def beta_moment(a: Fraction, b: Fraction, m: int) -> Fraction:
    value = Fraction(1)
    for i in range(m):
        value *= (a + i) / (a + b + i)
    return value


def beta_binomial(n: int, a: Fraction, b: Fraction):
    def pmf(k: int) -> Fraction:
        if k < 0 or k > n:
            return Fraction(0)
        return comb(n, k) * sum(comb(n - k, j) * (-1) ** j * beta_moment(a, b, k + j) for j in range(n - k + 1))
    return pmf, 0, n


def moments(pmf, low: int, high: int | None) -> tuple[Fraction, Fraction]:
    top = high if high is not None else 2000
    first = sum(k * pmf(k) for k in range(low, top + 1))
    second = sum(k * k * pmf(k) for k in range(low, top + 1))
    return first, second - first * first


def cases() -> list[tuple[int, list[int], list[Fraction]]]:
    stream = Stream(85)
    found: list[tuple[int, list[int], list[Fraction]]] = []
    for N, K, n in [(52, 13, 5), (10, 0, 3), (10, 10, 3), (10, 4, 10), (0, 0, 0), (1, 1, 1), (20, 7, 12), (7, 3, 5)]:
        found.append((HYPERGEOMETRIC, [N, K, n], []))
    for _ in range(8):
        N = stream.below(31)
        found.append((HYPERGEOMETRIC, [N, stream.below(N + 1), stream.below(N + 1)], []))
    ps = [Fraction(1, 2), Fraction(1, 3), Fraction(1), Fraction(3, 4), Fraction(1, 10), Fraction(2, 7)]
    for r, p in [(3, Fraction(1, 2)), (0, Fraction(1, 3)), (1, Fraction(1, 6)), (4, Fraction(1))]:
        found.append((NEGATIVE_BINOMIAL, [r], [p]))
    for _ in range(8):
        found.append((NEGATIVE_BINOMIAL, [stream.below(8)], [stream.pick(ps)]))
    shapes = [Fraction(1, 2), Fraction(1), Fraction(3, 2), Fraction(2), Fraction(1, 3), Fraction(5)]
    for n, a, b in [(4, Fraction(1, 2), Fraction(3, 2)), (0, Fraction(2), Fraction(5)), (6, Fraction(1), Fraction(1))]:
        found.append((BETA_BINOMIAL, [n], [a, b]))
    for _ in range(8):
        found.append((BETA_BINOMIAL, [stream.below(11)], [stream.pick(shapes), stream.pick(shapes)]))
    return found


def law_of(kind: int, integers: list[int], fractions: list[Fraction]):
    if kind == HYPERGEOMETRIC:
        return hypergeometric(*integers)
    if kind == NEGATIVE_BINOMIAL:
        return negative_binomial(integers[0], fractions[0])
    return beta_binomial(integers[0], *fractions)


def closed_moments(kind: int, integers: list[int], fractions: list[Fraction]) -> tuple[Fraction, Fraction] | None:
    """The closed forms of the negative binomial, whose support is infinite: checked against the
    partial sums over 0, …, 2000 (their tail is far below 1/1000 for the parameters here)."""
    if kind != NEGATIVE_BINOMIAL:
        return None
    r, p = integers[0], fractions[0]
    return r * (1 - p) / p, r * (1 - p) / (p * p)


def row(kind: int, integers: list[int], fractions: list[Fraction]) -> str:
    pmf, low, high = law_of(kind, integers, fractions)
    total = sum(pmf(k) for k in range(low, (high if high is not None else 2000) + 1))
    mean, variance = moments(pmf, low, high)
    closed = closed_moments(kind, integers, fractions)
    if closed is not None:
        assert abs(closed[0] - mean) < Fraction(1, 1000) and abs(closed[1] - variance) < Fraction(1, 1000)
        mean, variance = closed
    else:
        assert total == 1
    first = low - 2
    masses = [pmf(k) for k in range(first, first + POINTS)]
    cumulative, cdf = Fraction(0), []
    for m in masses:
        cumulative += m
        cdf.append(cumulative)
    quantiles = []
    for u in US:
        k, f = low, pmf(low)
        while f < u:
            k += 1
            f += pmf(k)
        quantiles.append(k)
    ints = (integers + [0, 0, 0])[:3]
    texts = [str(x) for x in (fractions + [Fraction(0), Fraction(0)])[:2]]
    quote = lambda values: ", ".join(f'"{v}"' for v in values)
    return (f"    {{{kind}, {{{', '.join(map(str, ints))}}}, {{{quote(texts)}}}, \"{mean}\", \"{variance}\", {first},\n"
            f"     {{{quote(masses)}}},\n     {{{quote(cdf)}}},\n     {{{', '.join(map(str, quantiles))}}}}},")


def render() -> str:
    rows = [row(*c) for c in cases()]
    return f"""// Reference vectors of the exact discrete laws (hypergeometric, negative binomial, beta-binomial),
// generated by tools/references/exact_laws.py from Python's fractions.Fraction and math.comb, an
// independent implementation (charter §2.2). Do not edit: run the script to regenerate; the CI's
// References job checks that this file is what the script writes.
#pragma once

#include <cstdint>
#include <string_view>

namespace lever::test::exact_law_vectors {{

inline constexpr int hypergeometric = 0, negative_binomial = 1, beta_binomial = 2;
inline constexpr std::string_view quantile_points[3] = {{"1/7", "1/2", "9/10"}};

// The law: hypergeometric {{N, K, n}}; negative binomial {{r}}, {{p}}; beta-binomial {{n}}, {{α, β}}. Its
// mean and variance; the masses and the distribution function at first, first + 1, …, first + 7; the
// quantiles at 1/7, 1/2 and 9/10.
struct law_case {{
    int law;
    std::int64_t integers[3];
    std::string_view fractions[2];
    std::string_view mean, variance;
    std::int64_t first;
    std::string_view pmf[{POINTS}], cdf[{POINTS}];
    std::int64_t quantiles[3];
}};

inline constexpr law_case law_cases[] = {{
{chr(10).join(rows)}
}};

}} // namespace lever::test::exact_law_vectors
"""


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed file instead of writing it")
    args = parser.parse_args(argv)
    text = render()
    if args.check:
        committed = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if committed != text:
            print(f"{OUTPUT.relative_to(ROOT)} differs from what tools/references/exact_laws.py writes: "
                  f"run the script and commit the result.")
            return 1
        print(f"{OUTPUT.relative_to(ROOT)} is up to date ({len(text):,} bytes).")
        return 0
    OUTPUT.write_text(text, encoding="utf-8")
    print(f"Wrote {OUTPUT.relative_to(ROOT)} ({len(text):,} bytes).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
