#!/usr/bin/env python3
# /// script
# requires-python = ">=3.11"
# dependencies = ["sympy==1.14.0"]
# ///
"""Reference vectors of lever::matrix, computed with SymPy's matrices over QQ and GF(p), an
independent implementation (charter §2.2).

    uv run tools/references/matrices.py           write tests/linear_algebra/matrix_vectors.hpp
    uv run tools/references/matrices.py --check   regenerate in memory and compare with the committed
                                                  file (exit 1 if it differs); run by the CI's
                                                  References job

For each matrix a (up to 7 × 7, full rank or not, square or not) and right-hand side b: the rank, the
reduced row echelon form, the determinant and the inverse (square a), a basis of the kernel (from
SymPy's reduced form: the free variables set to 1 in turn) and of the image (the pivot columns of a), and a
solution of a x = b with the free variables set to 0, or none; the products a · c for a matrix c.
Over QQ, GF(7) and GF(2^61 − 1). A matrix is written "rows columns|a b c;d e f" (rows separated by
semicolons, rationals as p/q, residues in [0, p)). Deterministic (charter R1): SplitMix64 of a fixed
seed, a stream number and a counter; the file is the same everywhere.
"""

from __future__ import annotations

import argparse
import sys
from fractions import Fraction
from pathlib import Path

from sympy import GF, QQ
from sympy.polys.matrices import DomainMatrix

sys.path.insert(0, str(Path(__file__).resolve().parent))
from integer import Stream  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "tests" / "linear_algebra" / "matrix_vectors.hpp"
PRIMES = [7, (1 << 61) - 1]


def cell(x, p: int | None) -> str:
    if p is not None:
        return str(int(x) % p)
    f = x if isinstance(x, Fraction) else Fraction(int(x.numerator), int(x.denominator))
    return str(f.numerator) if f.denominator == 1 else f"{f.numerator}/{f.denominator}"


def show(rows: list[list], columns: int, p: int | None = None) -> str:
    return '"' + f"{len(rows)} {columns}|" + ";".join(" ".join(cell(x, p) for x in row) for row in rows) + '"'


def random_matrix(s: Stream, m: int, n: int, rank: int, p: int | None) -> list[list]:
    """An m × n matrix of rank at most `rank`: a product of m × rank and rank × n factors."""
    def entry():
        return s.word() % p if p is not None else Fraction(int(s.below(19)) - 9, 1 + s.below(4))
    left = [[entry() for _ in range(rank)] for _ in range(m)]
    right = [[entry() for _ in range(n)] for _ in range(rank)]
    zero = 0 if p is not None else Fraction(0)
    product = [[sum((left[i][k] * right[k][j] for k in range(rank)), zero) for j in range(n)] for i in range(m)]
    return [[x % p for x in row] for row in product] if p is not None else product


def to_domain(rows: list[list], n: int, p: int | None) -> DomainMatrix:
    domain = GF(p) if p is not None else QQ
    return DomainMatrix([[domain(int(x)) if p is not None else domain(x.numerator, x.denominator) for x in row]
                         for row in rows], (len(rows), n), domain)


def to_rows(d: DomainMatrix) -> list[list]:
    m, n = d.shape
    return [[d[i, j].element for j in range(n)] for i in range(m)]


def solution(a: DomainMatrix, b: DomainMatrix) -> list[list] | None:
    """The solution with the free variables set to 0, from the reduced form of [a | b]."""
    m, n = a.shape
    k = b.shape[1]
    reduced, pivots = a.hstack(b).rref()
    if any(j >= n for j in pivots):
        return None
    zero = a.domain.zero
    x = [[zero for _ in range(k)] for _ in range(n)]
    for r, j in enumerate(pivots):
        for c in range(k):
            x[j][c] = reduced[r, n + c].element
    return x


