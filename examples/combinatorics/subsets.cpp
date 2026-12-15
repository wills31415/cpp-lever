// Subsets (docs/combinatorics/README.md): the hands of a pack of cards — listed, numbered, kept in a
// table indexed by their rank —, a sieve by inclusion and exclusion over the subsets of a set, and a
// class too large for 64 bits. Built and run as the test example.combinatorics.subsets; it returns
// nonzero if a result differs.

#include <lever/combinatorics>
#include <lever/integer>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace combin = lever::combinatorics;

int main() {
    using lever::integer;
    int failures = 0;

    // A pack of 24 cards: 4 suits of 6 cards, the card i of the suit i / 6. A hand is a subset of 5
    // indices; the hands are the combinations of 5 among 24.
    auto const hands = combin::combinations(24, 5);
    failures += !(hands.size() == 42504 && cardinal<integer>(hands) == 42504);

    // The four suits, as subsets; a flush is a hand within one of them.
    std::array<combin::subset, 4> const suits{combin::subset{0, 1, 2, 3, 4, 5}, combin::subset{6, 7, 8, 9, 10, 11},
                                              combin::subset{12, 13, 14, 15, 16, 17}, combin::subset{18, 19, 20, 21, 22, 23}};
    failures += !((suits[0] | suits[1] | suits[2] | suits[3]) == complement(combin::subset{}, 24) && (suits[0] & suits[1]).is_empty());

    // Every hand, in order; a table indexed by the rank keeps what was computed for each.
    std::vector<bool> is_flush(hands.size());
    std::size_t flushes = 0;
    for (combin::subset const& hand : hands) {
        bool flush = false;
        for (combin::subset const& suit : suits) flush = flush || hand.subset_of(suit);
        is_flush[rank(hands, hand)] = flush;
        flushes += flush ? 1 : 0;
    }
    failures += !(flushes == 24); // 4 suits, and the 6 ways to leave one card of a suit out

    // A hand is a number below 42504, and back; the table answers by that number.
    combin::subset const hand{18, 0, 23, 6, 12}; // written in any order
    failures += !(rank(hands, hand) == 36944 && hands[36944] == hand && !is_flush[rank(hands, hand)]);
    failures += !(hands[1000] == combin::subset{5, 7, 8, 9, 12} && is_flush[rank(hands, {12, 13, 14, 15, 17})]);

    // select applies a hand to the pack: the cards, in increasing order of their indices.
    std::vector<std::string> deck;
    for (char const* suit : {"♠", "♥", "♦", "♣"}) {
        for (char const* value : {"9", "10", "J", "Q", "K", "A"}) deck.push_back(std::string(value) + suit);
    }
    std::string cards;
    for (std::string const& card : select(hand, deck)) cards += card + " ";
    failures += !(cards == "9♠ 9♥ 9♦ 9♣ A♣ ");
    std::printf("the hand of rank %llu: %s\n", static_cast<unsigned long long>(rank(hands, hand)), cards.c_str());

    // Inclusion and exclusion: the numbers from 1 to 999 that 2, 3, 5 and 7 do not divide. For each
    // subset S of the four primes, the multiples of their product, counted with the sign (−1)^|S|.
    std::array<std::int64_t, 4> const primes{2, 3, 5, 7};
    std::int64_t coprime = 0;
    for (combin::subset const& chosen : combin::subsets(4)) {
        std::int64_t product = 1;
        for (std::int64_t const p : select(chosen, primes)) product *= p;
        coprime += (chosen.size() % 2 == 0 ? 1 : -1) * (999 / product);
    }
    failures += !(coprime == 228);

    // The halves of a set of 200 elements: C(200, 100) of them, a number of 59 digits. The number in
    // 64 bits is refused; in ℤ it is exact, and so are the ranks.
    auto const halves = combin::combinations(200, 100);
    bool refused = false;
    try {
        (void)halves.size();
    } catch (lever::outside_domain const&) {
        refused = true;
    }
    integer const number = cardinal<integer>(halves);
    failures += !(refused && lever::to_decimal(number) == "90548514656103281165404177077484163874504589675413336841320");
    combin::subset const last = halves[number - 1]; // {100, …, 199}
    failures += !(last.size() == 100 && *last.begin() == 100 && rank<integer>(halves, last) == number - 1);

    // The rank of a combination does not depend on n: the hands of a pack of 24 cards are the first
    // ones of a pack of 52.
    failures += !(rank(combin::combinations(52, 5), hand) == rank(hands, hand));

    std::printf("%s\n", failures == 0 ? "subsets: every result as expected" : "subsets: a result differs");
    return failures;
}
