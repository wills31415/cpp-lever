// The square matrices over a field form an algebra over it (ring, vector space, k(ab) = (ka)b =
// a(kb)), the rectangular ones a vector space: the conformance suites on ℚ²ˣ², ℚ³ˣ³, 𝔽₇³ˣ³ and ℚ²ˣ³.
// Run-time extents: conversions, shape_mismatch, identities; what is refused at compile time.
#include <lever/notions/algebra/conformance.hpp>
#include <lever/linear_algebra>
#include <lever/modular>
#include <lever/rational>

#include "../support/check.hpp"
#include "../support/conformance.hpp"

#include <cstdint>
#include <cstdio>

namespace {

using lever::matrix;
using lever::rational;

static_assert(lever::algebra_over<matrix<rational, 3, 3>, rational>);
static_assert(lever::vector_space<matrix<rational, 2, 3>, rational> && !lever::ring<matrix<rational, 2, 3>>);
static_assert(!lever::commutative_ring<matrix<rational, 2, 2>>);  // ab ≠ ba
static_assert(!lever::ring<matrix<rational>> && !lever::vector_space<matrix<rational>, rational>);
template <class A, class B>
concept multipliable = requires(A a, B b) { a * b; };
static_assert(multipliable<matrix<rational, 2, 3>, matrix<rational, 3, 4>>);
static_assert(!multipliable<matrix<rational, 2, 3>, matrix<rational, 2, 3>>); // inner extents 3 and 2
static_assert(multipliable<matrix<rational, 2, 3>, matrix<rational>>);        // checked at run time
template <class A>
concept invertible = requires(A a) { inverse(a); };
static_assert(!invertible<matrix<rational, 2, 3>>);
static_assert(!std::is_convertible_v<rational, matrix<rational, 2, 2>>); // a scalar is no matrix

template <std::size_t m, std::size_t n>
matrix<rational, m, n> rationals(std::uint64_t u) {
    matrix<rational, m, n> a;
    for (std::size_t i = 0; i < m; ++i) {
        for (std::size_t j = 0; j < n; ++j) {
            u = lever::mix(u, i * n + j + 1);
            a[i, j] = rational(static_cast<std::int64_t>(u % 13) - 6, static_cast<std::int64_t>(1 + (u >> 62)));
        }
    }
    return a;
}

matrix<lever::modular<7>, 3, 3> residues(std::uint64_t u) {
    matrix<lever::modular<7>, 3, 3> a;
    for (std::size_t i = 0; i < 9; ++i) {
        u = lever::mix(u, i + 1);
        a[i / 3, i % 3] = lever::modular<7>(u);
    }
    return a;
}

rational scalar(std::uint64_t u) { return rational(static_cast<std::int64_t>(u % 11) - 5, 1 + static_cast<std::int64_t>(u >> 61)); }
lever::modular<7> residue(std::uint64_t u) { return lever::modular<7>(u); }

void expect(lever::conformance::report const& report) {
    if (!report) {
        std::fprintf(stderr, "%s\n", lever::test::failure(report).c_str());
    }
    LEVER_TEST_CHECK(report.passed && report.cases == 64);
}

} // namespace

int main() {
    using namespace lever::conformance;
    expect(check_algebra_over<matrix<rational, 2, 2>, rational>(rationals<2, 2>, scalar, {.cases = 64}));
    expect(check_algebra_over<matrix<rational, 3, 3>, rational>(rationals<3, 3>, scalar, {.cases = 64}));
    expect(check_algebra_over<matrix<lever::modular<7>, 3, 3>, lever::modular<7>>(residues, residue, {.cases = 64}));
    expect(check_vector_space<matrix<rational, 2, 3>, rational>(rationals<2, 3>, scalar, {.cases = 64}));

    // Not commutative: two matrices that do not commute.
    matrix<rational, 2, 2> const a{{0, 1}, {0, 0}}, b{{0, 0}, {1, 0}};
    LEVER_TEST_CHECK(a * b != b * a);

    // Run-time extents: a static matrix converts implicitly, back explicitly (checked).
    matrix<rational> const d = a;
    LEVER_TEST_CHECK(d.rows() == 2 && d.columns() == 2 && d == matrix<rational>(a));
    LEVER_TEST_CHECK(matrix<rational, 2, 2>(d) == a);
    bool thrown = false;
    try {
        static_cast<void>(matrix<rational, 3, 3>(d));
    } catch (lever::shape_mismatch const&) {
        thrown = true;
    }
    LEVER_TEST_CHECK(thrown);
    thrown = false;
    try {
        static_cast<void>(matrix<rational>(2, 3) * matrix<rational>(2, 3));
    } catch (lever::shape_mismatch const&) {
        thrown = true;
    }
    LEVER_TEST_CHECK(thrown);
    thrown = false;
    try {
        static_cast<void>(matrix<rational>(2, 3) + matrix<rational>(3, 2));
    } catch (lever::shape_mismatch const&) {
        thrown = true;
    }
    LEVER_TEST_CHECK(thrown);
    LEVER_TEST_CHECK(matrix<rational>::identity(3) == matrix<rational>(matrix<rational, 3, 3>::identity()));
    // Mixed extents: a 2 × 3 static matrix times a run-time 3 × 4 one is 2 × dynamic.
    auto const p = rationals<2, 3>(1) * matrix<rational>(3, 4);
    static_assert(decltype(p)::static_rows == 2 && decltype(p)::static_columns == lever::dynamic_extent);
    LEVER_TEST_CHECK(p.columns() == 4);
    // The vector form: a v, solve(a, b), transpose.
    lever::vector<rational, 2> const v{1, 2};
    LEVER_TEST_CHECK(a * v == lever::vector<rational, 2>{2, 0} && transpose(a) == b);
    LEVER_TEST_CHECK(!solve(a, lever::vector<rational, 2>{0, 1}).has_value());
    LEVER_TEST_CHECK(solve(a, lever::vector<rational, 2>{3, 0}) == lever::vector<rational, 2>{0, 3});
    return LEVER_TEST_RESULT();
}
