// The classes of objects of lever::combinatorics — words, arrangements, permutations, derangements,
// combinations, subsets: their listings and their ranks against the reference vectors (itertools and SymPy,
// tests/combinatorics/classes_vectors.hpp), the two forms of a number (64 bits, a ring), the classes
// of 2^64 objects or more, the objects made from choices (against the shuffle written again in the
// generator of the vectors, and every sequence of choices gone through), the conformance suites on
// many classes, what is refused, constant evaluation.
#include <lever/combinatorics>
#include <lever/integer>
#include <lever/modular>
#include <lever/notions/big_integers/text.hpp>

#include "../support/check.hpp"
#include "../support/conformance.hpp"
#include "classes_vectors.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <ranges>
#include <string_view>
#include <vector>

namespace combin = lever::combinatorics;

namespace {

using combin::subset;
using combin::word;
using lever::integer;
using lever::permutation;
namespace conformance = lever::conformance;
namespace vectors = lever::test::classes_vectors;
using lever::test::failure;

// The two levels of the protocol; a listing is gone through once (an input range).
static_assert(combin::ranked_class<combin::words> && combin::ranked_class<combin::arrangements>);
static_assert(combin::ranked_class<combin::permutations> && combin::ranked_class<combin::combinations>);
static_assert(combin::ranked_class<combin::subsets> && std::ranges::input_range<combin::subsets>);
static_assert(combin::combinatorial_class<combin::derangements> && !combin::ranked_class<combin::derangements>);
static_assert(!combin::combinatorial_class<word> && !combin::combinatorial_class<int>);
static_assert(std::ranges::input_range<combin::arrangements> && !std::ranges::forward_range<combin::arrangements>);
static_assert(std::ranges::input_range<combin::derangements>);
static_assert(std::same_as<std::ranges::range_reference_t<combin::permutations>, permutation const&>);

// A machine integer is no ring: the form in a ring refuses it.
template <class R>
concept counts_in = requires(combin::arrangements const& c, word const& w) {
    cardinal<R>(c);
    rank<R>(c, w);
};
static_assert(counts_in<integer> && counts_in<lever::modular<7>> && !counts_in<std::uint64_t> && !counts_in<int>);

constexpr bool in_constant_evaluation() {
    auto const podiums = combin::arrangements(10, 3);
    auto const few = combin::arrangements(6, 3);       // gone through whole, within every compiler's limit of steps
    std::uint64_t place = 0;
    bool ranked = true;
    for (word const& w : few) ranked = ranked && rank(few, w) == place++ && few[place - 1] == w;
    std::uint64_t free_of_fixed_points = 0;
    for (permutation const& s : combin::derangements(5)) free_of_fixed_points += fixed_points(s) == 0 ? 1 : 0;
    return ranked && place == 120 && few.size() == 120 && podiums.size() == 720 && rank(podiums, {7, 2, 9}) == 527 && podiums[527] == word{7, 2, 9} &&
           podiums.contains({7, 2, 9}) && !podiums.contains({7, 7, 9}) && !podiums.contains({7, 2}) && !podiums.contains({7, 2, 10}) &&
           cardinal<lever::modular<7>>(podiums) == lever::modular<7>(720) && combin::words(2, 3)[5] == word{1, 0, 1} &&
           combin::permutations(4)[23] == permutation{3, 2, 1, 0} && rank(combin::permutations(4), permutation{3, 2, 1, 0}) == 23 &&
           free_of_fixed_points == 44 && combin::derangements(5).size() == 44 && combin::words(3, 0).size() == 1 &&
           combin::words(0, 3).size() == 0 && combin::arrangements(3, 5).size() == 0 && combin::derangements(1).size() == 0 &&
           combin::derangements(0).size() == 1 && combin::permutations(0).size() == 1;
}
static_assert(in_constant_evaluation());

constexpr bool subsets_in_constant_evaluation() {
    auto const hands = combin::combinations(52, 5);
    auto const few = combin::combinations(7, 3);
    std::uint64_t place = 0;
    bool ranked = true;
    for (subset const& s : few) ranked = ranked && rank(few, s) == place++ && few[place - 1] == s;
    std::uint64_t parts = 0;
    for (subset const& s : combin::subsets(5)) parts += rank(combin::subsets(5), s) == parts ? 1 : 100;
    return ranked && place == 35 && hands.size() == 2598960 && rank(hands, {0, 1, 2, 3, 4}) == 0 &&
           hands[2598959] == subset{47, 48, 49, 50, 51} && rank(hands, hands[1000000]) == 1000000 && hands.contains({3, 17, 22, 40, 51}) &&
           !hands.contains({3, 17, 22, 40}) && !hands.contains({3, 17, 22, 40, 52}) && parts == 32 && combin::subsets(10)[5] == subset{0, 2} &&
           rank(combin::subsets(10), {0, 2}) == 5 && combin::subsets(0).size() == 1 && combin::combinations(3, 5).size() == 0 &&
           combin::combinations(5, 0).size() == 1 && cardinal<lever::modular<7>>(combin::subsets(10)) == lever::modular<7>(1024) &&
           // The combinations among n are the first ones among n + 1: the rank does not depend on n.
           rank(combin::combinations(10, 3), {2, 5, 7}) == rank(combin::combinations(52, 3), {2, 5, 7});
}
static_assert(subsets_in_constant_evaluation());

integer parse(std::string_view text) {
    auto const magnitude = lever::big_integers::from_hex(text);
    if (!magnitude) {
        std::fprintf(stderr, "invalid vector: %.*s\n", static_cast<int>(text.size()), text.data());
        ++lever::test::failures;
        return integer();
    }
    return integer(*magnitude);
}

word word_at(std::size_t const* letters, std::size_t length) { return word(std::vector<std::size_t>(letters, letters + length)); }
permutation permutation_at(std::size_t const* images, std::size_t n) { return permutation(std::vector<std::size_t>(images, images + n)); }
subset subset_at(std::size_t const* elements, std::size_t k) { return subset(std::vector<std::size_t>(elements, elements + k)); }

// The listing of the class c is the one of the vectors, object after object; for a ranked class, the
// place of each object is its rank, in 64 bits and in ℤ, and the object of that rank is this object.
template <class C, class Read>
void listed_as(C const& c, vectors::listing const& v, Read read) {
    std::size_t place = 0;
    for (auto const& x : c) {
        if (place >= v.objects) {
            break;
        }
        auto const expected = read(vectors::letters + v.first + place * static_cast<std::size_t>(v.k), static_cast<std::size_t>(v.k));
        LEVER_TEST_CHECK(x == expected && c.contains(expected));
        if constexpr (combin::ranked_class<C>) {
            LEVER_TEST_CHECK(rank(c, expected) == place && rank<integer>(c, expected) == integer(place));
            LEVER_TEST_CHECK(c[place] == expected && c[integer(place)] == expected);
        }
        ++place;
    }
    std::size_t listed = 0;
    for (auto const& x : c) listed += c.contains(x) ? 1 : 0;
    LEVER_TEST_CHECK(listed == v.objects && place == v.objects && c.size() == v.objects && cardinal<integer>(c) == integer(v.objects));
}

// An object of a large class: its rank in ℤ, the object of that rank; in 64 bits when the class has
// fewer than 2^64 objects, and the refusal of that form otherwise.
template <class C, class X>
void ranked_as(C const& c, X const& x, integer const& expected) {
    LEVER_TEST_CHECK(c.contains(x) && rank<integer>(c, x) == expected && c[expected] == x);
    LEVER_TEST_CHECK(rank<lever::modular<1000000007>>(c, x) == lever::modular<1000000007>(expected));
    bool fits = true;
    try {
        (void)c.size();
    } catch (lever::outside_domain const&) {
        fits = false;
    }
    integer const two_to_64 = integer(~std::uint64_t{0}) + integer(1);
    LEVER_TEST_CHECK(fits == (cardinal<integer>(c) < two_to_64));
    if (fits) {
        std::uint64_t const r = rank(c, x);
        LEVER_TEST_CHECK(integer(r) == expected && c[r] == x && integer(c.size()) == cardinal<integer>(c));
    } else {
        bool refused = false;
        try {
            (void)rank(c, x);
        } catch (lever::outside_domain const&) {
            refused = true;
        }
        LEVER_TEST_CHECK(refused);
    }
}

// A ranked class that says nothing of how its objects are made from choices: the words, without
// from_choices. It is made from one choice, below its number of objects.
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
static_assert(combin::ranked_class<plain_words>);

// The same choices: the arrangement is the beginning of the permutation, the combination its set; the
// subset is the places of the letters 1 of the word; a derangement refused at the first card at its
// own place.
constexpr bool made_from_the_same_choices() {
    std::uint64_t const choices[] = {3, 0, 2, 1, 0};
    std::size_t at = 0;
    auto choose = [&](std::uint64_t) { return choices[at++]; };
    permutation s;
    word w, letters;
    subset hand, part;
    bool ok = from_choices(combin::permutations(6), choose, s) && at == 5 && s == permutation{3, 1, 4, 2, 0, 5};
    at = 0;
    ok = ok && from_choices(combin::arrangements(6, 3), choose, w) && at == 3 && w == word{s(0), s(1), s(2)};
    at = 0;
    ok = ok && from_choices(combin::combinations(6, 3), choose, hand) && at == 3 && hand == subset(w);
    std::uint64_t const coins[] = {1, 0, 1, 1};
    at = 0;
    auto flip = [&](std::uint64_t) { return coins[at++]; };
    ok = ok && from_choices(combin::subsets(4), flip, part) && part == subset{0, 2, 3};
    at = 0;
    ok = ok && from_choices(combin::words(2, 4), flip, letters) && letters == word{1, 0, 1, 1};
    std::uint64_t const turns[] = {1, 1, 1}, stays[] = {0, 1, 1};
    at = 0;
    auto turn = [&](std::uint64_t) { return turns[at++]; };
    permutation d;
    ok = ok && from_choices(combin::derangements(4), turn, d) && d == permutation{1, 2, 3, 0};
    at = 0;
    auto stay = [&](std::uint64_t) { return stays[at++]; };
    ok = ok && !from_choices(combin::derangements(4), stay, d) && at == 1;
    // No object, no choice: an empty class refuses; a class of one object asks nothing.
    at = 0;
    ok = ok && !from_choices(combin::arrangements(3, 5), choose, w) && !from_choices(combin::derangements(1), choose, d) &&
         !from_choices(combin::words(0, 2), choose, w) && from_choices(combin::words(1, 3), choose, w) && w == word{0, 0, 0} &&
         from_choices(combin::permutations(1), choose, s) && from_choices(combin::subsets(0), choose, part) && at == 0;
    // A ranked class with no making of its own: one choice, the rank.
    std::uint64_t asked = 0;
    auto fifth = [&](std::uint64_t m) {
        asked = m;
        return std::uint64_t{5};
    };
    ok = ok && from_choices(plain_words{combin::words(2, 3)}, fifth, w) && asked == 8 && w == word{1, 0, 1};
    return ok;
}
static_assert(made_from_the_same_choices());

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
    // The listings of the small classes.
    for (auto const& v : vectors::words) listed_as(combin::words(v.n, v.k), v, word_at);
    for (auto const& v : vectors::arrangements) listed_as(combin::arrangements(v.n, v.k), v, word_at);
    for (auto const& v : vectors::permutations) listed_as(combin::permutations(v.n), v, permutation_at);
    for (auto const& v : vectors::derangements) listed_as(combin::derangements(v.n), v, permutation_at);
    for (auto const& v : vectors::combinations) listed_as(combin::combinations(v.n, v.k), v, subset_at);
    // The subsets of {0, …, n − 1}: the one of rank r is the set of the places of the bits of r.
    for (std::uint64_t n = 0; n <= 9; ++n) {
        auto const all = combin::subsets(n);
        std::uint64_t r = 0;
        for (subset const& s : all) {
            std::vector<std::size_t> bits;
            for (std::size_t place = 0; place < n; ++place) {
                if ((r >> place & 1) != 0) {
                    bits.push_back(place);
                }
            }
            LEVER_TEST_CHECK(s == subset(bits) && rank(all, s) == r && all[r] == s && all[integer(r)] == s && rank<integer>(all, s) == integer(r));
            ++r;
        }
        LEVER_TEST_CHECK(r == std::uint64_t{1} << n && all.size() == r);
    }

