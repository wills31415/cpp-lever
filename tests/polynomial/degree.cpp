// lever::polynomial_degree, ℕ ∪ {−∞} (design/decisions.md S44): the degree of the zero polynomial is
// −∞; the order with degrees and with integers of every type; −∞ absorbs in sums; differences; the
// Euclidean division that stops by itself; deg(pq) = deg p + deg q over integral domains, 0 included.
#include <lever/integer.hpp>
#include <lever/modular.hpp>
#include <lever/polynomial.hpp>
#include <lever/rational.hpp>

#include "../support/check.hpp"

#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>

namespace {

using lever::polynomial_degree;
using lever::rational;
using P = lever::polynomial<rational>;
constexpr polynomial_degree minus_infinity = -lever::sets::infinity;

// The order: −∞ below every natural number and every integer, signed or not.
static_assert(minus_infinity == minus_infinity && minus_infinity == -lever::sets::infinity);
static_assert(minus_infinity < polynomial_degree(0) && polynomial_degree(0) < polynomial_degree(3));
static_assert(minus_infinity < 0 && minus_infinity < -1 && minus_infinity < std::int64_t{-9'000'000'000'000'000'000});
static_assert(minus_infinity < std::size_t{0} && !(minus_infinity == 0));
static_assert(polynomial_degree(2) == 2 && polynomial_degree(2) == 2u && polynomial_degree(2) > -1 && 3 > polynomial_degree(2));
static_assert(polynomial_degree(2) < std::uint64_t{18'446'744'073'709'551'615u});
static_assert(std::same_as<decltype(minus_infinity <=> polynomial_degree(0)), std::strong_ordering>);

// Sums: −∞ absorbs; differences, −∞ − n = −∞.
static_assert(minus_infinity + polynomial_degree(4) == minus_infinity && polynomial_degree(4) + minus_infinity == minus_infinity);
static_assert(polynomial_degree(2) + polynomial_degree(3) == 5 && polynomial_degree(2) + 1 == 3);
static_assert(polynomial_degree(5) - polynomial_degree(3) == 2 && polynomial_degree(5) - 5 == 0);
static_assert(minus_infinity - polynomial_degree(3) == minus_infinity);
static_assert(polynomial_degree(7).value() == 7 && polynomial_degree(7).is_finite() && !minus_infinity.is_finite());

// An integer is not a degree until said so; bool is not an integer here.
static_assert(!std::convertible_to<int, polynomial_degree> && std::constructible_from<polynomial_degree, int>);
static_assert(!std::constructible_from<polynomial_degree, bool> && !std::constructible_from<polynomial_degree, double>);

// The degree of polynomials, at compile time.
constexpr bool degrees() {
    P const zero, one{1}, p{1, 0, -2};
    auto const X = P::monomial(1);
    int loops = 0;
    for (std::size_t k = 0; k <= degree(zero); ++k) ++loops; // no loop: k ≤ −∞ is false
    for (std::size_t k = 0; k <= degree(p); ++k) ++loops;    // three
    return degree(zero) == -lever::sets::infinity && degree(one) == 0 && degree(p) == 2 && degree(X) == 1 &&
           p[degree(p).value()] == -2 && loops == 3 && degree(zero * p) == degree(zero) + degree(p);
}
static_assert(degrees());

} // namespace

int main() {
    // deg(pq) = deg p + deg q over an integral domain (ℚ, 𝔽₇), the zero polynomial included.
    P const samples[] = {P{}, P{3}, P{1, 1}, P{0, 0, 5}, P{1, 2, 3, 4}};
    for (P const& a : samples) {
        for (P const& b : samples) {
            LEVER_TEST_CHECK(degree(a * b) == degree(a) + degree(b));
            LEVER_TEST_CHECK(degree(a + b) <= (degree(a) > degree(b) ? degree(a) : degree(b)));
        }
    }
    using F = lever::modular<7>;
    lever::polynomial<F> const f{1, 3}, g{2, 0, 6};
    LEVER_TEST_CHECK(degree(f * g) == 3 && degree(lever::polynomial<F>{} * g) == -lever::sets::infinity);
    // Over ℤ/12ℤ, which has zero divisors, only deg(pq) ≤ deg p + deg q: 2X · 6X = 0.
    using Z12 = lever::modular<12>;
    lever::polynomial<Z12> const two_x{0, 2}, six_x{0, 6};
    LEVER_TEST_CHECK(degree(two_x * six_x) == -lever::sets::infinity && degree(two_x) + degree(six_x) == 2);

    // The Euclidean division stops when the remainder vanishes: deg r < deg b, −∞ included.
    auto const [q, r] = divide(P{-1, 0, 1}, P{-1, 1}); // X² − 1 = (X + 1)(X − 1)
    LEVER_TEST_CHECK(q == P{1, 1} && r.is_zero() && degree(r) < degree(P{-1, 1}));
    return LEVER_TEST_RESULT();
}
