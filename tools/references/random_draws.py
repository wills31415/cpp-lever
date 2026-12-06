#!/usr/bin/env python3
"""Reference vectors of lever::random: each draw as a function of the generator's words (charter
§2.2), from Python's exact integers and fractions.

    random_draws.py           write tests/random/vectors.hpp
    random_draws.py --check   regenerate in memory and compare with the committed file (exit 1 if they
                              differ); run by the CI's References job

(Not named random.py: the script's directory comes first on Python's path, and a module of the
standard library imports `random`.)

A draw is a deterministic function of the words it reads; the tests feed these words to it
through a scripted generator and compare the result and the number of words read. The results
are computed from the laws' specifications, not from LEVER's algorithms where they differ:

- uniform_real<T>: the largest T ≤ U, U = 0.w₁w₂… the words read, as an exact fraction rounded
  down by integer arithmetic (LEVER builds the bits from the leading zeros); the script also
  checks that the next word, unread, cannot change the result (the claim that makes the draw
  exactly U rounded down);
- bernoulli_trial(p): decided as soon as the prefix P of U settles U < p (P + 2^−64m ≤ p) or
  U ≥ p (P ≥ p), with p's exact value (LEVER compares words of p's binary expansion);
- uniform_below(n) (Lemire's method) and uniform_below over lever::integer (rejection): the same
  algorithms, written from their specifications; their laws are checked by enumeration in the
  C++ tests.

Deterministic (charter R1): words from a counter-based stream, SplitMix64 of a fixed seed, a stream
number and a counter; the cases are chosen by exact operations only. Standard library only.
"""

from __future__ import annotations

import argparse
import struct
import sys
from fractions import Fraction
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "tests" / "random" / "vectors.hpp"
SEED = 0x4C45_5645_525F_524E            # fixed: "LEVER_RN"
WORD = 1 << 64
MASK = WORD - 1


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

    def below(self, bound: int) -> int:
        return self.word() % bound


# --- binary formats --------------------------------------------------------

FORMATS = {
    "double": dict(precision=53, emin=-1022, bias=1023, last=1074),
    "float": dict(precision=24, emin=-126, bias=127, last=149),
}


def round_down(value: Fraction, fmt: dict) -> int:
    """The bits of the largest number of the format ≤ value, for 0 ≤ value < 1 (exact)."""
    if value == 0:
        return 0
    n, d = value.numerator, value.denominator      # d is a power of two
    assert d & (d - 1) == 0
    scale = d.bit_length() - 1                       # value = n / 2^scale
    e = n.bit_length() - 1 - scale                   # value ∈ [2^e, 2^(e+1))
    p = fmt["precision"]
    if e >= fmt["emin"]:
        shift = n.bit_length() - p
        m = n >> shift if shift >= 0 else n << -shift
        return ((e + fmt["bias"]) << (p - 1)) | (m - (1 << (p - 1)))
    shift = scale - fmt["last"]                      # subnormal: ⌊value · 2^last⌋
    return n >> shift if shift >= 0 else n << -shift


def prefix(words: list[int]) -> Fraction:
    return sum((Fraction(w, WORD ** (i + 1)) for i, w in enumerate(words)), Fraction(0))


def real_consumption(words: list[int], fmt: dict) -> int:
    """How many words uniform_real reads (its documented consumption)."""
    p, last = fmt["precision"], fmt["last"]
    last_normal = last - (p - 1)
    k = 0
    for i, w in enumerate(words):
        if w == 0:
            k += 64
            if k >= last:
                return i + 1
            continue
        zeros = 64 - w.bit_length()
        k += zeros + 1
        if k > last:
            return i + 1
        needed = p - 1 if k <= last_normal else last - k
        return i + 1 if 63 - zeros >= needed else i + 2
    raise ValueError("not enough words")


def uniform_real_cases(s: Stream, fmt: dict) -> list[tuple[int, int, int, int, int]]:
    """(zero words, w1, w2, bits, words read): the words are zero_words zeros, then w1, then w2."""
    last = fmt["last"]
    cases = []
    max_zero_words = (last + 63) // 64
    shapes = []
    for zero_words in range(max_zero_words + 1):
        for zeros in [0, 1, 2, 10, 11, 12, 13, 39, 40, 41, 42, 52, 62, 63]:
            shapes.append((zero_words, zeros))
    for _ in range(64):
        shapes.append((0, s.below(64)))
    for zero_words, zeros in shapes:
        w1 = (s.word() | (1 << 63)) >> zeros if s.below(4) else 1 << (63 - zeros)
        w2 = s.word()
        if s.below(8) == 0:
            w2 = 0 if s.below(2) else MASK
        if zero_words == max_zero_words:
            w1 = s.word()                            # never read: U < 2^−last already
        words = [0] * zero_words + [w1, w2]
        consumed = real_consumption(words, fmt)
        read = words[:consumed]
        bits = round_down(prefix(read), fmt)
        # The words not read cannot change the result.
        assert round_down(prefix(read + [MASK]), fmt) == bits
        assert round_down(prefix(words + [MASK]), fmt) == bits
        cases.append((zero_words, w1, w2, bits, consumed))
    return cases


