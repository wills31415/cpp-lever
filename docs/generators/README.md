# `generators` — sources of random bits

Level L2 (substrate). Header `<lever/generators.hpp>`, CMake target `lever::generators` (it uses
`bigint`). Namespace `lever::generators`.
Example: [`examples/generators/substreams.cpp`](../../examples/generators/substreams.cpp).

Each generator is entirely specified, hence the **same words on every platform, compiler and option
set**, and in constant evaluation. Each satisfies `lever::generators::bit_generator` (and the
standard's `uniform_random_bit_generator`): 64-bit words, `min() = 0`, `max() = 2⁶⁴ − 1`. They are
statistically good, **not cryptographic**. The draws with an exact law are in [`random`](../random/README.md).

| Generator | Kind | Operations beyond `g()` | Use |
|---|---|---|---|
| `philox4x64` | counter-based (Philox4x64-10, Salmon et al., 2011) | `philox4x64(seed, stream)`, `substream(i, j, k)`, `seek(word)` and `discard(n)` in O(1) | draws that must not depend on scheduling: each variable takes its own substream |
| `splitmix64` | counter-based Weyl sequence | `discard(n)` in O(1) | seeding the others; its i-th word is `lever::mix(seed, i)` |
| `xoshiro256pp` | sequential (Blackman and Vigna) | `jump()` (2¹²⁸ words), `long_jump()` (2¹⁹²), `discard(n)` | fast sequential streams |
| `pcg64` | sequential (PCG XSL RR 128/64, O'Neill) | `pcg64(seed, stream)` (2¹²⁷ streams), `advance(delta)` in O(log delta) | sequential streams, many of them |

All operations are `constexpr` and `noexcept`. Philox's substreams never overlap: the block number
wraps instead of carrying into the coordinates.

```cpp
lever::generators::philox4x64 g(2026);
auto x = g.substream(7);    // variable 7's own words, whatever the other variables drew
```

`bit_generator` is written without `<random>`; the standard engines satisfy it too.

## Design

[`design/decisions.md`](../../design/decisions.md): S16 (`generators` and `random`).
