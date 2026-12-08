// Draws with an exact law (docs/random/README.md): dice, uniform reals, Bernoulli trials and
// shuffles, the same results on every platform.
// Built and run as the test example.random.dice; it returns nonzero if a result differs.

#include <lever/random.hpp>

#include <array>
#include <cstdio>

int main() {
    namespace rnd = lever::random;
    int failures = 0;

    lever::generators::philox4x64 g(2026);

    // A fair die: each face with probability exactly 1/6.
    std::array<int, 7> faces{};
    for (int k = 0; k < 6000; ++k) {
        int const die = rnd::uniform_int(1, 6, g);
        failures += die < 1 || die > 6;
        ++faces[static_cast<std::size_t>(die)];
    }
    std::printf("faces: %d %d %d %d %d %d\n", faces[1], faces[2], faces[3], faces[4], faces[5], faces[6]);

    // U in [0, 1), rounded down: 1 is never drawn.
    double const u = rnd::uniform_real<double>(g);
    failures += !(u >= 0.0 && u < 1.0);

    // true with probability exactly 1/3.
    int heads = 0;
    for (int k = 0; k < 3000; ++k) {
        heads += rnd::bernoulli_trial(1, 3, g);
    }
    std::printf("1/3 trials: %d of 3000\n", heads);
    failures += heads < 800 || heads > 1200;

    // A uniform permutation, in place.
    std::array<int, 5> cards{1, 2, 3, 4, 5};
    rnd::shuffle(cards, g);
    int total = 0;
    for (int c : cards) {
        total += c;
    }
    failures += total != 15;
    return failures;
}
