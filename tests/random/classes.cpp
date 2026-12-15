// lever::random::uniform_in: an object uniform in a class of lever::combinatorics. The identities of
// one experiment seen several ways (design/decisions.md S79) — the shuffle and the permutation, the
// arrangement its beginning, the combination its set, the subset and the word of two letters —, on
// the same words of the generator; the draws read, by a twin generator; a ranked class with no making
// of its own, drawn by its rank; what is refused; constant evaluation. (That the law is uniform is
// checked with no generator, by going through every sequence of choices: tests/combinatorics/classes.cpp.)
#include <lever/combinatorics>
#include <lever/random>

#include "../support/check.hpp"

#include <array>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace combin = lever::combinatorics;
namespace rnd = lever::random;

namespace {

using combin::subset;
using combin::word;
using lever::permutation;
using lever::generators::philox4x64;

// What a draw gives: an object of the class.
static_assert(std::same_as<decltype(rnd::uniform_in(combin::permutations(3), std::declval<philox4x64&>())), permutation>);
static_assert(std::same_as<decltype(rnd::uniform_in(combin::arrangements(5, 2), std::declval<philox4x64&>())), word>);
static_assert(std::same_as<decltype(rnd::uniform_in(combin::combinations(5, 2), std::declval<philox4x64&>())), subset>);
template <class C>
concept drawn = requires(C const& c, philox4x64& g) { rnd::uniform_in(c, g); };
static_assert(drawn<combin::words> && drawn<combin::subsets> && drawn<combin::derangements> && !drawn<word> && !drawn<int>);

constexpr bool in_constant_evaluation() {
    philox4x64 g(2026), h(2026);
    permutation const s = rnd::uniform_in(combin::permutations(8), g);
    std::array<int, 8> v{10, 11, 12, 13, 14, 15, 16, 17};
    std::array<int, 8> const before = v;
    rnd::shuffle(v, h);
    bool same = true;
    for (std::size_t i = 0; i < 8; ++i) same = same && v[i] == before[s(i)];
    return same && rnd::uniform_in(combin::derangements(6), g).size() == 6 && rnd::uniform_in(combin::combinations(52, 5), g).size() == 5;
}
static_assert(in_constant_evaluation());

// A ranked class that says nothing of how its objects are made from choices.
struct plain_words {
    using object = word;
    combin::words inner;

    template <lever::ring R>
    constexpr R cardinal() const {
        return inner.cardinal<R>();
    }
    constexpr std::uint64_t size() const { return inner.size(); }
    constexpr bool contains(word const& w) const { return inner.contains(w); }
    constexpr auto begin() const { return inner.begin(); }
    constexpr auto end() const { return inner.end(); }
    constexpr std::uint64_t rank(word const& w) const { return inner.rank(w); }
    template <lever::ring R>
    constexpr R rank(word const& w) const {
        return inner.rank<R>(w);
    }
    constexpr word operator[](std::uint64_t i) const { return inner[i]; }
    friend constexpr bool operator==(plain_words const&, plain_words const&) = default;
};

template <class F>
bool refuses(F compute) {
    try {
        compute();
    } catch (lever::outside_domain const&) {
        return true;
    }
    return false;
}

} // namespace

