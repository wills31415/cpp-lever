// Kⁿ and the matrices over fields of a user (tests/support/foreign.hpp): 𝔽₇, which has no order,
// and an ordered field of exact fractions, neither known to the library. The structures, the
// conformance suites, and the exact elimination (determinant, rank, inverse, kernel, solve).
#include <lever/linear_algebra>

#include "../support/check.hpp"
#include "../support/conformance.hpp"
#include "../support/foreign.hpp"

#include <cstddef>
#include <cstdint>

namespace {

using foreign::fraction;
using foreign::gf7;
using lever::matrix;
using lever::vector;

static_assert(lever::vector_space<vector<gf7, 3>, gf7> && lever::vector_space<vector<fraction, 2>, fraction>);
static_assert(lever::algebra_over<matrix<gf7, 3, 3>, gf7> && lever::algebra_over<matrix<fraction, 2, 2>, fraction>);
static_assert(lever::vector_space<matrix<gf7, 2, 3>, gf7> && !lever::ring<matrix<gf7, 2, 3>>);

template <class K, std::size_t n, class Draw>
vector<K, n> vector_of(Draw draw, std::uint64_t u) {
    vector<K, n> v;
    for (std::size_t i = 0; i < n; ++i) {
        v[i] = draw(lever::mix(u, i));
    }
    return v;
}

template <class K, std::size_t m, std::size_t n, class Draw>
matrix<K, m, n> matrix_of(Draw draw, std::uint64_t u) {
    matrix<K, m, n> a;
    for (std::size_t i = 0; i < m; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            a[i, j] = draw(lever::mix(u, i * n + j));
        }
    }
    return a;
}

} // namespace

int main() {
    namespace conformance = lever::conformance;
    using lever::test::failure;

    // The structures, on samples.
    LEVER_TEST_CHECK(failure(conformance::check_vector_space<vector<gf7, 3>, gf7>(
        [](std::uint64_t u) { return vector_of<gf7, 3>(foreign::draw_gf7, u); }, foreign::draw_gf7)).empty());
    LEVER_TEST_CHECK(failure(conformance::check_algebra_over<matrix<gf7, 3, 3>, gf7>(
        [](std::uint64_t u) { return matrix_of<gf7, 3, 3>(foreign::draw_gf7, u); }, foreign::draw_gf7)).empty());
    LEVER_TEST_CHECK(failure(conformance::check_algebra_over<matrix<fraction, 2, 2>, fraction>(
        [](std::uint64_t u) { return matrix_of<fraction, 2, 2>(foreign::draw_fraction, u); }, foreign::draw_fraction,
        {.cases = 64})).empty());

    // Vectors over 𝔽₇.
    vector<gf7, 3> const u{1, 2, 3}, v{4, 5, 6};
    LEVER_TEST_CHECK(u + v == vector<gf7, 3>{5, 0, 2} && gf7(2) * u == vector<gf7, 3>{2, 4, 6});
    LEVER_TEST_CHECK(dot(u, v) == gf7(4));                       // 4 + 10 + 18 = 32 = 4 mod 7
    LEVER_TEST_CHECK(dot(vector<gf7, 2>{1, 0}, vector<gf7, 2>{0, 1}) == gf7(0));

    // Exact elimination over 𝔽₇: det = 2·(12 − 1) − 1·(4 − 0) = 18 = 4 mod 7.
    matrix<gf7, 3, 3> const a{{2, 1, 0}, {1, 3, 1}, {0, 1, 4}};
    auto const identity = matrix<gf7, 3, 3>::identity();
    LEVER_TEST_CHECK(det(a) == gf7(4) && rank(a) == 3);
    LEVER_TEST_CHECK(a * inverse(a) == identity && inverse(a) * a == identity);
    auto const x = solve(a, vector<gf7, 3>{1, 2, 3});
    LEVER_TEST_CHECK(x.has_value() && a * *x == vector<gf7, 3>{1, 2, 3});
    // A singular matrix: its third row is the sum of the others; the kernel is a line.
    matrix<gf7, 3, 3> const singular{{1, 2, 3}, {4, 5, 6}, {5, 0, 2}};
    LEVER_TEST_CHECK(det(singular) == gf7(0) && rank(singular) == 2);
    auto const basis = kernel(singular);
    LEVER_TEST_CHECK(basis.columns() == 1 && singular * basis == matrix<gf7>(3, 1));
    LEVER_TEST_CHECK(transpose(transpose(a)) == a && rank(image(singular)) == 2);

    // The same over the ordered field: a x = b solved exactly, sizes known at run time too.
    matrix<fraction, 2, 2> const b{{2, 1}, {1, 3}};
    LEVER_TEST_CHECK(det(b) == fraction(5) && inverse(b) == matrix<fraction, 2, 2>{{fraction(3, 5), fraction(-1, 5)},
                                                                                     {fraction(-1, 5), fraction(2, 5)}});
    auto const y = solve(b, vector<fraction, 2>{1, 1});
    LEVER_TEST_CHECK(y.has_value() && *y == vector<fraction, 2>{fraction(2, 5), fraction(1, 5)});
    matrix<fraction> dynamic(2, 3);
    dynamic[0, 0] = 1;
    dynamic[1, 1] = fraction(1, 2);
    LEVER_TEST_CHECK(rank(dynamic) == 2 && kernel(dynamic).columns() == 1 && rref(dynamic)[1, 1] == fraction(1));
    return LEVER_TEST_RESULT();
}
