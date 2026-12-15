// Classes of objects (docs/combinatorics/README.md): the podiums of a race, the codes of a lock, a
// draw of names, the orders of a pack of cards — how many they are, all of them in order, the rank of
// one and the one of a rank. Built and run as the test example.combinatorics.classes; it returns
// nonzero if a result differs.

#include <lever/combinatorics>
#include <lever/integer>

#include <array>
#include <cstddef>
#include <cstdio>
#include <string>

namespace combin = lever::combinatorics;

int main() {
    using lever::integer;
    int failures = 0;

    // The podiums of a race of 5 runners: the arrangements of 3 among 5, words of 3 different letters.
    std::array<std::string, 5> const runners{"Ada", "Blaise", "Carl", "David", "Emmy"};
    auto const podiums = combin::arrangements(5, 3);
    failures += !(podiums.size() == 60 && cardinal<integer>(podiums) == 60);

    // A word designates runners by their indices; select applies it to the sequence, copying nothing.
    combin::word const podium{4, 0, 2};
    std::string names;
    for (std::string const& runner : select(podium, runners)) names += runner + " ";
    failures += !(names == "Emmy Ada Carl " && podiums.contains(podium) && !podiums.contains({4, 4, 2}));

    // All of them, in the order of a dictionary; the place of a podium in this order is its rank.
    std::size_t place = 0, ada_first = 0;
    for (combin::word const& p : podiums) {
        failures += !(rank(podiums, p) == place && podiums[place] == p);
        ada_first += p[0] == 0 ? 1 : 0;
        ++place;
    }
    failures += !(place == 60 && ada_first == 12 && rank(podiums, podium) == 49);
    std::printf("60 podiums; (Emmy, Ada, Carl) is the one of rank %llu\n", static_cast<unsigned long long>(rank(podiums, podium)));

    // The codes of a lock of 4 wheels of 10 digits: the words of length 4 on 10 letters. The rank of a
    // code is the number it writes.
    auto const codes = combin::words(10, 4);
    failures += !(codes.size() == 10000 && rank(codes, {2, 7, 1, 8}) == 2718 && codes[9999] == combin::word{9, 9, 9, 9});

    // A draw of names among 4 people where nobody draws their own: the derangements. A class that is
    // not ranked: it is listed, in the order of the permutations.
    std::size_t draws = 0;
    for (lever::permutation const& draw : combin::derangements(4)) {
        failures += !(fixed_points(draw) == 0);
        ++draws;
    }
    failures += !(draws == 9 && combin::derangements(4).size() == 9 && *combin::derangements(4).begin() == lever::permutation{1, 0, 3, 2});

    // The orders of a pack of 52 cards: 52! of them, far more than 2^64. The number in 64 bits is
    // refused; in ℤ it is exact, and so are the ranks.
    auto const orders = combin::permutations(52);
    bool refused = false;
    try {
        (void)orders.size();
    } catch (lever::outside_domain const&) {
        refused = true;
    }
    integer const number = cardinal<integer>(orders);
    failures += !(refused && lever::to_decimal(number) == "80658175170943878571660636856403766975289505440883277824000000000000");

    // The order of a new pack is the first one; the pack reversed is the last one; and every number
    // below 52! is the rank of exactly one order.
    lever::permutation const reversed = orders[number - 1];
    failures += !(rank<integer>(orders, lever::permutation::identity(52)) == 0 && reversed(0) == 51 && reversed(51) == 0);
    integer const somewhere = lever::from_decimal("31415926535897932384626433832795028841971693993751058209749445923").value();
    failures += !(rank<integer>(orders, orders[somewhere]) == somewhere);

    std::printf("%s\n", failures == 0 ? "classes: every result as expected" : "classes: a result differs");
    return failures;
}