# --- uniform_below (Lemire) ------------------------------------------------

def lemire(n: int, words: list[int]) -> tuple[int, int]:
    threshold = WORD % n
    for i, x in enumerate(words):
        m = x * n
        if m & MASK >= threshold:
            return m >> 64, i + 1
    raise ValueError("not enough words")


def uniform_below_cases(s: Stream) -> list[tuple[int, list[int], int, int]]:
    bounds = [1, 2, 3, 6, 7, 10, 1000003, (1 << 32) + 1, (1 << 63) - 1, 1 << 63, (1 << 63) + 1, MASK - 1, MASK]
    bounds += [s.word() >> s.below(64) or 1 for _ in range(24)]
    cases = []
    for n in bounds:
        threshold = WORD % n
        for _ in range(4):
            words = []
            # Words rejected first, when the bound has any: x with (x · n) mod 2^64 = t below the
            # threshold, solved exactly: n = 2^a · n' (n' odd), t a multiple of 2^a,
            # x = (t / 2^a) · n'^−1 mod 2^(64 − a), plus any multiple of 2^(64 − a).
            a = (n & -n).bit_length() - 1
            odd = n >> a
            for _ in range(s.below(3) if threshold else 0):
                t = (s.below(threshold) >> a) << a
                x = ((t >> a) * pow(odd, -1, 1 << (64 - a))) % (1 << (64 - a))
                x = (x + (s.word() << (64 - a))) & MASK
                assert (x * n) & MASK == t < threshold
                words.append(x)
            while len(words) < 4:
                words.append(s.word())
            try:
                result, consumed = lemire(n, words)
            except ValueError:
                continue
            cases.append((n, words, result, consumed))
    return cases


# --- bernoulli_trial(double) -----------------------------------------------

def bernoulli(p: Fraction, words: list[int]) -> tuple[bool, int]:
    if p == 0:
        return False, 0
    if p == 1:
        return True, 0
    total = Fraction(0)
    for m, w in enumerate(words, start=1):
        total += Fraction(w, WORD ** m)
        if total + Fraction(1, WORD ** m) <= p:
            return True, m
        if total >= p:
            return False, m
    raise ValueError("not enough words")


def double_bits(x: float) -> int:
    return struct.unpack("<Q", struct.pack("<d", x))[0]


def from_bits(b: int) -> float:
    return struct.unpack("<d", struct.pack("<Q", b))[0]


def p_words(p: Fraction, count: int) -> list[int]:
    """The first words of p's binary expansion."""
    return [int(p * WORD ** (j + 1)) & MASK for j in range(count)]


def bernoulli_cases(s: Stream) -> list[tuple[int, list[int], bool, int]]:
    ps = [0x3FD3333333333333, 0x3FE8000000000000, 0x3FE0000000000000, 1, 0x3FEFFFFFFFFFFFFF,
          0x0010000000000000, 0x000FFFFFFFFFFFFF, 0x3BF0000000000001, 0x3C00000000000000, 0x3FF0000000000000, 0]
    ps += [s.below(0x3FF0000000000000) for _ in range(24)]
    cases = []
    for bits in ps:
        p = Fraction(from_bits(bits))
        expansion = p_words(p, 18) + [0]
        shapes = [[s.word() for _ in range(3)]]
        for depth in range(1, 4):                     # equal to p for `depth` words, then around
            for delta in (-1, 0, 1):
                words = expansion[:depth - 1]
                w = expansion[depth - 1]
                words.append((w + delta) & MASK if delta else w)
                words += [s.word() for _ in range(3)]
                if delta == 0 and depth < 3:
                    continue
                shapes.append(words[:4])
        for words in shapes:
            words = (words + [s.word() for _ in range(4)])[:4]
            try:
                result, consumed = bernoulli(p, words)
            except ValueError:
                continue
            cases.append((bits, words, result, consumed))
    return cases


# --- uniform_below over lever::integer --------------------------------------

