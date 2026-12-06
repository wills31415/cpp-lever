// Statistical tests of the generators and the draws (charter §2.2, rank 4; R5: the rule is in
// tests/support/statistics.hpp and design/decisions.md S16). The exact laws are proven elsewhere,
// given uniform independent words (tests/random/laws.cpp, vectors.cpp); here the words are those of
// the generators, and every hypothesis is "the observed frequencies follow the stated law",
// rejected or not at the session's level. Fixed seeds in pull requests: the verdicts are
// deterministic and the same everywhere.
#include <lever/random.hpp>
#include <lever/random/integer.hpp>
#include <lever/random/rational.hpp>

#include "../support/statistics.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace {

namespace rnd = lever::random;
using lever::generators::philox4x64;
using counts = std::vector<std::uint64_t>;

std::vector<double> uniform(std::size_t k) { return std::vector<double>(k, 1.0 / static_cast<double>(k)); }

// The bytes of n / 8 words of a generator: each of the 256 values with probability 1/256.
template <class Make>
auto bytes_of(Make make) {
    return [make](philox4x64 g, std::uint64_t n) {
        auto source = make(g);
        counts c(256, 0);
        for (std::uint64_t i = 0; i < n / 8; ++i) {
            std::uint64_t const w = rnd::random_bits(source);
            for (int b = 0; b < 8; ++b) {
                ++c[(w >> (8 * b)) & 0xFF];
            }
        }
        return c;
    };
}

// n draws of f(g), each mapped to its category.
template <class Draw>
auto categories(std::size_t k, Draw draw) {
    return [k, draw](philox4x64 g, std::uint64_t n) {
        counts c(k, 0);
        for (std::uint64_t i = 0; i < n; ++i) {
            ++c[static_cast<std::size_t>(draw(g))];
        }
        return c;
    };
}

} // namespace

