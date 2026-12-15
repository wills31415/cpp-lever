// lever::combinatorics::subset: its constructions (an element written twice counts once), membership,
// the order of the binary writing, the operations of sets by their operators and by their names, the
// complement, select; a subset as a set of lever::sets, whose conformance suite it passes; constant
// evaluation.
#include <lever/combinatorics>
#include <lever/sets>

#include "../support/check.hpp"
#include "../support/conformance.hpp"

#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <string>
#include <vector>

namespace combin = lever::combinatorics;

namespace {

using combin::subset;

static_assert(std::regular<subset> && std::totally_ordered<subset> && std::three_way_comparable<subset, std::strong_ordering>);
static_assert(!std::convertible_to<std::vector<std::size_t>, subset>);        // from a sequence: explicit
static_assert(std::ranges::contiguous_range<subset>);
static_assert(lever::conformance::set_operations<subset, std::size_t>);       // a set for lever::sets

constexpr bool elements_and_membership() {
    subset const hand{17, 3, 22};
    subset const none;
    std::size_t written = 0;
    for (std::size_t const element : hand) written = written * 100 + element;   // increasing
    return hand.size() == 3 && written == 31722 && hand.contains(3) && hand.contains(17) && hand.contains(22) && !hand.contains(4) &&
           !hand.contains(0) && !hand.contains(23) && !none.contains(0) && none.is_empty() && !hand.is_empty() && none.size() == 0 &&
           subset{3, 3, 17} == subset{3, 17} && subset{3, 3, 3}.size() == 1 && subset{17, 3} == subset{3, 17} && hand != subset{3, 17} &&
           subset(std::array<std::size_t, 4>{5, 1, 5, 0}) == subset{0, 1, 5} && subset(combin::word{2, 0, 2}) == subset{0, 2} &&
           combin::word(subset{9, 4}) == combin::word{4, 9} && hand.data()[0] == 3;
}
static_assert(elements_and_membership());

// The order of the binary writing Σ 2ⁱ: ∅, {0}, {1}, {0, 1}, {2}, …
constexpr std::uint64_t binary(subset const& s) {
    std::uint64_t number = 0;
    for (std::size_t const element : s) number |= std::uint64_t{1} << element;
    return number;
}
constexpr subset of_bits(std::uint64_t number) {
    subset s;
    for (std::size_t place = 0; place < 64; ++place) {
        if ((number >> place & 1) != 0) {
            s |= subset{place};
        }
    }
    return s;
}
constexpr bool order() {
    for (std::uint64_t a = 0; a < 10; ++a) { // a few here, within every compiler's limit of steps; more below
        for (std::uint64_t b = 0; b < 10; ++b) {
            if ((of_bits(a) <=> of_bits(b)) != (a <=> b) || (of_bits(a) == of_bits(b)) != (a == b) || binary(of_bits(a)) != a) {
                return false;
            }
        }
    }
    return subset{} < subset{0} && subset{5} < subset{3, 5} && subset{0, 1, 2} < subset{3} && subset{0, 3} < subset{1, 3} &&
           subset{0, 1} < subset{2} && subset{1000} > subset{0, 1, 2, 999};           // not the inclusion, not the size
}
static_assert(order());

constexpr bool operations() {
    subset const hand{3, 17, 22}, other{3, 4};
    subset const none;
    subset grown = hand;
    grown |= other;
    subset cut = hand;
    cut &= subset{3, 4, 22};
    subset less = hand;
    less -= other;
    subset either = hand;
    either ^= other;
    return (hand | other) == subset{3, 4, 17, 22} && union_of(hand, other) == (hand | other) && (hand & other) == subset{3} &&
           intersection(hand, other) == (hand & other) && (hand - other) == subset{17, 22} && difference(hand, other) == (hand - other) &&
           (other - hand) == subset{4} && (hand ^ other) == subset{4, 17, 22} && symmetric_difference(hand, other) == (hand ^ other) &&
           grown == subset{3, 4, 17, 22} && cut == subset{3, 22} && less == subset{17, 22} && either == subset{4, 17, 22} &&
           (hand | none) == hand && (hand & none) == none && (hand - none) == hand && (hand ^ hand) == none && (none | none) == none &&
           hand.subset_of(subset{3, 17, 22, 40}) && hand.subset_of(hand) && !hand.subset_of(subset{3, 17}) && none.subset_of(hand) &&
           !hand.subset_of(none) && !subset{4}.subset_of(hand) &&
           complement(subset{0, 2}, 4) == subset{1, 3} && complement(none, 3) == subset{0, 1, 2} && complement(subset{0, 1, 2}, 3) == none &&
           complement(subset{1, 7}, 3) == subset{0, 2} && complement(hand, 0) == none;
}
static_assert(operations());

constexpr bool selection() {
    std::array<int, 6> const squares{0, 1, 4, 9, 16, 25};
    subset const chosen{4, 1, 5};
    auto const view = select(chosen, squares);
    int total = 0;
    for (int const square : view) total += square;
    return view.size() == 3 && view[0] == 1 && view[1] == 16 && view[2] == 25 && total == 42 &&
           select(subset{5, 0}, squares)[1] == 25 && select(subset{}, squares).size() == 0;     // a temporary subset: the view keeps it
}
static_assert(selection());

template <class V>
concept selects_a_temporary = requires(subset const& s) { select(s, V()); };
static_assert(!selects_a_temporary<std::vector<int>>);

template <class F>
bool refuses(F compute) {
    try {
        compute();
    } catch (lever::outside_domain const&) {
        return true;
    }
    return false;
}

// A subset of {0, …, 11} by index: the places of the low bits of a mixed number.
subset drawn(std::uint64_t u) {
    std::vector<std::size_t> elements;
    std::uint64_t const bits = lever::mix(u, 0);
    for (std::size_t place = 0; place < 12; ++place) {
        if ((bits >> place & 1) != 0) {
            elements.push_back(place);
        }
    }
    return subset(elements);
}

} // namespace

