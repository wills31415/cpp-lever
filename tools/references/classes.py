#!/usr/bin/env python3
# /// script
# requires-python = ">=3.11"
# dependencies = ["sympy==1.14.0"]
# ///
"""Reference vectors of the classes of objects of lever::combinatorics, computed with Python's
itertools and SymPy, independent implementations (charter §2.2).

    uv run tools/references/classes.py           write tests/combinatorics/classes_vectors.hpp
    uv run tools/references/classes.py --check   regenerate in memory and compare with the committed
                                                 file (exit 1 if it differs); run by the CI's
                                                 References job

The listings, whole, of the small classes, in the order of a dictionary: the words of length k on n
letters (itertools.product), the arrangements (itertools.permutations(range(n), k)), the permutations
(itertools.permutations) and the derangements (SymPy's generate_derangements, sorted; the one of the
empty set is written here, see below); and, in the order of their binary writing Σ 2ⁱ, the
combinations of k elements among n (itertools.combinations, sorted by that number). The place of an
object in its listing is its rank. (The subsets of {0, …, n − 1} need no vector: the one of rank r is
the set of the places of the bits of r.)

The ranks of objects of large classes, beyond 64 bits: a permutation by SymPy's Permutation.rank (the
lexicographic rank); an arrangement of k letters among n by the rank of the permutation that it
begins, completed by the letters left in increasing order, divided by (n − k)!; a word by the number
that its letters write in base n; a combination {c₁ < … < c_k} by C(c₁, 1) + … + C(c_k, k), with
math.comb (the combinatorial number system; the listings above check it on the small classes); a
subset by Σ 2ⁱ.

The objects made from choices (from_choices: the uniform draws build on it), by the shuffle written
here again: for i = 0, 1, …, the card at the place i of the pack 0, …, n − 1 is exchanged with the card
at the place i + (the next choice), no choice being read when one card is left; a permutation is the
pack, an arrangement its first k cards, a combination their set, a derangement the pack unless a card
came to its own place (then the choices are refused, at that card); a word is its k choices, a subset
the places of its choices 1. Deterministic (charter R1): SplitMix64 of a fixed seed, a stream
number and a counter; the file is the same everywhere.
"""

from __future__ import annotations

import argparse
import itertools
import math
import sys
from pathlib import Path

from sympy.combinatorics import Permutation
from sympy.utilities.iterables import generate_derangements

sys.path.insert(0, str(Path(__file__).resolve().parent))
from integer import Stream, text  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "tests" / "combinatorics" / "classes_vectors.hpp"

WORDS = [(n, k) for n in range(4) for k in range(5)] + [(4, 3), (5, 2), (7, 1)]
ARRANGEMENTS = [(n, k) for n in range(6) for k in range(n + 2)]
PERMUTATIONS = list(range(6))
DERANGEMENTS = list(range(7))
COMBINATIONS = [(n, k) for n in range(8) for k in range(n + 2)]

LARGE_PERMUTATIONS = [10, 20, 21, 30, 40]            # 21! leaves 64 bits
LARGE_ARRANGEMENTS = [(30, 5), (100, 9), (100, 40), (10**6, 3), (2**40, 2)]
LARGE_WORDS = [(10, 19), (2, 64), (2, 63), (1000, 12), (2**32, 2), (2**32 + 1, 2), (3, 40)]
LARGE_COMBINATIONS = [(52, 5), (64, 32), (67, 33), (68, 34), (200, 60), (10**9, 3), (2**40, 2), (2**64 - 1, 1)]   # C(68, 34) leaves 64 bits
LARGE_SUBSETS = [(63, 30), (64, 30), (200, 60), (1000, 5)]                 # n, and how many elements
LONGEST = 64


def uniform(stream: Stream, n: int) -> list[int]:
    images = list(range(n))
    for i in range(n - 1, 0, -1):
        j = stream.below(i + 1)
        images[i], images[j] = images[j], images[i]
    return images


def distinct(stream: Stream, n: int, k: int) -> list[int]:
    """k different letters below n, by rejection (n may be far too large to list)."""
    letters: list[int] = []
    while len(letters) < k:
        letter = stream.below(n)
        if letter not in letters:
            letters.append(letter)
    return letters


def arrangement_rank(n: int, word: list[int]) -> int:
    if n > 1000:                                       # too many letters to complete: the definition, by counting
        rank, weight = 0, math.perm(n, len(word))
        for i, letter in enumerate(word):
            weight //= n - i
            rank += (letter - sum(1 for other in word[:i] if other < letter)) * weight
        return rank
    left = [letter for letter in range(n) if letter not in word]
    return Permutation(word + left, size=n).rank() // math.factorial(n - len(word))


