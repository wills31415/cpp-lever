#!/usr/bin/env python3
# /// script
# requires-python = ">=3.11"
# dependencies = ["sympy==1.14.0"]
# ///
"""Reference vectors of lever::modular, lever::is_prime and lever::crt, computed with Python's int and
SymPy, independent implementations (charter §2.2).

    uv run tools/references/modular.py           write tests/modular/vectors.hpp
    uv run tools/references/modular.py --check   regenerate in memory and compare with the committed
                                                 file (exit 1 if it differs); run by the CI's
                                                 References job

Arithmetic: Python's int, reduced with %, and pow(a, k, n) (pow(a, -1, n) for the inverse, a
ValueError for a residue that is not a unit). Primality: sympy.isprime (Baillie–PSW, an algorithm other
than the library's Miller–Rabin with twelve bases), on special numbers (Carmichael numbers, strong
pseudoprimes to several bases, primes and squares of primes near 2^32 and 2^64) and on draws.
Chinese remainders: sympy.ntheory.modular.solve_congruence (moduli not coprime, systems without a
solution). Deterministic (charter R1): SplitMix64 of a fixed seed, a stream number and a counter; the
file is the same everywhere.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

from sympy import isprime, nextprime, prevprime
from sympy.ntheory.modular import solve_congruence

sys.path.insert(0, str(Path(__file__).resolve().parent))
from integer import MASK, WORD, Stream, magnitude, text  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "tests" / "modular" / "vectors.hpp"

# The moduli of the arithmetic vectors; tests/modular/arithmetic.cpp instantiates lever::modular<n>
# for each of them (the list is a compile-time sequence there).
MODULI = [1, 2, 3, 7, 12, 256, 1_000_000_007, (1 << 31) - 1, (1 << 32) - 5, 1 << 32, (1 << 32) + 15,
          (1 << 61) - 1, 1 << 63, (1 << 63) + 1, WORD - 59, WORD - 1]

# Composite numbers that fool weaker tests: Carmichael numbers, the least strong pseudoprimes to the
# first k prime bases (OEIS A014233), and 3825123056546413051, a strong pseudoprime to bases 2 to 23.
PSEUDOPRIMES = [561, 1105, 1729, 2465, 2821, 6601, 8911, 2047, 1_373_653, 25_326_001, 3_215_031_751,
                2_152_302_898_747, 3_474_749_660_383, 341_550_071_728_321, 3_825_123_056_546_413_051]


def chernick(count: int) -> list[int]:
    """Carmichael numbers (6k + 1)(12k + 1)(18k + 1), the three factors prime (J. Chernick, 1939),
    the largest below 2^64."""
    found, k = [], 237_000
    while len(found) < count:
        factors = (6 * k + 1, 12 * k + 1, 18 * k + 1)
        if factors[0] * factors[1] * factors[2] < WORD and all(isprime(f) for f in factors):
            found.append(factors[0] * factors[1] * factors[2])
        k -= 1
    return found


def primality_values() -> list[int]:
    values = list(range(0, 100))
    values += PSEUDOPRIMES + chernick(3)
    for edge in (1 << 32, 1 << 63, WORD):
        p = prevprime(edge)
        values += [p, p - 2, edge - 1, edge + 1 if edge < WORD else WORD - 1]
    for edge in (1 << 16, 1 << 31, 1 << 32):
        p, q = prevprime(edge), nextprime(edge)
        values += [p * p, p * q, q * q] if q * q < WORD else [p * p, p * q]
    values += [(1 << 61) - 1, (1 << 31) - 1, 1_000_000_007, 998_244_353, 4_294_967_291]
    s = Stream(1)
    while len(values) < 400:
        x = s.word() | 1
        values.append(x)
        values.append(prevprime(x) if x > 3 else 2)
    seen: set[int] = set()
    return [v for v in values if v < WORD and not (v in seen or seen.add(v))]


def residues(s: Stream, n: int, count: int) -> list[int]:
    special = sorted({0, 1 % n, (n - 1) % n, n // 2, (n + 1) // 2 % n})
    return special + [s.word() % n for _ in range(count)]


def arithmetic_rows() -> list[tuple[str, ...]]:
    s = Stream(2)
    rows = []
    for n in MODULI:
        values = residues(s, n, 10)
        for a in values:
            for b in (values[(len(rows) + 3) % len(values)], s.word() % n):
                try:
                    inverse = pow(a, -1, n)
                    unit = True
                except ValueError:
                    inverse, unit = 0, False
                k = s.pick([0, 1, 2, 3, 64, 65537, MASK >> 1, -1, -2, -65537, -(1 << 63)])
                if k < 0 and not unit:
                    k = -k if k != -(1 << 63) else MASK >> 1
                power = pow(a, k, n)
                rows.append((f"{n}u", f"{a}u", f"{b}u", f"{(a + b) % n}u", f"{(a - b) % n}u", f"{a * b % n}u",
                             "true" if unit else "false", f"{inverse}u", signed64(k), f"{power}u"))
    return rows


def signed64(k: int) -> str:
    return "INT64_MIN" if k == -(1 << 63) else f"{k}"


def reduction_rows() -> list[tuple[str, ...]]:
    s = Stream(3)
    rows = []
    for n in MODULI:
        for size in (0, 1, 2, 3, 5, 9):
            x = magnitude(s, size)
            for value in (x, -x):
                rows.append((f"{n}u", text(value), f"{value % n}u"))
        for machine in (-(1 << 63), -1, (1 << 63) - 1):
            rows.append((f"{n}u", text(machine), f"{machine % n}u"))
    return rows


def crt_rows() -> list[tuple[str, ...]]:
    s = Stream(4)
    systems = [[(2, 3), (3, 5), (2, 7)], [(1, 4), (2, 6)], [(3, 4), (5, 6)], [], [(5, 1)], [(-1, 7)],
               [(WORD - 1, WORD), (0, WORD - 1)], [(1, 1 << 200), (2, (1 << 200) + 1)]]
    while len(systems) < 40:
        k = 1 + s.below(4)
        moduli = [1 + (magnitude(s, s.pick([1, 1, 2])) if s.below(3) == 0 else s.below(1000)) for _ in range(k)]
        if s.below(2):                                   # a consistent system: the residues of one x
            x = magnitude(s, 3)
            system = [(x % m - s.below(2) * m, m) for m in moduli]
        else:
            system = [(s.word() - (1 << 63), m) for m in moduli]
        systems.append(system)
    rows = []
    for system in systems:
        if system:
            solved = solve_congruence(*[(r, m) for r, m in system])
        else:
            solved = (0, 1)
        padded = system + [(0, 1)] * (4 - len(system))
        cells = [f"{len(system)}", "{" + ", ".join(f"{{{text(r)}, {text(m)}}}" for r, m in padded) + "}"]
        if solved is None:
            cells += ["false", '"0"', '"1"']
        else:
            residue, modulus = solved
            cells += ["true", text(residue % modulus), text(modulus)]
        rows.append(tuple(cells))
    return rows


def array(name: str, kind: str, rows: list[tuple]) -> str:
    lines = [f"inline constexpr {kind} {name}[] = {{"]
    lines += ["    {" + ", ".join(row) + "}," for row in rows]
    lines.append("};")
    return "\n".join(lines)


def generate() -> str:
    sections = [
        "inline constexpr std::uint64_t moduli[] = {" + ", ".join(f"{n}u" for n in MODULI) + "};",
        array("primality_cases", "primality",
              [(f"{n}u", "true" if isprime(n) else "false") for n in primality_values()]),
        array("arithmetic_cases", "arithmetic", arithmetic_rows()),
        array("reduction_cases", "reduction", reduction_rows()),
        array("crt_cases", "chinese", crt_rows()),
    ]
    header = """\
