// Generators (docs/generators/README.md): the same words everywhere; counter-based substreams that
// do not depend on the order of the draws.
// Built and run as the test example.generators.substreams; it returns nonzero if a result differs.

#include <lever/generators.hpp>

#include <cstdint>
#include <cstdio>

int main() {
    using lever::generators::philox4x64;
    int failures = 0;

    philox4x64 g(2026);
    // Variable 7 draws from its own substream: its words do not depend on what the others drew.
    philox4x64 a = g.substream(7);
    philox4x64 b = g.substream(7);
    std::uint64_t const first = a();
    failures += first != b();

    // seek: the 1000th word directly, in O(1).
    philox4x64 c(2026);
    c.seek(1000);
    std::uint64_t const thousandth = c();
    philox4x64 d(2026);
    d.discard(1000);
    failures += thousandth != d();
    std::printf("word 1000 of philox4x64(2026): %llu\n", static_cast<unsigned long long>(thousandth));

    // Sequential generators: xoshiro256++ with its jumps, PCG64 with its streams.
    lever::generators::xoshiro256pp x(1);
    lever::generators::xoshiro256pp y = x;
    y.jump(); // 2^128 words ahead: a sequence that cannot meet x's
    failures += x() == y();
    lever::generators::pcg64 p(1);
    std::printf("pcg64(1): %llu\n", static_cast<unsigned long long>(p()));
    return failures;
}