def rows(stream: int, p: int | None) -> list[tuple[str, ...]]:
    s = Stream(stream)
    shapes = [(1, 1, 1), (1, 1, 0), (2, 2, 2), (2, 2, 1), (3, 3, 3), (3, 3, 2), (2, 3, 2), (3, 2, 2), (4, 4, 4),
              (4, 4, 3), (3, 5, 2), (5, 3, 3), (6, 6, 6), (6, 6, 5), (7, 7, 7), (1, 4, 1), (4, 1, 1), (0, 0, 0)]
    while len(shapes) < 36:
        m, n = 1 + s.below(6), 1 + s.below(6)
        shapes.append((m, n, s.below(min(m, n) + 1)))
    result = []
    for m, n, r in shapes:
        a_rows = random_matrix(s, m, n, r, p)
        a = to_domain(a_rows, n, p)
        k = 1 + s.below(2)
        if s.below(2) and m > 0:                     # a consistent right-hand side: a times something
            y = to_domain(random_matrix(s, n, k, max(1, min(n, k)), p), k, p)
            b = a.matmul(y)
        else:
            b = to_domain(random_matrix(s, m, k, min(m, k), p), k, p)
        c = to_domain(random_matrix(s, n, 2, 2, p), 2, p)
        reduced, pivots = a.rref()
        rank = len(pivots)
        if m == n:
            determinant = cell(a.det(), p) if m > 0 else "1"
            inverse = show(to_rows(a.inv()), n, p) if rank == n and m > 0 else ('"0 0|"' if m == 0 else '""')
        else:
            determinant, inverse = "0", '""'
        # The kernel from SymPy's reduced form: for each free column j, the vector with 1 at j and
        # −reduced[r][j] at the pivot of row r (SymPy's own nullspace scales its vectors over GF(p)).
        free = [j for j in range(n) if j not in pivots]
        kernel = [[(a.domain.one if i == j else -reduced[pivots.index(i), j].element if i in pivots else a.domain.zero)
                   for j in free] for i in range(n)]
        image = [[a[i, j].element for j in pivots] for i in range(m)]
        x = solution(a, b)
        result.append((show(a_rows, n, p), str(rank), show(to_rows(reduced), n, p), f'"{determinant}"', inverse,
                       show(kernel, n - rank, p),
                       show(image, rank, p), show(to_rows(b), k, p),
                       show(x, k, p) if x is not None else '""', show(to_rows(c), 2, p),
                       show(to_rows(a.matmul(c)), 2, p)))
    return result


def array(name: str, kind: str, table: list[tuple]) -> str:
    lines = [f"inline constexpr {kind} {name}[] = {{"]
    lines += ["    {" + ", ".join(row) + "}," for row in table]
    lines.append("};")
    return "\n".join(lines)


def generate() -> str:
    sections = [array("rational_cases", "case_", rows(31, None))]
    sections += [array(f"modular_cases_{p}", "case_", rows(32 + i, p)) for i, p in enumerate(PRIMES)]
    header = """\
// Reference vectors of lever::matrix, generated by tools/references/matrices.py from SymPy's matrices
// over QQ and GF(p), an independent implementation (charter §2.2). Do not edit: run the script to
// regenerate; the CI's References job checks that this file is what the script writes. A matrix is
// "rows columns|a b c;d e f"; "" where there is none (the inverse of a singular matrix, the solution of
// an inconsistent system).
#pragma once

#include <string_view>

namespace lever::test::matrix_vectors {

// a, its rank, its reduced row echelon form, det and inverse (square a), bases of the kernel and the
// image, b and a solution of a x = b, c and a · c.
struct case_ { std::string_view a; int rank; std::string_view reduced, determinant, inverse, kernel, image, b, solution, c, product; };

"""
    return header + "\n\n".join(sections) + "\n\n} // namespace lever::test::matrix_vectors\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed file instead of writing it")
    args = parser.parse_args(argv)
    text_ = generate()
    if args.check:
        committed = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if committed != text_:
            print(f"{OUTPUT.relative_to(ROOT)} differs from what tools/references/matrices.py writes: "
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
