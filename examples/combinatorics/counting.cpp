// The numbers of combinatorics (docs/combinatorics/README.md): hands of cards, anagrams, a draw of
// names, teams — each number in the ring where it is wanted: ℤ for the number itself, ℚ for a
// probability, 𝔽ₚ for a residue. Built and run as the test example.combinatorics.counting; it returns
// nonzero if a result differs.

#include <lever/combinatorics>
#include <lever/integer>
#include <lever/modular>
#include <lever/rational>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <vector>

namespace combin = lever::combinatorics;

int main() {
    using lever::integer;
    using lever::rational;
    int failures = 0;

    // The hands of 5 cards among 52, and those that are a flush (5 cards of one of the 4 suits).
    integer const hands = combin::binomial<integer>(52, 5);
    failures += !(hands == 2598960);
    rational const flush = 4 * combin::binomial<rational>(13, 5) / combin::binomial<rational>(52, 5);
    failures += !(flush == rational(33, 16660));
    std::printf("hands of 5 cards: %s; a flush: 33/16660\n", lever::to_decimal(hands).c_str());

    // The anagrams of MISSISSIPPI: 11 letters, M once, I and S four times, P twice.
    failures += !(combin::multinomial<integer>({1, 4, 4, 2}) == 34650);

    // The ordered podiums of 3 among 10 runners; 10 people in 3 teams, none empty.
    failures += !(combin::falling_factorial<integer>(10, 3) == 720 && combin::stirling_second<integer>(10, 3) == 9330);

    // A draw of names among 10 people where nobody draws their own: a derangement. Its probability
    // is close to 1/e already.
    rational const nobody = combin::subfactorial<rational>(10) / combin::factorial<rational>(10);
    failures += !(nobody == rational(16481, 44800));
    std::printf("nobody draws their own name, among 10: 16481/44800 = 0.36787946...\n");

    // No number of 64 bits holds 30!; an integer does.
    failures += lever::to_decimal(combin::factorial<integer>(30)) != "265252859812191058636308480000000";

    // In 𝔽₇ the residue of a number of objects, where a quotient of factorials would be 0 / 0.
    using F7 = lever::modular<7>;
    failures += !(combin::factorial<F7>(7) == F7(0) && combin::binomial<F7>(7, 7) == F7(1) && combin::binomial<F7>(10, 3) == F7(1));
    // The same in a large prime field, for a number of 30 000 digits.
    using Fp = lever::modular<1000000007>;
    failures += !(combin::binomial<Fp>(100000, 50000) == Fp(149033233));

    // The permutations of 6 elements, listed and sorted by their number of cycles: the Stirling numbers
    // of the first kind; those with no fixed point: the subfactorial.
    std::array<std::size_t, 7> with_cycles{};
    std::size_t derangements = 0;
    std::vector<std::size_t> images{0, 1, 2, 3, 4, 5};
    do {
        lever::permutation const s(images);
        ++with_cycles[cycle_count(s)];
        derangements += fixed_points(s) == 0 ? 1 : 0;
    } while (std::next_permutation(images.begin(), images.end()));
    for (std::size_t k = 0; k <= 6; ++k) failures += !(combin::stirling_first<integer>(6, k) == integer(with_cycles[k]));
    failures += !(combin::subfactorial<integer>(6) == integer(derangements) && derangements == 265);

    // The partitions of a set of 5 elements, by their number of blocks: 1 + 15 + 25 + 10 + 1 = 52.
    integer partitions(0);
    for (unsigned k = 0; k <= 5; ++k) partitions = partitions + combin::stirling_second<integer>(5, k);
    failures += !(partitions == combin::bell<integer>(5) && partitions == 52);

    // The Catalan numbers: 1, 1, 2, 5, 14, 42 — the ways to parenthesize a product of n + 1 factors.
    failures += !(combin::catalan<integer>(4) == 14 && combin::catalan<integer>(5) == 42);

    std::printf("%s\n", failures == 0 ? "counting: every result as expected" : "counting: a result differs");
    return failures;
}