int main() {
    // The laws of the operations on sets, by the conformance suite of lever::sets, which knows nothing
    // of this type.
    LEVER_TEST_CHECK(lever::test::failure(lever::conformance::check_set_operations<subset>(
        drawn, [](std::uint64_t u) { return static_cast<std::size_t>(u % 14); }, {.cases = 2000})).empty());

    // The order is that of the binary writing, on every pair of subsets of {0, …, 6}.
    for (std::uint64_t a = 0; a < 128; ++a) {
        for (std::uint64_t b = 0; b < 128; ++b) {
            LEVER_TEST_CHECK((of_bits(a) <=> of_bits(b)) == (a <=> b) && (of_bits(a) == of_bits(b)) == (a == b));
        }
    }

    // The laws of the union, of the differences and of the complement, against membership.
    for (std::uint64_t u = 0; u < 600; ++u) {
        subset const a = drawn(2 * u), b = drawn(2 * u + 1);
        for (std::size_t x = 0; x < 14; ++x) {
            LEVER_TEST_CHECK((a | b).contains(x) == (a.contains(x) || b.contains(x)));
            LEVER_TEST_CHECK((a & b).contains(x) == (a.contains(x) && b.contains(x)));
            LEVER_TEST_CHECK((a - b).contains(x) == (a.contains(x) && !b.contains(x)));
            LEVER_TEST_CHECK((a ^ b).contains(x) == (a.contains(x) != b.contains(x)));
            LEVER_TEST_CHECK(complement(a, 12).contains(x) == (x < 12 && !a.contains(x)));
        }
        LEVER_TEST_CHECK((a | b).size() + (a & b).size() == a.size() + b.size());          // |A ∪ B| + |A ∩ B| = |A| + |B|
        LEVER_TEST_CHECK(a.subset_of(b) == ((a | b) == b) && (a < b) == (binary(a) < binary(b)));
        LEVER_TEST_CHECK(complement(complement(a, 12), 12) == a && (a ^ b) == ((a | b) - (a & b)));
    }

    // select: references into the sequence of the user, in increasing order of the indices.
    std::vector<std::string> const deck{"7♠", "8♠", "9♠", "10♠", "J♠", "Q♠"};
    subset const hand{4, 0, 2};
    std::string cards;
    auto const view = select(hand, deck);
    static_assert(std::ranges::input_range<decltype(view)>);
    for (std::string const& card : view) cards += card + " ";
    LEVER_TEST_CHECK(cards == "7♠ 9♠ J♠ " && &view[2] == &deck[4]);
    LEVER_TEST_CHECK(refuses([&] { return select(subset{6}, deck).size(); }) && !refuses([&] { return select(subset{5}, deck).size(); }));
    return LEVER_TEST_RESULT();
}
