// A whole-array expression indexed (design/decisions.md S22): (a + b)[i, j] in the index notation,
// against the hand-written loop; sections, the diagonal, sums, masks; static and dynamic lengths;
// aliasing with the target; named expressions refused; constant evaluation.
#include <lever/mdarray.hpp>

#include "../support/check.hpp"

#include <cstddef>
#include <type_traits>
#include <utility>

namespace {

using matrix = lever::mdarray<double, lever::dims<2>>;
using vector = lever::mdarray<double, lever::dims<1>>;
using small = lever::mdarray<double, lever::extents<std::size_t, 2, 3>>;

constexpr bool constant() {
    auto [i, j] = lever::axis<2>();
    small const a{{1, 2, 3}, {4, 5, 6}};
    lever::mdarray<double, lever::extents<std::size_t, 3, 2>> t;
    t[j, i] = (a * 2)[i, j];
    lever::mdarray<double, lever::extents<std::size_t, 2, 2>> const square{{1, 2}, {3, 4}};
    double const trace = (square + 1)[i, i];
    return t[2, 1] == 12 && t[0, 1] == 8 && trace == 2 + 5;
}
static_assert(constant());

// Dyadic values with few bits: every sum and product below is exact.
matrix make(std::size_t rows, std::size_t columns, int k) {
    matrix a(rows, columns);
    for (std::size_t x = 0; x < rows; ++x)
        for (std::size_t y = 0; y < columns; ++y)
            a[x, y] = static_cast<double>(static_cast<int>((7 * x + 13 * y + 5 * static_cast<std::size_t>(k)) % 23) - 11) / 4;
    return a;
}

// The rules through the traits: rank, the two worlds, named expressions, static lengths.
template <class M, class V>
constexpr bool rules(M& mat, V& vec) {
    auto [i, j] = lever::axis<2>();
    static_assert(requires { vec[i] = (vec + vec)[i]; } && requires { vec[i] = (mat * 2)[i, j] * vec[j]; });
    static_assert(requires { vec[i] = (mat + mat)[i, 0]; } && requires { vec[i] = (mat + mat)[i, i]; });
    static_assert(!requires { vec[i] = (vec + vec)[i, j]; } && !requires { vec[i] = (mat + mat)[i]; });
    static_assert(!requires { vec[i] = (vec + vec) * vec[i]; }, "index it: (vec + vec)[i]");
    static_assert(requires(decltype(vec + vec)& named) { vec[i] = named[i]; }, "a named expression, borrowed (S26)");
    static_assert(!requires { (vec + vec)[i] = vec[i]; }, "an expression is not a target");
    return true;
}

template <class S>
constexpr bool static_extents_rule(S& a) {
    auto [i, j] = lever::axis<2>();
    static_assert(!requires { a[i, j] = (a + a)[j, i]; }, "2 x 3 against 3 x 2: refused at compile time");
    static_assert(requires { a[i, j] = (a + a)[i, j]; });
    return true;
}

} // namespace

int main() {
    LEVER_TEST_CHECK(constant());
    matrix m(4, 4);
    vector v(4);
    small s;
    LEVER_TEST_CHECK(rules(m, v) && static_extents_rule(s));

    auto [i, j, k] = lever::axis<3>();
    std::size_t const rows = 5, columns = 7;
    matrix const a = make(rows, columns, 1), b = make(rows, columns, 2), c = make(columns, rows, 3);
    // A product of two expressions, a section, a mask.
    matrix product(rows, rows);
    product[i, k] = (a + b)[i, j] * (c * 2)[j, k];
    vector section(columns);
    section[j] = (a - b)[2, j];
    lever::mdarray<std::ptrdiff_t, lever::dims<1>> positive(rows);
    positive[i] = lever::count[j]((a + b > 0)[i, j]);
    double const squared_distance = (a - b)[i, j] * (a - b)[i, j];
    double distance_expected = 0;
    for (std::size_t x = 0; x < rows; ++x) {
        std::ptrdiff_t count_expected = 0;
        for (std::size_t z = 0; z < rows; ++z) {
            double acc = 0;
            for (std::size_t y = 0; y < columns; ++y) acc += (a[x, y] + b[x, y]) * (c[y, z] * 2);
            LEVER_TEST_CHECK(product[x, z] == acc);
        }
        for (std::size_t y = 0; y < columns; ++y) {
            count_expected += a[x, y] + b[x, y] > 0 ? 1 : 0;
            distance_expected += (a[x, y] - b[x, y]) * (a[x, y] - b[x, y]);
        }
        LEVER_TEST_CHECK(positive[x] == count_expected);
    }
    for (std::size_t y = 0; y < columns; ++y) LEVER_TEST_CHECK(section[y] == a[2, y] - b[2, y]);
    LEVER_TEST_CHECK(squared_distance == distance_expected);

    // Aliasing: the target read through an expression at other positions goes through a temporary.
    matrix x{{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
    x[i, j] = (x + 0.0)[j, i];
    LEVER_TEST_CHECK(x == matrix{{1, 4, 7}, {2, 5, 8}, {3, 6, 9}});
    x[i, j] = (x * 2)[i, j] + x[j, i];
    LEVER_TEST_CHECK(x == matrix{{3, 10, 17}, {8, 15, 22}, {13, 20, 27}});

    // Dynamic lengths labelled by one axis that differ: the result does not exist.
    vector const longer(5);
    bool thrown = false;
    try {
        v[i] = (longer * 2)[i];
    } catch (lever::shape_mismatch const&) {
        thrown = true;
    }
    LEVER_TEST_CHECK(thrown);
    return LEVER_TEST_RESULT();
}