def big_below(n: int, words: list[int]) -> tuple[int, int]:
    k = n.bit_length()
    m = (k + 63) // 64
    top = k - 64 * (m - 1)
    i = 0
    while i + m <= len(words):
        value = 0
        for w in words[i:i + m]:
            value = (value << 64) | w
        value &= (1 << k) - 1                        # the k low bits: the first word's top masked
        i += m
        if value < n:
            return value, i
    raise ValueError("not enough words")


def big_cases(s: Stream) -> list[tuple[int, list[int], int, int]]:
    bounds = [1, 2, 3, 6, MASK, WORD, WORD + 1, 3 * WORD + 1, WORD * WORD - 1, 1 << 130, (1 << 130) + 12345]
    bounds += [(s.word() << 128 | s.word() << 64 | s.word()) >> s.below(190) or 1 for _ in range(16)]
    cases = []
    for n in bounds:
        k = n.bit_length()
        m = (k + 63) // 64
        for attempt in range(3):
            words = [s.word() for _ in range(3 * m)]
            if attempt == 1:                          # a first attempt at n exactly: rejected
                words[:m] = [(n >> (64 * (m - 1 - j))) & MASK for j in range(m)]
            try:
                result, consumed = big_below(n, words)
            except ValueError:
                continue
            cases.append((n, words, result, consumed))
    return cases


# --- header ----------------------------------------------------------------

def hexa(v: int) -> str:
    return f"0x{v:016X}ull"


def generate() -> str:
    out = ["// Reference vectors of lever::random, generated by tools/references/random_draws.py from Python's exact\n"
           "// integers and fractions (charter §2.2): each draw as a function of the words it reads. Do not\n"
           "// edit: run the script to regenerate; the CI's References job checks that this file is what\n"
           "// the script writes.\n"
           "#pragma once\n\n#include <cstdint>\n#include <string_view>\n\n"
           "namespace lever::test::random_vectors {\n\n"
           "// uniform_below(n): the words, the result, the number of words read.\n"
           "struct below_case { std::uint64_t n; std::uint64_t words[4]; std::uint64_t result; int consumed; };\n"
           "// uniform_real<T>: `zero_words` zero words, then w1, then w2; the result's bits, the words read.\n"
           "struct real_case { int zero_words; std::uint64_t w1, w2, bits; int consumed; };\n"
           "// bernoulli_trial(p) for a binary64 p (its bits).\n"
           "struct bernoulli_case { std::uint64_t p; std::uint64_t words[4]; bool result; int consumed; };\n"
           "// uniform_below(n) over lever::integer, in hexadecimal; the words as many as the case needs.\n"
           "struct big_case { std::string_view n; std::uint64_t words[12]; int size; std::string_view result; int consumed; };\n\n"]

    out.append("inline constexpr below_case below_cases[] = {\n")
    for n, words, result, consumed in uniform_below_cases(Stream(2)):
        out.append(f"    {{{hexa(n)}, {{{', '.join(hexa(w) for w in words)}}}, {hexa(result)}, {consumed}}},\n")
    out.append("};\n\n")

    for name, fmt in FORMATS.items():
        out.append(f"inline constexpr real_case real_{name}_cases[] = {{\n")
        for zero_words, w1, w2, bits, consumed in uniform_real_cases(Stream(3 if name == "double" else 4), fmt):
            out.append(f"    {{{zero_words}, {hexa(w1)}, {hexa(w2)}, {hexa(bits)}, {consumed}}},\n")
        out.append("};\n\n")

    out.append("inline constexpr bernoulli_case bernoulli_cases[] = {\n")
    for bits, words, result, consumed in bernoulli_cases(Stream(5)):
        out.append(f"    {{{hexa(bits)}, {{{', '.join(hexa(w) for w in words)}}}, "
                   f"{'true' if result else 'false'}, {consumed}}},\n")
    out.append("};\n\n")

    out.append("inline constexpr big_case big_cases[] = {\n")
    for n, words, result, consumed in big_cases(Stream(6)):
        assert len(words) <= 12
        out.append(f"    {{\"{n:x}\", {{{', '.join(hexa(w) for w in words)}}}, {len(words)}, \"{result:x}\", {consumed}}},\n")
    out.append("};\n\n")

    out.append("} // namespace lever::test::random_vectors\n")
    return "".join(out)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed file instead of writing it")
    args = parser.parse_args(argv)
    text = generate()
    if args.check:
        committed = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if committed != text:
            print(f"{OUTPUT.relative_to(ROOT)} differs from what tools/references/random_draws.py writes: "
                  "run the script and commit the result.")
            return 1
        print(f"{OUTPUT.relative_to(ROOT)} is up to date ({len(text):,} bytes).")
        return 0
    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_text(text, encoding="utf-8")
    print(f"Wrote {OUTPUT.relative_to(ROOT)} ({len(text):,} bytes).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
