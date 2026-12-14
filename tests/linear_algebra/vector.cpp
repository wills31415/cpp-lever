// Kⁿ over a field K: construction, access, the operations of a vector space, dot, the conformance
// suite of the opt-in, and the refusals at compile time.
#include <lever/linear_algebra>

#include <lever/notions/algebra/conformance.hpp>

#include "../support/check.hpp"
#include "../support/modular.hpp"

#include <concepts>
#include <cstdint>

namespace {

using gf7 = lever::test::modular<7>;
using v3 = lever::vector<gf7, 3>;

v3 sample_vector(std::uint64_t u) {
    return {static_cast<int>(u % 7), static_cast<int>(u / 7 % 7), static_cast<int>(u / 49 % 7)};
}

// vector<K, n> exists only for a field K.
template <class K>
concept vector_over = requires { typename lever::vector<K, 3>; };

// Every operation is constexpr: the computation below runs at compile time.
constexpr v3 combination() {
    v3 u{1, 2, 3};
    u[0] = gf7(4);
    return gf7(2) * u - v3{1, 1, 1} * gf7(3) + -(u / gf7(2));
}

} // namespace

static_assert(lever::vector_space<v3, gf7> && std::regular<v3>);
static_assert(!lever::vector_space<v3, lever::test::modular<5>>);
static_assert(v3::size() == 3 && lever::vector<gf7, 1>::size() == 1);
// int and double have the operators of a field, not its laws: no vector over them.
static_assert(vector_over<gf7> && !vector_over<int> && !vector_over<double>);
// Exactly n components; a scalar is never silently a vector of dimension 1.
static_assert(!std::constructible_from<v3, gf7, gf7> && !std::constructible_from<v3, gf7, gf7, gf7, gf7>);
static_assert(std::constructible_from<v3, int, gf7, int>);
static_assert(std::constructible_from<lever::vector<gf7, 1>, gf7> && !std::convertible_to<gf7, lever::vector<gf7, 1>>);
// (2·(4, 2, 3) − (3, 3, 3) − (4, 2, 3)/2) mod 7 = (8 − 3 − 2, 4 − 3 − 1, 6 − 3 − 5) = (3, 0, 5).
static_assert(combination() == v3{3, 0, 5});
static_assert(dot(v3{1, 2, 3}, v3{4, 5, 6}) == gf7(32));
// K⁰, the zero space, is a vector space too.
static_assert(lever::vector<gf7, 0>() + lever::vector<gf7, 0>() == lever::vector<gf7, 0>{});

int main() {
    // Construction: the zero vector, then n components.
    v3 const zero;
    for (std::size_t i = 0; i < v3::size(); ++i) LEVER_TEST_CHECK(zero[i] == gf7(0));
    v3 u{1, 2, 3};
    v3 const v{gf7(4), gf7(5), gf7(6)};
    LEVER_TEST_CHECK(u[0] == gf7(1) && u[1] == gf7(2) && u[2] == gf7(3));

    // Access writes through the reference; the vector is regular.
    v3 w = u;
    w[2] = gf7(10);
    LEVER_TEST_CHECK(w[2] == gf7(3) && w == u && w != v);
    w = v;
    LEVER_TEST_CHECK(w == v);

    // Operations, component by component, in Z/7Z.
    LEVER_TEST_CHECK(u + v == v3{5, 0, 2});
    LEVER_TEST_CHECK(u - v == v3{4, 4, 4});
    LEVER_TEST_CHECK(-u == v3{6, 5, 4});
    LEVER_TEST_CHECK(gf7(3) * u == v3{3, 6, 2});
    LEVER_TEST_CHECK(u * gf7(3) == gf7(3) * u);
    LEVER_TEST_CHECK(3 * u == gf7(3) * u); // an integer converts to the scalar, as in K
    LEVER_TEST_CHECK(u / gf7(2) == v3{4, 1, 5});
    LEVER_TEST_CHECK(u / gf7(2) * gf7(2) == u);
    LEVER_TEST_CHECK(u + zero == u && u - u == zero);
    u = u + u; // the result never aliases an operand
    LEVER_TEST_CHECK(u == v3{2, 4, 6});

    // dot: Σ uᵢvᵢ, symmetric and bilinear; over Z/7Z, (1, 2, 3) is orthogonal to itself (1 + 4 + 9 = 14).
    LEVER_TEST_CHECK(dot(v3{1, 2, 3}, v3{1, 2, 3}) == gf7(0));
    LEVER_TEST_CHECK(dot(u, v) == dot(v, u) && dot(u, v) == gf7(2 * 4 + 4 * 5 + 6 * 6));
    LEVER_TEST_CHECK(dot(gf7(5) * u + v, w) == gf7(5) * dot(u, w) + dot(v, w));
    LEVER_TEST_CHECK(lever::dot(zero, v) == gf7(0));

    // The opt-in is covered by its conformance suite (design/decisions.md S2).
    auto const report = lever::conformance::check_vector_space<v3, gf7>(sample_vector, lever::test::sample_modular<7>);
    LEVER_TEST_CHECK(report.passed && report.cases == 256);
    return LEVER_TEST_RESULT();
}