int main() {
    lever::test::statistics::session s;
    constexpr std::uint64_t bytes = std::uint64_t{1} << 18;

    // The generators: bytes of their words.
    s.goodness_of_fit("philox4x64 bytes", uniform(256), bytes, bytes_of([](philox4x64 g) { return g; }));
    s.goodness_of_fit("splitmix64 bytes", uniform(256), bytes,
                      bytes_of([](philox4x64 g) { return lever::generators::splitmix64(g()); }));
    s.goodness_of_fit("xoshiro256pp bytes", uniform(256), bytes,
                      bytes_of([](philox4x64 g) { return lever::generators::xoshiro256pp(g()); }));
    s.goodness_of_fit("pcg64 bytes", uniform(256), bytes, bytes_of([](philox4x64 g) { return lever::generators::pcg64(g()); }));
    // random_bits from a 32-bit generator, and from a range that is not a power of two (rejection).
    s.goodness_of_fit("random_bits(mt19937) bytes", uniform(256), bytes,
                      bytes_of([](philox4x64 g) { return std::mt19937(static_cast<std::uint32_t>(g())); }));
    s.goodness_of_fit("random_bits(minstd_rand) bytes", uniform(256), bytes,
                      bytes_of([](philox4x64 g) { return std::minstd_rand(static_cast<std::uint32_t>(g() % 2147483646 + 1)); }));
    // Substreams i and i + 1: the leading 4 bits of their first words, jointly uniform.
    s.goodness_of_fit("philox4x64 adjacent substreams", uniform(256), 1 << 16, [](philox4x64 g, std::uint64_t n) {
        counts c(256, 0);
        for (std::uint64_t i = 0; i < n; ++i) {
            std::uint64_t const a = g.substream(i)() >> 60, b = g.substream(i + 1)() >> 60;
            ++c[(a << 4) | b];
        }
        return c;
    });

    // Uniform integers.
    s.goodness_of_fit("uniform_below(7)", uniform(7), 70000, categories(7, [](philox4x64& g) { return rnd::uniform_below(7, g); }));
    // n = 3 · 2^62: below 2^62 with probability 1/3 (a modulo would give 1/2).
    s.goodness_of_fit("uniform_below(3 * 2^62) below 2^62", {1.0 / 3, 2.0 / 3}, 100000, categories(2, [](philox4x64& g) {
                          return rnd::uniform_below(std::uint64_t{3} << 62, g) < (std::uint64_t{1} << 62) ? 0 : 1;
                      }));
    s.goodness_of_fit("uniform_int(-128, 127)", uniform(256), bytes,
                      categories(256, [](philox4x64& g) { return rnd::uniform_int<std::int8_t>(-128, 127, g) + 128; }));

    // Uniform reals: 64 bins of [0, 1); the binade (U in [2^−k−1, 2^−k) with probability 2^−k−1,
    // below 2^−12 together); the low 8 bits of the fraction, digits of U.
    s.goodness_of_fit("uniform_real<double> in 64 bins", uniform(64), bytes,
                      categories(64, [](philox4x64& g) { return static_cast<int>(rnd::uniform_real<double>(g) * 64); }));
    s.goodness_of_fit("uniform_real<float> in 64 bins", uniform(64), bytes,
                      categories(64, [](philox4x64& g) { return static_cast<int>(rnd::uniform_real<float>(g) * 64); }));
    {
        std::vector<double> binades;
        for (int k = 0; k < 12; ++k) {
            binades.push_back(0x1p-1 / static_cast<double>(std::uint64_t{1} << k));
        }
        binades.push_back(0x1p-12);
        s.goodness_of_fit("uniform_real<double> binades", binades, bytes, categories(13, [](philox4x64& g) {
                              double const u = rnd::uniform_real<double>(g);
                              int k = 0;
                              for (double t = 0.5; k < 12 && u < t; t *= 0.5) {
                                  ++k;
                              }
                              return k;
                          }));
    }
    s.goodness_of_fit("uniform_real<double> low fraction bits", uniform(256), bytes, categories(256, [](philox4x64& g) {
                          return std::bit_cast<std::uint64_t>(rnd::uniform_real<double>(g)) & 0xFF;
                      }));
    s.goodness_of_fit("uniform_dyadic<double> low bits", uniform(256), bytes, categories(256, [](philox4x64& g) {
                          return static_cast<std::uint64_t>(rnd::uniform_dyadic<double>(g) * 0x1p53) & 0xFF;
                      }));

    // Bernoulli trials.
    s.goodness_of_fit("bernoulli_trial(0.3)", {0.3, 0.7}, 200000,
                      categories(2, [](philox4x64& g) { return rnd::bernoulli_trial(0.3, g) ? 0 : 1; }));
    s.goodness_of_fit("bernoulli_trial(1, 3)", {1.0 / 3, 2.0 / 3}, 150000,
                      categories(2, [](philox4x64& g) { return rnd::bernoulli_trial(1, 3, g) ? 0 : 1; }));
    s.goodness_of_fit("bernoulli_trial(rational 2/7)", {2.0 / 7, 5.0 / 7}, 1 << 15, categories(2, [](philox4x64& g) {
                          return rnd::bernoulli_trial(lever::rational(2, 7), g) ? 0 : 1;
                      }));

    // Over lever::integer: n = 3 · 2^64 + 1 in 8 bins (probabilities 1/8 within 2^−66); [−5, 5].
    s.goodness_of_fit("uniform_below(integer 3 * 2^64 + 1) in 8 bins", uniform(8), 1 << 14, categories(8, [](philox4x64& g) {
                          lever::integer const n = lever::integer(3) * lever::integer(~std::uint64_t{0}) + lever::integer(4);
                          lever::integer const x = rnd::uniform_below(n, g);
                          return static_cast<int>(static_cast<double>(lever::div_euclid(x * lever::integer(8), n)));
                      }));
    s.goodness_of_fit("uniform_int(integer -5, 5)", uniform(11), 1 << 14, categories(11, [](philox4x64& g) {
                          return static_cast<int>(static_cast<double>(rnd::uniform_int(lever::integer(-5), lever::integer(5), g))) + 5;
                      }));

    // Uniform permutations of 4 elements, by their rank (Lehmer code).
    s.goodness_of_fit("shuffle of 4", uniform(24), 48000, categories(24, [](philox4x64& g) {
                          int items[4] = {0, 1, 2, 3};
                          rnd::shuffle(items, g);
                          int rank = 0;
                          for (int i = 0; i < 4; ++i) {
                              int smaller = 0;
                              for (int j = i + 1; j < 4; ++j) {
                                  smaller += items[j] < items[i] ? 1 : 0;
                              }
                              rank = rank * (4 - i) + smaller;
                          }
                          return rank;
                      }));
    return s.verdict();
}
