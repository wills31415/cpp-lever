#!/usr/bin/env python3
# /// script
# requires-python = ">=3.11"
# dependencies = ["numpy==2.5.5"]
# ///
"""Reference vectors of lever::generators, from sources independent of its code (charter §2.2).

    uv run tools/references/generators.py           write tests/generators/vectors.hpp
    uv run tools/references/generators.py --check   regenerate in memory and compare with the
                                                    committed file (exit 1 if it differs); run by
                                                    the CI's References job

- philox4x64 (Philox4x64-10) and pcg64 (PCG XSL RR 128/64): the words of NumPy's `Philox` and
  `PCG64` bit generators (numpy pinned above: NumPy keeps their streams stable), whose raw state
  is set here. LEVER's substreams wrap their block number modulo 2^64 where NumPy carries: the
  wrapping case is read from NumPy block by block.
- splitmix64 and xoshiro256++, absent from NumPy: transcribed below from the published algorithms
  (Vigna; Blackman and Vigna), with two independent checks: splitmix64(0) starts with
  0xE220A8397B1DCDAF (Vigna's published value) and the first word of xoshiro256++ from the state
  {1, 2, 3, 4} is rotl(1 + 4, 23) + 1 = 41943041 by hand; the jumps (2^128 and 2^192 steps) are
  checked against the 2^128-th and 2^192-th powers of the transition matrix over GF(2), without
  the jump polynomials.

Deterministic: no draw from a random state; the file is the same everywhere.
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "tests" / "generators" / "vectors.hpp"
MASK = (1 << 64) - 1


def rotl(x: int, k: int) -> int:
    return ((x << k) | (x >> (64 - k))) & MASK


# --- splitmix64 ------------------------------------------------------------

def splitmix64(state: int, count: int) -> list[int]:
    out = []
    for _ in range(count):
        state = (state + 0x9E3779B97F4A7C15) & MASK
        z = state
        z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & MASK
        z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & MASK
        out.append(z ^ (z >> 31))
    return out


# --- xoshiro256++ ----------------------------------------------------------

def xoshiro_step(s: list[int]) -> tuple[int, list[int]]:
    s0, s1, s2, s3 = s
    result = (rotl((s0 + s3) & MASK, 23) + s0) & MASK
    t = (s1 << 17) & MASK
    s2 ^= s0
    s3 ^= s1
    s1 ^= s2
    s0 ^= s3
    s2 ^= t
    s3 = rotl(s3, 45)
    return result, [s0, s1, s2, s3]


def xoshiro_words(s: list[int], count: int) -> list[int]:
    out = []
    for _ in range(count):
        r, s = xoshiro_step(s)
        out.append(r)
    return out


JUMP = [0x180EC6D33CFD0ABA, 0xD5A61266F0C9392C, 0xA9582618E03FC9AA, 0x39ABDC4529B1661C]
LONG_JUMP = [0x76E15D3EFEFDCBBF, 0xC5004E441C522FB3, 0x77710069854EE241, 0x39109BB02ACBE635]


def xoshiro_jump(s: list[int], polynomial: list[int]) -> list[int]:
    total = [0, 0, 0, 0]
    for word in polynomial:
        for b in range(64):
            if word >> b & 1:
                total = [a ^ x for a, x in zip(total, s)]
            _, s = xoshiro_step(s)
    return total


def to_vector(s: list[int]) -> int:
    return s[0] | s[1] << 64 | s[2] << 128 | s[3] << 192


def from_vector(v: int) -> list[int]:
    return [(v >> (64 * i)) & MASK for i in range(4)]


def apply(columns: list[int], v: int) -> int:
    r, i = 0, 0
    while v:
        if v & 1:
            r ^= columns[i]
        v >>= 1
        i += 1
    return r


def checked_jumps(state: list[int]) -> tuple[list[int], list[int]]:
    """The jumps of 2^128 and 2^192 steps by powers of the transition matrix (column i: the image of
    the i-th basis vector), compared with the jump polynomials."""
    m = [to_vector(xoshiro_step(from_vector(1 << i))[1]) for i in range(256)]
    for _ in range(128):
        m = [apply(m, c) for c in m]
    by_matrix_128 = from_vector(apply(m, to_vector(state)))
    for _ in range(64):
        m = [apply(m, c) for c in m]
    by_matrix_192 = from_vector(apply(m, to_vector(state)))
    jumped, long_jumped = xoshiro_jump(list(state), JUMP), xoshiro_jump(list(state), LONG_JUMP)
    assert jumped == by_matrix_128, "the jump polynomial is wrong"
    assert long_jumped == by_matrix_192, "the long jump polynomial is wrong"
    return jumped, long_jumped


# --- pcg64 -----------------------------------------------------------------

PCG_MULTIPLIER = 0x2360ED051FC65DA44385DF649FCCF645
MASK128 = (1 << 128) - 1


def numpy_pcg64(state: int, inc: int, count: int, advance: int = 0) -> list[int]:
    g = np.random.PCG64()
    g.state = {"bit_generator": "PCG64", "state": {"state": state, "inc": inc}, "has_uint32": 0, "uinteger": 0}
    if advance:
        g.advance(advance)
    return [int(v) for v in g.random_raw(count)]


def pcg64_seed(seed: int, stream: int) -> tuple[int, int]:
    """pcg-cpp's seeding: increment 2 · stream + 1, state 0, one step, plus the seed, one step."""
    inc = ((stream << 1) | 1) & MASK128
    state = inc
    state = (state + seed) & MASK128
    state = (state * PCG_MULTIPLIER + inc) & MASK128
    return state, inc