int main() {
    for (std::uint64_t seed = 0; seed < 300; ++seed) {
        std::uint64_t const n = 1 + seed % 40, k = seed % (n + 1);

        // The shuffle puts at the place i the element s(i) of the permutation drawn with the same words.
        philox4x64 g(seed), h(seed);
        permutation const s = rnd::uniform_in(combin::permutations(n), g);
        std::vector<int> v(n);
        for (std::size_t i = 0; i < n; ++i) v[i] = static_cast<int>(100 + i);
        std::vector<int> const before = v;
        rnd::shuffle(v, h);
        bool placed = g == h; // the same words read
        for (std::size_t i = 0; i < n; ++i) placed = placed && v[i] == before[s(i)];
        LEVER_TEST_CHECK(placed && permute(inverse(s), before) == v);

        // The arrangement is the beginning of that permutation, the combination its set; the draws read
        // are the first ones of the shuffle, of bounds n, n − 1, …
        philox4x64 a(seed), c(seed), twin(seed);
        word const dealt = rnd::uniform_in(combin::arrangements(n, k), a);
        bool begins = dealt.size() == k;
        for (std::size_t i = 0; i < k; ++i) begins = begins && dealt[i] == s(i);
        subset const hand = rnd::uniform_in(combin::combinations(n, k), c);
        for (std::uint64_t i = 0; i < k && n - i > 1; ++i) (void)rnd::uniform_below(n - i, twin);
        LEVER_TEST_CHECK(begins && hand == subset(dealt) && a == twin && c == twin);
        LEVER_TEST_CHECK(combin::arrangements(n, k).contains(dealt) && combin::combinations(n, k).contains(hand));

        // A word: k draws below n, its letters in their order.
        philox4x64 w(seed), letters(seed);
        word const drawn_word = rnd::uniform_in(combin::words(n, k), w);
        bool lettered = drawn_word.size() == k;
        for (std::size_t i = 0; i < k; ++i) lettered = lettered && drawn_word[i] == (n > 1 ? rnd::uniform_below(n, letters) : 0);
        LEVER_TEST_CHECK(lettered && w == letters);

        // A subset: the places of the letters 1 of the word of two letters drawn with the same words.
        philox4x64 p(seed), q(seed);
        subset const part = rnd::uniform_in(combin::subsets(n), p);
        word const coins = rnd::uniform_in(combin::words(2, n), q);
        bool kept = p == q;
        for (std::size_t i = 0; i < n; ++i) kept = kept && part.contains(i) == (coins[i] == 1);
        LEVER_TEST_CHECK(kept && combin::subsets(n).contains(part));

        // A derangement: the first shuffle in which no card comes to its own place, each shuffle left
        // at the first such card.
        if (n != 1) {
            philox4x64 d(seed), again(seed);
            permutation const deranged = rnd::uniform_in(combin::derangements(n), d);
            std::vector<std::size_t> pack(n);
            for (bool accepted = false; !accepted;) {
                for (std::size_t i = 0; i < n; ++i) pack[i] = i;
                accepted = true;
                for (std::size_t i = 0; i < n && accepted; ++i) {
                    if (n - i > 1) {
                        std::size_t const j = i + static_cast<std::size_t>(rnd::uniform_below(n - i, again));
                        std::size_t const held = pack[i];
                        pack[i] = pack[j];
                        pack[j] = held;
                    }
                    accepted = pack[i] != i;
                }
            }
            LEVER_TEST_CHECK(deranged == permutation(pack) && fixed_points(deranged) == 0 && d == again);
        }

        // A ranked class with no making of its own: one draw below its number of objects, the rank.
        if (n <= 6 && k <= 5) {
            philox4x64 r(seed), ranks(seed);
            plain_words const plain{combin::words(n, k)};
            word const by_rank = rnd::uniform_in(plain, r);
            std::uint64_t const size = plain.size();
            LEVER_TEST_CHECK(by_rank == plain[size > 1 ? rnd::uniform_below(size, ranks) : 0] && r == ranks);
        }
    }

    // A pack far too large to be laid out: the cards are those of the same shuffle.
    philox4x64 g(7), twin(7);
    word const far = rnd::uniform_in(combin::arrangements(1000000000000u, 3), g);
    std::uint64_t const first = rnd::uniform_below(1000000000000u, twin);
    LEVER_TEST_CHECK(far.size() == 3 && far[0] == first && combin::arrangements(1000000000000u, 3).contains(far));
    subset const few = rnd::uniform_in(combin::combinations(~std::uint64_t{0}, 4), g);
    LEVER_TEST_CHECK(few.size() == 4 && combin::combinations(~std::uint64_t{0}, 4).contains(few));

    // With select: a sample of the user's data without replacement, the same in order, with replacement.
    std::vector<std::string> const data{"a", "b", "c", "d", "e", "f"};
    philox4x64 s1(3), s2(3);
    subset const sample = rnd::uniform_in(combin::combinations(data.size(), 3), s1);
    word const ordered = rnd::uniform_in(combin::arrangements(data.size(), 3), s2);
    std::size_t common = 0;
    for (std::string const& x : select(ordered, data)) {
        for (std::string const& y : select(sample, data)) common += x == y ? 1 : 0;
    }
    word const resample = rnd::uniform_in(combin::words(data.size(), data.size()), s1);
    LEVER_TEST_CHECK(common == 3 && select(resample, data).size() == data.size());

    // A class with no object has no uniform law; a class of 2^64 objects or more with no making of its
    // own has no rank of 64 bits to draw.
    philox4x64 e(1), untouched(1);
    LEVER_TEST_CHECK(refuses([&] { return rnd::uniform_in(combin::arrangements(3, 5), e); }));
    LEVER_TEST_CHECK(refuses([&] { return rnd::uniform_in(combin::derangements(1), e); }));
    LEVER_TEST_CHECK(refuses([&] { return rnd::uniform_in(combin::words(0, 2), e); }));
    LEVER_TEST_CHECK(refuses([&] { return rnd::uniform_in(plain_words{combin::words(2, 64)}, e); }));
    // What needs no draw reads nothing: the one object of a class of one.
    LEVER_TEST_CHECK(rnd::uniform_in(combin::permutations(1), e) == permutation{0} && rnd::uniform_in(combin::words(1, 5), e) == word{0, 0, 0, 0, 0});
    LEVER_TEST_CHECK(rnd::uniform_in(combin::subsets(0), e) == subset{} && rnd::uniform_in(combin::derangements(0), e) == permutation{} && e == untouched);
    LEVER_TEST_CHECK(plain_words{combin::words(1, 2)} == plain_words{combin::words(1, 2)});
    return LEVER_TEST_RESULT();
}
