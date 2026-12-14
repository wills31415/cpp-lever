// ℚ³ with lever::rational, the first concrete field of the library: the operations of Kⁿ, exact,
// and the conformance suite of the vector space opt-in.
#include <lever/linear_algebra>
#include <lever/rational>

#include <lever/notions/algebra/conformance.hpp>

#include "../support/check.hpp"

#include <cstdint>

namespace {

using lever::rational;
using q3 = lever::vector<rational, 3>;

// Rationals n/d with |n| < 50 and 0 < d < 13, and vectors of them: small, with common factors.
rational sample_component(std::uint64_t u) {
    return rational(static_cast<int>(u % 99) - 49, static_cast<int>(u / 99 % 12) + 1);
}

q3 sample_q3(std::uint64_t u) {
    return {sample_component(u), sample_component(lever::mix(u, 1)), sample_component(lever::mix(u, 2))};
}

// Every operation is constexpr: the computation below runs at compile time.
constexpr bool combination_holds() {
    q3 const u{1, rational(1, 2), rational(-2, 3)};
    q3 const v{3, 4, 5};
    q3 const w = 2 * u - v / 3 + rational(1, 2) * -u; // (3/2)u − v/3
    return w == q3{rational(1, 2), rational(-7, 12), rational(-8, 3)} && dot(u, v) == rational(5, 3);
}

} // namespace

static_assert(lever::vector_space<q3, rational> && std::regular<q3>);
static_assert(combination_holds());

int main() {
    q3 const zero;
    q3 const u{rational(1, 3), rational(-1, 2), 2};
    q3 const v{lever::integer(1) / 6, 0, rational(-7, 4)};
    LEVER_TEST_CHECK(zero[0] == 0 && zero[2] == 0 && u[1] == rational(-1, 2));

    // Exact, component by component: no rounding, at any size.
    LEVER_TEST_CHECK(u + v == q3{rational(1, 2), rational(-1, 2), rational(1, 4)});
    LEVER_TEST_CHECK(u - u == zero && (u / 3) * 3 == u && rational(2, 7) * u == u * rational(2, 7));
    LEVER_TEST_CHECK(dot(u, v) == rational(1, 18) - rational(7, 2));
    q3 const big = pow(rational(10), 40) * u;
    LEVER_TEST_CHECK(big / pow(rational(10), 40) == u && big[2] == 2 * pow(rational(10), 40));

    // The opt-in is covered by its conformance suite (design/decisions.md S2).
    auto const report = lever::conformance::check_vector_space<q3, rational>(sample_q3, sample_component);
    LEVER_TEST_CHECK(report.passed && report.cases == 256);
    return LEVER_TEST_RESULT();
}
