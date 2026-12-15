// Uniform draws in classes of objects (docs/random/README.md): a pack of cards shuffled, dealt, a
// hand looked at — one experiment seen several ways —, a sample of data with and without replacement,
// and a draw of names where nobody draws their own. Built and run as the test example.random.cards;
// it returns nonzero if a result differs.

#include <lever/combinatorics>
#include <lever/random>

#include <array>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

namespace combin = lever::combinatorics;
namespace rnd = lever::random;

int main() {
    using lever::generators::philox4x64;
    int failures = 0;

    // A pack of 32 cards, by their indices.
    std::vector<int> pack(32);
    for (std::size_t i = 0; i < pack.size(); ++i) pack[i] = static_cast<int>(i);
    std::vector<int> const sorted = pack;

    // Three generators at the same point: the same words of randomness, read three ways.
    philox4x64 shuffling(2026), dealing(2026), looking(2026);

    // The pack shuffled, in place; the 5 first cards dealt, in order; the hand, their set.
    rnd::shuffle(pack, shuffling);
    combin::word const dealt = rnd::uniform_in(combin::arrangements(32, 5), dealing);
    combin::subset const hand = rnd::uniform_in(combin::combinations(32, 5), looking);
    for (std::size_t i = 0; i < 5; ++i) failures += !(static_cast<std::size_t>(pack[i]) == dealt[i] && hand.contains(dealt[i]));
    failures += !(hand.size() == 5 && hand == combin::subset(dealt));

    // The whole order, as a permutation: s(i) is the card that came to the place i.
    philox4x64 ordering(2026);
    lever::permutation const s = rnd::uniform_in(combin::permutations(32), ordering);
    for (std::size_t i = 0; i < 32; ++i) failures += !(static_cast<std::size_t>(pack[i]) == s(i));
    failures += !(permute(inverse(s), sorted) == pack);
    std::printf("the hand dealt:");
    for (std::size_t const card : hand) std::printf(" %zu", card);
    std::printf("\n");

    // Sampling one's own data: without replacement (a combination of indices), and with replacement
    // (a word of indices — a bootstrap resample when it has as many letters as there are data).
    std::array<std::string, 6> const names{"Ada", "Blaise", "Carl", "David", "Emmy", "Felix"};
    philox4x64 g(7);
    combin::subset const three = rnd::uniform_in(combin::combinations(names.size(), 3), g);
    std::size_t different = 0;
    for (std::string const& a : select(three, names)) {
        for (std::string const& b : select(three, names)) different += a != b ? 1 : 0;
    }
    failures += !(different == 6); // three names, all different
    combin::word const resample = rnd::uniform_in(combin::words(names.size(), names.size()), g);
    failures += !(select(resample, names).size() == names.size());

    // A draw of names where nobody draws their own: a derangement. Its law is exact: over many draws
    // of 4 people each of the 9 derangements comes about once in nine.
    std::array<int, 9> seen{};
    auto const all = combin::derangements(4);
    for (int trial = 0; trial < 9000; ++trial) {
        lever::permutation const draw = rnd::uniform_in(all, g);
        failures += !(fixed_points(draw) == 0);
        std::size_t place = 0;
        for (lever::permutation const& d : all) {
            if (d == draw) {
                ++seen[place];
            }
            ++place;
        }
    }
    for (int const count : seen) failures += !(count > 850 && count < 1150);

    // Far more objects than could be listed: 5 people among the 8 billion, a hand among 2 598 960.
    combin::subset const people = rnd::uniform_in(combin::combinations(8000000000u, 5), g);
    failures += !(people.size() == 5 && combin::combinations(8000000000u, 5).contains(people));

    std::printf("%s\n", failures == 0 ? "cards: every result as expected" : "cards: a result differs");
    return failures;
}
