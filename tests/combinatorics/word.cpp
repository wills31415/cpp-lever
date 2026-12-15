// lever::combinatorics::word: its constructions, its letters, the order of a dictionary; select, the
// view of the elements that a word designates in a sequence of the user; constant evaluation.
#include <lever/combinatorics>

#include "../support/check.hpp"

#include <array>
#include <compare>
#include <concepts>
#include <cstddef>
#include <ranges>
#include <string>
#include <vector>

namespace combin = lever::combinatorics;

namespace {

using combin::word;

static_assert(std::regular<word> && std::totally_ordered<word> && std::three_way_comparable<word, std::strong_ordering>);
static_assert(!std::convertible_to<std::vector<std::size_t>, word>);          // from a sequence: explicit
static_assert(std::ranges::contiguous_range<word>);

constexpr bool letters_and_order() {
    word const podium{7, 2, 9};
    word const none;
    std::size_t total = 0;
    for (std::size_t const letter : podium) total += letter;
    return podium.size() == 3 && podium[0] == 7 && podium[1] == 2 && podium[2] == 9 && total == 18 && none.size() == 0 &&
           none == word{} && podium == word(std::array<std::size_t, 3>{7, 2, 9}) && podium != word{7, 2} && podium != word{7, 9, 2} &&
           word{2, 7, 9} < podium && word{7, 2} < podium && podium < word{7, 3} && none < word{0} && word{0} < word{0, 0} &&
           (podium <=> podium) == std::strong_ordering::equal && word{5} == word{5} && word{5}.size() == 1;
}
static_assert(letters_and_order());

constexpr bool selection() {
    std::array<int, 10> const squares{0, 1, 4, 9, 16, 25, 36, 49, 64, 81};
    word const podium{7, 2, 9};
    auto const view = select(podium, squares);
    int total = 0;
    for (int const square : view) total += square;
    auto const kept = select(word{1, 1, 0}, squares);                         // a temporary word: the view keeps it
    return view.size() == 3 && view[0] == 49 && view[1] == 4 && view[2] == 81 && total == 134 && kept.size() == 3 &&
           kept[0] == 1 && kept[2] == 0 && select(word{}, squares).size() == 0 && select(word{9, 9}, squares)[1] == 81;
}
static_assert(selection());

// A temporary sequence would not live as long as the view: refused at compile time.
template <class V>
concept selects_a_temporary = requires(word const& w) { select(w, V()); };
static_assert(!selects_a_temporary<std::vector<int>> && !selects_a_temporary<std::array<int, 3>>);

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
    std::vector<std::string> const runners{"Ada", "Blaise", "Carl", "David", "Emmy"};
    word const podium{4, 0, 2};
    auto const view = select(podium, runners);
    static_assert(std::ranges::input_range<decltype(view)>);
    std::string names;
    for (std::string const& runner : view) names += runner + " ";
    LEVER_TEST_CHECK(names == "Emmy Ada Carl " && &view[0] == &runners[4]);   // references: nothing is copied

    // A letter that is no index of the sequence.
    LEVER_TEST_CHECK(refuses([&] { return select(word{5}, runners).size(); }));
    LEVER_TEST_CHECK(refuses([&] { return select(word{0, 1, 7}, runners).size(); }));
    LEVER_TEST_CHECK(!refuses([&] { return select(word{4, 4, 4}, runners).size(); }));

    // A word and a permutation read each other as sequences.
    lever::permutation const s{2, 0, 1};
    LEVER_TEST_CHECK(word(s) == word{2, 0, 1} && lever::permutation(word{2, 0, 1}) == s);
    LEVER_TEST_CHECK(refuses([] { return lever::permutation(word{2, 2, 1}).size(); }));   // no permutation
    LEVER_TEST_CHECK(word(std::vector<std::size_t>{3, 1}) == word{3, 1});
    return LEVER_TEST_RESULT();
}