// Reference vectors of lever::modular, lever::is_prime and lever::crt, generated by
// tools/references/modular.py from Python's int and SymPy, independent implementations (charter §2.2).
// Do not edit: run the script to regenerate; the CI's References job checks that this file is what
// the script writes. Big integers in signed hexadecimal ("-1f").
#pragma once

#include <cstdint>
#include <string_view>

namespace lever::test::modular_vectors {

struct primality { std::uint64_t n; bool prime; };
// a, b in [0, n): a + b, a − b, a · b; whether a is a unit and its inverse (0 if none); a^k.
struct arithmetic { std::uint64_t n, a, b, sum, difference, product; bool unit; std::uint64_t inverse; std::int64_t k; std::uint64_t power; };
struct reduction { std::uint64_t n; std::string_view value; std::uint64_t residue; };  // residue of value
struct congruence_text { std::string_view residue, modulus; };
// The first `count` congruences; solvable, and then the solution residue mod modulus.
struct chinese { int count; congruence_text system[4]; bool solvable; std::string_view residue, modulus; };

"""
    return header + "\n\n".join(sections) + "\n\n} // namespace lever::test::modular_vectors\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed file instead of writing it")
    args = parser.parse_args(argv)
    text_ = generate()
    if args.check:
        committed = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if committed != text_:
            print(f"{OUTPUT.relative_to(ROOT)} differs from what tools/references/modular.py writes: "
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