def dealt(n: int, k: int, choices: list[int]) -> tuple[list[int], int, bool]:
    """The first k cards of the pack shuffled by the choices, how many choices were read, and whether
    no card came to its own place."""
    pack, read, deranged = list(range(n)), 0, True
    for i in range(k):
        if n - i > 1:
            j = i + choices[read]
            read += 1
            pack[i], pack[j] = pack[j], pack[i]
        if pack[i] == i and deranged:
            deranged = False
            refused_at = read
    return pack[:k], (read if deranged else refused_at), deranged


def braces(values) -> str:
    return "{" + ", ".join(f"{v}u" for v in values) + "}"


def render() -> str:
    letters: list[int] = []
    sections = []

    def listings(name: str, classes: list[tuple[int, int]], objects) -> None:
        rows = []
        for n, k in classes:
            listed = [list(x) for x in objects(n, k)]
            rows.append(f"    {{{n}u, {k}u, {len(listed)}u, {len(letters)}u}},")
            for x in listed:
                letters.extend(x)
        sections.append(f"inline constexpr listing {name}[] = {{\n" + "\n".join(rows) + "\n};")

    listings("words", WORDS, lambda n, k: itertools.product(range(n), repeat=k))
    listings("arrangements", ARRANGEMENTS, lambda n, k: itertools.permutations(range(n), k))
    listings("permutations", [(n, n) for n in PERMUTATIONS], lambda n, k: itertools.permutations(range(n)))
    # The empty permutation fixes nothing: one derangement of the empty set, as sympy.subfactorial(0)
    # says; generate_derangements([]) lists none.
    listings("derangements", [(n, n) for n in DERANGEMENTS],
             lambda n, k: sorted(generate_derangements(list(range(n)))) if n != 0 else [()])

    listings("combinations", COMBINATIONS,
             lambda n, k: sorted(itertools.combinations(range(n), k), key=lambda c: sum(1 << i for i in c)))

    stream = Stream(43)
    rows = []
    for n in LARGE_PERMUTATIONS:
        drawn = [list(range(n)), list(range(n - 1, -1, -1))] + [uniform(stream, n) for _ in range(4)]
        rows += [f"    {{{n}u, {n}u, {braces(s)}, {text(Permutation(s, size=n).rank())}}}," for s in drawn]
    sections.append("inline constexpr ranked large_permutations[] = {\n" + "\n".join(rows) + "\n};")
    rows = []
    for n, k in LARGE_ARRANGEMENTS:
        drawn = [list(range(k)), list(range(n - 1, n - 1 - k, -1))] + [distinct(stream, n, k) for _ in range(4)]
        rows += [f"    {{{n}u, {k}u, {braces(w)}, {text(arrangement_rank(n, w))}}}," for w in drawn]
    sections.append("inline constexpr ranked large_arrangements[] = {\n" + "\n".join(rows) + "\n};")
    rows = []
    for n, k in LARGE_WORDS:
        drawn = [[0] * k, [n - 1] * k] + [[stream.below(n) for _ in range(k)] for _ in range(4)]
        rows += [f"    {{{n}u, {k}u, {braces(w)}, {text(sum(letter * n ** (k - 1 - i) for i, letter in enumerate(w)))}}},"
                 for w in drawn]
    sections.append("inline constexpr ranked large_words[] = {\n" + "\n".join(rows) + "\n};")

    rows = []
    for n, k in LARGE_COMBINATIONS:
        drawn = [list(range(k)), list(range(n - k, n))] + [sorted(distinct(stream, n, k)) for _ in range(4)]
        rows += [f"    {{{n}u, {k}u, {braces(c)}, {text(sum(math.comb(e, i + 1) for i, e in enumerate(c)))}}}," for c in drawn]
    sections.append("inline constexpr ranked large_combinations[] = {\n" + "\n".join(rows) + "\n};")
    rows = []
    for n, k in LARGE_SUBSETS:
        drawn = [[], list(range(n - k, n))] + [sorted(distinct(stream, n, k)) for _ in range(4)]
        rows += [f"    {{{n}u, {len(c)}u, {braces(c)}, {text(sum(1 << e for e in c))}}}," for c in drawn]
    sections.append("inline constexpr ranked large_subsets[] = {\n" + "\n".join(rows) + "\n};")

    # The objects made from choices: the choices drawn within the bounds that the shuffle asks.
    def shuffle_choices(n: int, k: int) -> list[int]:
        return [stream.below(n - i) for i in range(k) if n - i > 1]

    rows = []
    for n in [0, 1, 2, 3, 5, 8, 12]:
        for _ in range(4):
            choices = shuffle_choices(n, n)
            pack, read, deranged = dealt(n, n, choices)
            rows.append(f"    {{permutation, {n}u, {n}u, {len(choices)}u, {braces(choices)}, true, {len(choices)}u, {braces(pack)}}},")
            rows.append(f"    {{derangement, {n}u, {n}u, {len(choices)}u, {braces(choices)}, {'true' if deranged else 'false'}, {read}u, "
                        f"{braces(pack if deranged else [])}}},")
    for n, k in [(0, 0), (1, 1), (5, 0), (5, 2), (5, 5), (9, 4), (12, 7), (500, 3), (10**12, 4)]:
        for _ in range(3):
            choices = shuffle_choices(n, k)
            if n <= 1000:
                cards, _, _ = dealt(n, k, choices)
            else:                                       # too large a pack to lay out: the places touched only
                touched, cards = {}, []
                for i, c in enumerate(choices):
                    j = i + c
                    cards.append(touched.get(j, j))
                    touched[j] = touched.get(i, i)
            rows.append(f"    {{arrangement, {n}u, {k}u, {len(choices)}u, {braces(choices)}, true, {len(choices)}u, {braces(cards)}}},")
            rows.append(f"    {{combination, {n}u, {k}u, {len(choices)}u, {braces(choices)}, true, {len(choices)}u, {braces(sorted(cards))}}},")
    for n, k in [(1, 4), (2, 6), (3, 5), (10, 4), (1000, 3), (7, 0)]:
        for _ in range(3):
            choices = [stream.below(n) for _ in range(k)] if n > 1 else []
            rows.append(f"    {{word, {n}u, {k}u, {len(choices)}u, {braces(choices)}, true, {len(choices)}u, {braces(choices if n > 1 else [0] * k)}}},")
    for n in [0, 1, 4, 9, 12]:
        for _ in range(3):
            choices = [stream.below(2) for _ in range(n)]
            rows.append(f"    {{subset, {n}u, {n}u, {n}u, {braces(choices)}, true, {n}u, {braces([i for i, c in enumerate(choices) if c == 1])}}},")
    sections.append("inline constexpr chosen made_from_choices[] = {\n" + "\n".join(rows) + "\n};")

    pool = "\n".join("    " + ", ".join(str(v) for v in letters[i:i + 40]) + "," for i in range(0, len(letters), 40))
    header = f"""// Reference vectors of the classes of objects of lever::combinatorics, generated by
// tools/references/classes.py from Python's itertools and SymPy, independent implementations (charter
// §2.2). Do not edit: run the script to regenerate; the CI's References job checks that this file is
// what the script writes. The ranks in hexadecimal.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lever::test::classes_vectors {{

// The whole listing of a class of parameters n and k (k = n for the permutations and the
// derangements), in order: `objects` objects of the same length (k), one after the other in `letters`
// from the place `first`. The place of an object in its listing is its rank.
struct listing {{ std::uint64_t n, k; std::size_t objects, first; }};

// An object of a large class, by its letters (its images, its elements increasing), and its rank; for
// a subset, k is the number of its elements.
inline constexpr std::size_t longest = {LONGEST};
struct ranked {{ std::uint64_t n, k; std::size_t letters[longest]; std::string_view rank; }};

inline constexpr std::size_t letters[] = {{
{pool}
}};

// An object made from choices: the class (its kind, n and k), the choices given, whether they are
// accepted, how many of them the class reads, and the object — its letters, its images or its
// elements increasing, as many as the object has (k; n for a permutation; those of the subset).
enum kind {{ permutation, derangement, arrangement, combination, word, subset }};
struct chosen {{
    kind made;
    std::uint64_t n, k;
    std::size_t given;
    std::uint64_t choices[12];
    bool accepted;
    std::size_t read;
    std::size_t object[12];
}};

"""
    return header + "\n\n".join(sections) + "\n\n} // namespace lever::test::classes_vectors\n"


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed file instead of writing it")
    args = parser.parse_args(argv)
    written = render()
    if args.check:
        committed = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if committed != written:
            print(f"{OUTPUT.relative_to(ROOT)} differs from what tools/references/classes.py writes: "
                  f"run the script and commit the result.")
            return 1
        print(f"{OUTPUT.relative_to(ROOT)} is up to date ({len(written):,} bytes).")
        return 0
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_text(written, encoding="utf-8")
    print(f"Wrote {OUTPUT.relative_to(ROOT)} ({len(written):,} bytes).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
