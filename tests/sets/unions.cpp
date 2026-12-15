// The algebra of sets::finite_union: the union, the intersection, the difference, the symmetric
// difference and the complement, by their operators and their names, between finite unions and sets of
// the family alike; the normal form on the line (sorted, two intervals that touch made one); the
// equality of sets whatever the pieces (for unions of rectangles, which have no normal form); inclusion;
// membership against the definitions; constant evaluation. (The intervals against witness points:
// tests/sets/vectors.cpp; the laws on drawn sets: the semiring suite, tests/sets/products.cpp.)
#include <lever/integer>
#include <lever/rational>
#include <lever/sets>

#include "../support/check.hpp"

#include <cstddef>
#include <cstdint>

namespace {

namespace sets = lever::sets;
using lever::rational;
using I = sets::interval<int>;
using Q = sets::interval<rational>;
using unions = sets::finite_union<I>; // not U: a local of the headers has that name (MSVC C4459)

template <class S>
constexpr std::size_t pieces(sets::finite_union<S> const& u) {
    return static_cast<std::size_t>(u.end() - u.begin());
}

constexpr bool on_the_line() {
    auto const a = I(0, 3) | I(7, 9);
    return pieces(a) == 2 && a.contains(8) && !a.contains(5) && a.begin()[0] == I(0, 3) && a.begin()[1] == I(7, 9) &&
           // the normal form: sorted; two intervals that touch made one (in ℤ, [0, 3] and [4, 6] touch)
           (I(7, 9) | I(0, 3)).begin()[0] == I(0, 3) && pieces(I(0, 3) | I(4, 6)) == 1 && (I(0, 3) | I(4, 6)) == unions(I(0, 6)) &&
           pieces(Q(0, 1) | Q(sets::open(1), 2)) == 1 && (Q(0, 1) | Q(sets::open(1), 2)).begin()[0] == Q(0, 2) &&
           pieces(Q(0, sets::open(1)) | Q(sets::open(1), 2)) == 2 && !(Q(0, sets::open(1)) | Q(sets::open(1), 2)).contains(1) &&
           pieces(I(0, 2) | I(1, 5) | I(9, 9) | I(6, 8)) == 1 &&
           // the operations, by operator and by name
           (a & I(2, 8)) == (I(2, 3) | I(7, 8)) && intersection(a, unions(I(2, 8))) == (a & I(2, 8)) &&
           (a - I(1, 1)) == (I(0, 0) | I(2, 3) | I(7, 9)) && difference(a, unions(I(1, 1))) == (a - I(1, 1)) && pieces(a - I(1, 1)) == 3 &&
           (a ^ I(3, 7)) == (I(0, 2) | I(4, 6) | I(8, 9)) && symmetric_difference(a, unions(I(3, 7))) == (a ^ I(3, 7)) &&
           (a | I(4, 6)) == unions(I(0, 9)) && union_of(a, unions(I(4, 6))) == unions(I(0, 9)) && union_of(I(0, 1), I(5, 6)) == (I(0, 1) | I(5, 6)) &&
           symmetric_difference(I(0, 5), I(3, 9)) == (I(0, 2) | I(6, 9)) &&
           // between sets of the family: the intersection is a set of the family, the others finite unions
           (I(0, 5) & I(3, 9)) == I(3, 5) && (I(0, 5) - I(3, 9)) == unions(I(0, 2)) && (I(0, 5) | I(3, 9)) == unions(I(0, 9)) &&
           // the complement, in the line
           complement(a) == (I(-sets::infinity, -1) | I(4, 6) | I(10, sets::infinity)) && complement(complement(a)) == a &&
           complement(I(0, 5)).contains(6) && !complement(I(0, 5)).contains(5) && complement(unions()) == unions(I::entire()) &&
           complement(unions(I::entire())).is_empty() &&
           // inclusion and the laws of a ring
           a.subset_of(I(0, 9)) && !a.subset_of(I(0, 8)) && unions().subset_of(a) && (a | a) == a && (a & a) == a && (a - a).is_empty() &&
           (a ^ a).is_empty() && (a | unions()) == a && (a & unions()).is_empty();
}
static_assert(on_the_line());

constexpr bool compound_assignments() {
    unions a = I(0, 3);
    a |= I(7, 9);
    unions b = a;
    b &= I(2, 8);
    unions c = a;
    c -= I(1, 1);
    unions d = a;
    d ^= I(3, 7);
    return a == (I(0, 3) | I(7, 9)) && b == (I(2, 3) | I(7, 8)) && c == (I(0, 0) | I(2, 3) | I(7, 9)) && d == (I(0, 2) | I(4, 6) | I(8, 9));
}
static_assert(compound_assignments());

// Unions of rectangles have no normal form: their equality is that of sets, whatever their pieces.
using R = decltype(sets::product(I(), I()));
constexpr bool of_rectangles() {
    auto const r = sets::product(I(0, 2), I(0, 3));
    auto const s = sets::product(I(2, 4), I(1, 5));
    auto const both = r | s;
    std::size_t points = 0;
    for (int x = -1; x <= 5; ++x) {
        for (int y = -1; y <= 6; ++y) {
            bool const in_r = r.contains(x, y), in_s = s.contains(x, y);
            if (both.contains(x, y) != (in_r || in_s) || (r ^ s).contains(x, y) != (in_r != in_s) || (r - s).contains(x, y) != (in_r && !in_s)) {
                return false;
            }
            points += both.contains(x, y) ? 1 : 0;
        }
    }
    // The same square cut in two ways: by a vertical line, and by a horizontal one.
    auto const by_columns = sets::product(I(0, 1), I(0, 3)) | sets::product(I(2, 3), I(0, 3));
    auto const by_rows = sets::product(I(0, 3), I(0, 1)) | sets::product(I(0, 3), I(2, 3));
    return points == 12 + 15 - 3 && (r & s) == sets::product(I(2, 2), I(1, 3)) && (both - r) == (s - r) && (r | s) == (s | r) &&
           ((r | s) - s) == (r - s) && (r ^ s) == ((r | s) - (r & s)) && by_columns == by_rows && pieces(by_columns) == 2 &&
           by_columns == sets::finite_union<R>(sets::product(I(0, 3), I(0, 3))) &&
           complement(r).contains(3, 0) && !complement(r).contains(1, 1) && (complement(r) | r) == sets::finite_union<R>(R::entire());
}
static_assert(of_rectangles());

} // namespace