    // The ranks of objects of large classes.
    for (auto const& v : vectors::large_permutations) {
        ranked_as(combin::permutations(v.n), permutation_at(v.letters, static_cast<std::size_t>(v.n)), parse(v.rank));
    }
    for (auto const& v : vectors::large_arrangements) {
        ranked_as(combin::arrangements(v.n, v.k), word_at(v.letters, static_cast<std::size_t>(v.k)), parse(v.rank));
    }
    for (auto const& v : vectors::large_words) {
        ranked_as(combin::words(v.n, v.k), word_at(v.letters, static_cast<std::size_t>(v.k)), parse(v.rank));
    }
    for (auto const& v : vectors::large_combinations) {
        ranked_as(combin::combinations(v.n, v.k), subset_at(v.letters, static_cast<std::size_t>(v.k)), parse(v.rank));
    }
    for (auto const& v : vectors::large_subsets) {
        ranked_as(combin::subsets(v.n), subset_at(v.letters, static_cast<std::size_t>(v.k)), parse(v.rank));
    }

    // The conformance suites: every small class, whole, and large ones on their first objects and on
    // ranks drawn in them.
    for (std::uint64_t n = 0; n <= 6; ++n) {
        LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::permutations(n), {.cases = 800})).empty());
        LEVER_TEST_CHECK(failure(conformance::check_combinatorial_class(combin::derangements(n), {.cases = 800})).empty());
        for (std::uint64_t k = 0; k <= 7; ++k) {
            LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::arrangements(n, k), {.cases = 800})).empty());
            LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::words(n, k > 4 ? 4 : k), {.cases = 800})).empty());
        }
    }
    for (std::uint64_t n = 0; n <= 9; ++n) {
        LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::subsets(n), {.cases = 800})).empty());
        for (std::uint64_t k = 0; k <= n + 1; ++k) {
            LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::combinations(n, k), {.cases = 800})).empty());
        }
    }
    LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::combinations(52, 5))).empty());
    LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::combinations(67, 33))).empty());    // C(67, 33) < 2^64
    LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::combinations(68, 34))).empty());    // C(68, 34) > 2^64
    LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::combinations(1000000000, 3))).empty());
    LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::subsets(63))).empty());             // 2^63
    LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::subsets(64))).empty());             // 2^64 subsets
    LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::subsets(200))).empty());
    LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::permutations(20))).empty());        // 20! < 2^64
    LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::permutations(21))).empty());        // 21! > 2^64
    LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::permutations(52))).empty());
    LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::words(1000, 6))).empty());
    LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::words(2, 64))).empty());            // 2^64 words
    LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::arrangements(100, 9))).empty());
    LEVER_TEST_CHECK(failure(conformance::check_ranked_class(combin::arrangements(100, 40))).empty());
    LEVER_TEST_CHECK(failure(conformance::check_combinatorial_class(combin::derangements(20))).empty()); // !20 < 2^64
    LEVER_TEST_CHECK(failure(conformance::check_combinatorial_class(combin::derangements(60))).empty());

    // The objects made from choices, against the shuffle written again in the generator of the vectors.
    for (auto const& v : vectors::made_from_choices) {
        std::size_t read = 0;
        auto choose = [&](std::uint64_t m) {
            LEVER_TEST_CHECK(read < v.given && v.choices[read] < m);
            return read < v.given ? v.choices[read++] : std::uint64_t{0};
        };
        std::size_t const size = v.made == vectors::subset ? [&] {
            std::size_t ones = 0;
            for (std::size_t i = 0; i < v.given; ++i) ones += v.choices[i] == 1 ? 1 : 0;
            return ones;
        }() : static_cast<std::size_t>(v.k);
        bool accepted = false, same = false;
        switch (v.made) {
        case vectors::permutation: {
            permutation s;
            accepted = from_choices(combin::permutations(v.n), choose, s);
            same = s == permutation_at(v.object, size);
            break;
        }
        case vectors::derangement: {
            permutation s;
            accepted = from_choices(combin::derangements(v.n), choose, s);
            same = !accepted || s == permutation_at(v.object, size);
            break;
        }
        case vectors::arrangement: {
            word w;
            accepted = from_choices(combin::arrangements(v.n, v.k), choose, w);
            same = w == word_at(v.object, size);
            break;
        }
        case vectors::combination: {
            subset c;
            accepted = from_choices(combin::combinations(v.n, v.k), choose, c);
            same = c == subset_at(v.object, size);
            break;
        }
        case vectors::word: {
            word w;
            accepted = from_choices(combin::words(v.n, v.k), choose, w);
            same = w == word_at(v.object, size);
            break;
        }
        case vectors::subset: {
            subset c;
            accepted = from_choices(combin::subsets(v.n), choose, c);
            same = c == subset_at(v.object, size);
            break;
        }
        }
        LEVER_TEST_CHECK(accepted == v.accepted && same && read == v.read);
    }

    // Every sequence of choices, gone through: each object of the class is made, and by the same number
    // of sequences — the uniform law, with no generator.
    conformance::options const every{.cases = 60000};
    for (std::uint64_t n = 0; n <= 6; ++n) {
        LEVER_TEST_CHECK(failure(conformance::check_choices(combin::permutations(n), every)).empty());
        LEVER_TEST_CHECK(failure(conformance::check_choices(combin::derangements(n), every)).empty());
        LEVER_TEST_CHECK(failure(conformance::check_choices(combin::subsets(n), every)).empty());
        for (std::uint64_t k = 0; k <= n + 1; ++k) {
            LEVER_TEST_CHECK(failure(conformance::check_choices(combin::arrangements(n, k), every)).empty());
            LEVER_TEST_CHECK(failure(conformance::check_choices(combin::combinations(n, k), every)).empty());
            LEVER_TEST_CHECK(failure(conformance::check_choices(combin::words(n, k > 4 ? 4 : k), every)).empty());
            LEVER_TEST_CHECK(failure(conformance::check_choices(plain_words{combin::words(n, k > 4 ? 4 : k)}, every)).empty());
        }
    }
    // A pack too large to be laid out (the places touched are kept in a table): the same law.
    LEVER_TEST_CHECK(failure(conformance::check_choices(combin::arrangements(300, 2), {.cases = 100000})).empty());
    LEVER_TEST_CHECK(failure(conformance::check_choices(combin::combinations(300, 2), {.cases = 100000})).empty());
    LEVER_TEST_CHECK(plain_words{combin::words(2, 3)} == plain_words{combin::words(2, 3)});
    // Too many sequences to go through: the first ones, each making an object of the class.
    conformance::report const partial = conformance::check_choices(combin::permutations(20), {.cases = 500});
    LEVER_TEST_CHECK(partial.passed && partial.cases == 500);

    // The ranks given in ℤ, on every kind of ranked class, small and large.
    for (std::uint64_t n = 0; n <= 6; ++n) {
        LEVER_TEST_CHECK(failure(conformance::check_ranks_in<integer>(combin::permutations(n), {.cases = 60})).empty());
        LEVER_TEST_CHECK(failure(conformance::check_ranks_in<integer>(combin::subsets(n), {.cases = 60})).empty());
        for (std::uint64_t k = 0; k <= n + 1; ++k) {
            LEVER_TEST_CHECK(failure(conformance::check_ranks_in<integer>(combin::arrangements(n, k), {.cases = 60})).empty());
            LEVER_TEST_CHECK(failure(conformance::check_ranks_in<integer>(combin::words(n, k > 4 ? 4 : k), {.cases = 60})).empty());
            LEVER_TEST_CHECK(failure(conformance::check_ranks_in<integer>(combin::combinations(n, k), {.cases = 60})).empty());
        }
    }
    LEVER_TEST_CHECK(failure(conformance::check_ranks_in<integer>(combin::permutations(52), {.cases = 40})).empty());
    LEVER_TEST_CHECK(failure(conformance::check_ranks_in<integer>(combin::arrangements(100, 40), {.cases = 40})).empty());
    LEVER_TEST_CHECK(failure(conformance::check_ranks_in<integer>(combin::words(1000, 12), {.cases = 40})).empty());
    LEVER_TEST_CHECK(failure(conformance::check_ranks_in<integer>(combin::combinations(200, 60), {.cases = 40})).empty());
    LEVER_TEST_CHECK(failure(conformance::check_ranks_in<integer>(combin::subsets(200), {.cases = 40})).empty());

    // The number of objects where it leaves 64 bits: 20! fits, 21! does not; 2^64 words do not.
    LEVER_TEST_CHECK(combin::permutations(20).size() == 2432902008176640000u && refuses([] { return combin::permutations(21).size(); }));
    LEVER_TEST_CHECK(combin::words(2, 63).size() == std::uint64_t{1} << 63 && refuses([] { return combin::words(2, 64).size(); }));
    LEVER_TEST_CHECK(combin::derangements(20).size() == 895014631192902121u && refuses([] { return combin::derangements(21).size(); }));
    LEVER_TEST_CHECK(combin::arrangements(~std::uint64_t{0}, 1).size() == ~std::uint64_t{0} && refuses([] { return combin::arrangements(~std::uint64_t{0}, 2).size(); }));
    LEVER_TEST_CHECK(combin::words(1, 1000).size() == 1 && cardinal<integer>(combin::words(1, 1u << 20)) == integer(1));
    LEVER_TEST_CHECK(cardinal<integer>(combin::derangements(21)) == combin::subfactorial<integer>(21));
    LEVER_TEST_CHECK(cardinal<integer>(combin::words(7, 30)) == pow(integer(7), 30) && cardinal<lever::modular<7>>(combin::words(7, 30)) == lever::modular<7>(0));

    LEVER_TEST_CHECK(combin::subsets(63).size() == std::uint64_t{1} << 63 && refuses([] { return combin::subsets(64).size(); }));
    LEVER_TEST_CHECK(combin::combinations(67, 33).size() == 14226520737620288370u && refuses([] { return combin::combinations(68, 34).size(); }));
    LEVER_TEST_CHECK(cardinal<integer>(combin::combinations(68, 34)) == combin::binomial<integer>(68, 34));
    LEVER_TEST_CHECK(cardinal<integer>(combin::subsets(200)) == pow(integer(2), 200));

    // What is no rank, what is no object of the class.
    auto const hands = combin::combinations(52, 5);
    LEVER_TEST_CHECK(refuses([&] { return hands[2598960]; }) && refuses([&] { return hands[integer(2598960)]; }) && refuses([&] { return hands[integer(-1)]; }));
    LEVER_TEST_CHECK(refuses([&] { return rank(hands, {1, 2, 3, 4}); }) && refuses([&] { return rank<integer>(hands, {1, 2, 3, 4, 52}); }));
    LEVER_TEST_CHECK(refuses([] { return combin::subsets(5)[32]; }) && refuses([] { return combin::subsets(5)[integer(32)]; }));
    LEVER_TEST_CHECK(refuses([] { return rank(combin::subsets(5), {5}); }) && refuses([] { return combin::combinations(3, 5)[integer(0)]; }));
    LEVER_TEST_CHECK(combin::combinations(52, 5) == hands && combin::combinations(52, 4) != hands && combin::subsets() == combin::subsets(0));
    auto const podiums = combin::arrangements(10, 3);
    LEVER_TEST_CHECK(refuses([&] { return podiums[720]; }) && refuses([&] { return podiums[integer(720)]; }) && refuses([&] { return podiums[integer(-1)]; }));
    LEVER_TEST_CHECK(refuses([&] { return rank(podiums, {7, 7, 9}); }) && refuses([&] { return rank<integer>(podiums, {7, 2}); }));
    LEVER_TEST_CHECK(refuses([&] { return rank(podiums, {7, 2, 10}); }) && refuses([] { return combin::arrangements(3, 5)[integer(0)]; }));
    LEVER_TEST_CHECK(refuses([] { return combin::words(0, 2)[0]; }) && refuses([] { return combin::words(0, 2)[integer(0)]; }));
    LEVER_TEST_CHECK(refuses([] { return rank(combin::permutations(3), permutation{1, 0}); }) && refuses([] { return combin::permutations(3)[6]; }));
    LEVER_TEST_CHECK(refuses([] { return combin::permutations(3)[integer(6)]; }) && combin::permutations(3)[integer(5)] == permutation{2, 1, 0});

    // The classes are values.
    LEVER_TEST_CHECK(combin::arrangements(10, 3) == podiums && combin::arrangements(10, 4) != podiums && combin::words() == combin::words(0, 0));
    LEVER_TEST_CHECK(combin::permutations() == combin::permutations(0) && combin::derangements(4) != combin::derangements(5));

    // The arrangements of n letters among n are the permutations, written as words, in the same order.
    auto const all = combin::permutations(5);
    std::uint64_t place = 0;
    for (word const& w : combin::arrangements(5, 5)) {
        LEVER_TEST_CHECK(permutation(w) == all[place] && rank(all, permutation(w)) == place && word(all[place]) == w);
        ++place;
    }
    return LEVER_TEST_RESULT();
}
