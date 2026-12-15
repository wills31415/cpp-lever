// Products of sets (docs/sets/README.md): a rectangle of a grid and a hole in it, the difference of
// two sets as finitely many disjoint pieces, and the product as one notion — the power is a product,
// the product is associative, a point is whatever has its coordinates. Built and run as the test
// example.sets.products; it returns nonzero if a result differs.

#include <lever/rational>
#include <lever/sets>

#include <array>
#include <cstdio>
#include <tuple>

int main() {
    namespace sets = lever::sets;
    using lever::rational;
    using cells = sets::interval<int>;
    int failures = 0;

    // A board of 8 columns and 6 rows, and a pond of 3 × 2 cells inside it.
    auto const board = sets::product(cells(0, 7), cells(0, 5));
    auto const pond = sets::product(cells(2, 4), cells(3, 4));
    failures += !(pond.subset_of(board) && board.contains(2, 3) && !board.contains(8, 0));

    // A point is whatever has its coordinates: the coordinates, an array, a tuple.
    failures += !(board.contains(std::array{7, 5}) && board.contains(std::tuple{7, 5}) && board.contains(7, 5));

    // The land: the board less the pond — no rectangle, but four of them, disjoint.
    auto const land = difference(board, pond);
    int rectangles = 0, cells_of_land = 0;
    for (auto const& rectangle : land) {
        auto const& [columns, rows] = rectangle;                  // its factors
        cells_of_land += (columns.upper() - columns.lower() + 1) * (rows.upper() - rows.lower() + 1);
        ++rectangles;
    }
    failures += !(rectangles == 4 && cells_of_land == 8 * 6 - 3 * 2 && land.contains(0, 0) && !land.contains(3, 3));
    std::printf("the land: %d rectangles, %d cells\n", rectangles, cells_of_land);

    // The same on the line: an interval less a smaller one is at most two intervals.
    auto const rest = difference(sets::interval<rational>(0, 10), sets::interval<rational>(3, 4));   // [0, 3[ ∪ ]4, 10]
    failures += !(rest.contains(rational(5, 2)) && !rest.contains(3) && !rest.contains(rational(7, 2)) && rest.contains(10));

    // One notion: the power is a product, and the product is associative.
    cells const side(0, 1);
    failures += !(sets::power<3>(side) == sets::product(side, side, side));
    failures += !(sets::product(sets::product(side, cells(2, 3)), cells(4, 5)) == sets::product(side, cells(2, 3), cells(4, 5)));

    // Factors of different kinds: a part of ℚ × ℤ.
    auto const strip = sets::product(sets::interval<rational>(0, 1), cells(0, 5));
    failures += !(strip.contains(rational(1, 3), 4) && !strip.contains(rational(4, 3), 4));

    // Finite unions: the cells of the land and of the pond together are the board, whatever the pieces.
    failures += !((land | pond) == board && (land & pond).is_empty());
    // On the line, a union keeps a normal form: [0, 3] ∪ [4, 6] is the interval [0, 6] of ℤ.
    auto const joined = cells(0, 3) | cells(4, 6);
    failures += !(joined.end() - joined.begin() == 1 && *joined.begin() == cells(0, 6));
    failures += !(complement(cells(0, 6)) == (cells(-sets::infinity, -1) | cells(7, sets::infinity)));

    // An empty factor empties the product.
    failures += !(sets::product(side, cells()).is_empty() && intersection(board, sets::product(cells(9, 12), cells(0, 5))).is_empty());

    std::printf("%s\n", failures == 0 ? "products: every result as expected" : "products: a result differs");
    return failures;
}