int main() {
    // Membership against the definitions, on unions of up to four intervals of integers drawn by index.
    for (std::uint64_t u = 0; u < 3000; ++u) {
        auto const draw = [u](std::uint64_t k) {
            std::uint64_t const v = lever::mix(u, k);
            return I(int(v % 21) - 10, int(v / 21 % 21) - 10);
        };
        unions const a = draw(1) | draw(2), b = draw(3) | draw(4);
        unions const both = a | b, meet = a & b, rest = a - b, either = a ^ b, outside = complement(a);
        for (int x = -12; x <= 12; ++x) {
            bool const in_a = a.contains(x), in_b = b.contains(x);
            LEVER_TEST_CHECK(both.contains(x) == (in_a || in_b) && meet.contains(x) == (in_a && in_b));
            LEVER_TEST_CHECK(rest.contains(x) == (in_a && !in_b) && either.contains(x) == (in_a != in_b) && outside.contains(x) == !in_a);
        }
        LEVER_TEST_CHECK(a.subset_of(both) && meet.subset_of(a) && (both == (b | a)) && (either == ((a | b) - (a & b))));
        // The normal form: the pieces in increasing order, no two of which touch.
        bool normal = true;
        for (std::size_t i = 1; i < pieces(both); ++i) {
            I const& low = both.begin()[i - 1];
            I const& high = both.begin()[i];
            normal = normal && low.upper() + 1 < high.lower();
        }
        LEVER_TEST_CHECK(normal);
    }
    return LEVER_TEST_RESULT();
}
