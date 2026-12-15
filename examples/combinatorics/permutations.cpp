// Permutations (docs/combinatorics/README.md): a perfect shuffle of 52 cards as a permutation — its
// powers, its signature, its inverse — and the action of a permutation on a sequence. Built and run as
// the test example.combinatorics.permutations; it returns nonzero if a result differs.

#include <lever/combinatorics>

#include <array>
#include <cstddef>
#include <cstdio>
#include <vector>

int main() {
    using lever::permutation;
    int failures = 0;

    // Written by its images, or as a product of disjoint cycles: the same permutation.
    permutation const s{2, 0, 1}; // s(0) = 2, s(1) = 0, s(2) = 1
    failures += !(s == permutation::from_cycles(3, {{0, 2, 1}}) && s(0) == 2);

    // The product composes maps, the one on the right first: (s * t)(i) = s(t(i)).
    permutation const t = permutation::from_cycles(3, {{0, 1}});
    failures += !((s * t)(0) == 0 && (t * s)(0) == 2 && inverse(s) * s == permutation::identity(3));

    // The signature is a morphism; a 3-cycle is even, a transposition odd.
    failures += !(sign(s) == 1 && sign(t) == -1 && sign(s * t) == sign(s) * sign(t));

    // The perfect out-shuffle of 52 cards: the deck is cut in two halves, interleaved, the top card
    // staying on top. The card at the position i goes to 2i mod 51, the last one stays.
    std::vector<std::size_t> images(52);
    for (std::size_t i = 0; i < 51; ++i) images[i] = 2 * i % 51;
    images[51] = 51;
    permutation const shuffle(images);
    // Eight perfect shuffles bring the deck back; no smaller number does.
    bool earlier = false;
    for (int k = 1; k < 8; ++k) earlier = earlier || pow(shuffle, k).is_identity();
    failures += !(pow(shuffle, 8).is_identity() && !earlier);
    // Whatever the exponent, a power costs one pass: 10^18 shuffles are 10^18 mod 8 = 0 shuffles.
    failures += !(pow(shuffle, 1'000'000'000'000'000'000).is_identity() && pow(shuffle, -1) == inverse(shuffle));
    std::printf("the perfect shuffle of 52 cards: %zu cycles, %zu fixed cards, signature %+d\n", cycle_count(shuffle),
                fixed_points(shuffle), sign(shuffle));
    // The top and the bottom cards stay; 17 and 34 swap; the 48 others turn in six cycles of length 8:
    // 9 cycles in all, hence the signature (−1)^(52 − 9) = −1.
    failures += !(fixed_points(shuffle) == 2 && cycle_count(shuffle) == 9 && sign(shuffle) == -1 && shuffle(17) == 34 &&
                  shuffle(34) == 17);

    // The action on a sequence: the element of index i goes to the position s(i).
    std::array<char, 3> const word{'a', 'b', 'c'};
    failures += !(permute(s, word) == std::array<char, 3>{'b', 'c', 'a'} && permute(s * t, word) == permute(s, permute(t, word)));

    // What is no permutation is refused at construction; every value of the type is a bijection.
    try {
        permutation const twice{0, 0, 1};
        ++failures;
    } catch (lever::outside_domain const&) {
    }
    std::printf("%s\n", failures == 0 ? "permutations: every result as expected" : "permutations: a result differs");
    return failures;
}