# --- philox4x64 ------------------------------------------------------------

def numpy_block(key: list[int], counter: int) -> list[int]:
    """NumPy's Philox block of a 256-bit counter. NumPy increments its counter before computing a
    block: it is given counter − 1."""
    g = np.random.Philox(key=np.array(key, dtype=np.uint64))
    previous = (counter - 1) % (1 << 256)
    words = [(previous >> (64 * i)) & MASK for i in range(4)]
    g.state = {"bit_generator": "Philox",
               "state": {"counter": np.array(words, dtype=np.uint64), "key": np.array(key, dtype=np.uint64)},
               "buffer": np.zeros(4, dtype=np.uint64), "buffer_pos": 4, "has_uint32": 0, "uinteger": 0}
    return [int(v) for v in g.random_raw(4)]


def philox_words(key: list[int], counter: list[int], blocks: int) -> list[int]:
    """LEVER's words from (key, counter): block after block, the block number (word 0) wrapping
    modulo 2^64 within the substream (words 1 to 3)."""
    out = []
    for b in range(blocks):
        words = [(counter[0] + b) & MASK] + counter[1:]
        out += numpy_block(key, sum(w << (64 * i) for i, w in enumerate(words)))
    return out


# --- header ----------------------------------------------------------------

def array(name: str, values: list[int]) -> str:
    rows = [", ".join(f"0x{v:016X}ull" for v in values[i:i + 3]) for i in range(0, len(values), 3)]
    body = ",\n    ".join(rows)
    return f"inline constexpr std::uint64_t {name}[] = {{\n    {body}}};\n"


def generate() -> str:
    out = ["// Reference vectors of lever::generators, generated by tools/references/generators.py from\n"
           "// NumPy (Philox, PCG64) and from the published algorithms checked by hand and over GF(2)\n"
           "// (splitmix64, xoshiro256++), charter §2.2. Do not edit: run the script to regenerate; the CI's\n"
           "// References job checks that this file is what the script writes.\n"
           "#pragma once\n\n#include <cstdint>\n\nnamespace lever::test::generator_vectors {\n\n"]

    first = splitmix64(0, 8)
    assert first[0] == 0xE220A8397B1DCDAF, "splitmix64(0) does not start with Vigna's published word"
    out.append("// splitmix64 from the states 0 and 1234567.\n")
    out.append(array("splitmix64_state_0", first))
    out.append(array("splitmix64_state_1234567", splitmix64(1234567, 8)))

    s1234 = [1, 2, 3, 4]
    words = xoshiro_words(list(s1234), 8)
    assert words[0] == 41943041, "the first word of xoshiro256++ from {1, 2, 3, 4} is wrong"
    seeded = splitmix64(42, 4)
    jumped, long_jumped = checked_jumps(s1234)
    out.append("\n// xoshiro256++: from the state {1, 2, 3, 4}; seeded by splitmix64(42); the states after\n"
               "// jump() and long_jump() from {1, 2, 3, 4}.\n")
    out.append(array("xoshiro_state_1234", words))
    out.append(array("xoshiro_seed_42_state", seeded))
    out.append(array("xoshiro_seed_42", xoshiro_words(list(seeded), 8)))
    out.append(array("xoshiro_1234_jump_state", jumped))
    out.append(array("xoshiro_1234_long_jump_state", long_jumped))

    raw = np.random.PCG64(0).state["state"]
    state, inc = int(raw["state"]), int(raw["inc"])
    out.append("\n// pcg64: NumPy's raw state of PCG64(0) (high word first), its words, its words after\n"
               "// advance(10^20), and the words of pcg-cpp's seeding (seed 42, stream 54).\n")
    out.append(array("pcg64_state", [state >> 64, state & MASK]))
    out.append(array("pcg64_increment", [inc >> 64, inc & MASK]))
    out.append(array("pcg64_words", numpy_pcg64(state, inc, 8)))
    out.append(array("pcg64_after_advance_1e20", numpy_pcg64(state, inc, 4, 10**20)))
    out.append(array("pcg64_seed_42_stream_54", numpy_pcg64(*pcg64_seed(42, 54), 8)))

    key = [0x0123456789ABCDEF, 0xFEDCBA9876543210]
    out.append("\n// philox4x64: key, then the words from the counter (5, 0, 0, 0); the substream (7, 8, 9)\n"
               "// from its start; the same substream from the block number 2^64 − 1, which wraps to 0; the\n"
               "// words of the key (seed 2026, stream 3), substream (0, 0, 0).\n")
    out.append(array("philox_key", key))
    out.append(array("philox_counter_5", philox_words(key, [5, 0, 0, 0], 3)))
    out.append(array("philox_substream_7_8_9", philox_words(key, [0, 7, 8, 9], 2)))
    out.append(array("philox_substream_wrap", philox_words(key, [MASK, 7, 8, 9], 2)))
    out.append(array("philox_seed_2026_stream_3", philox_words([2026, 3], [0, 0, 0, 0], 2)))

    out.append("\n} // namespace lever::test::generator_vectors\n")
    return "".join(out)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--check", action="store_true", help="compare with the committed file instead of writing it")
    args = parser.parse_args(argv)
    text = generate()
    if args.check:
        committed = OUTPUT.read_text(encoding="utf-8") if OUTPUT.exists() else ""
        if committed != text:
            print(f"{OUTPUT.relative_to(ROOT)} differs from what tools/references/generators.py writes: "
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
