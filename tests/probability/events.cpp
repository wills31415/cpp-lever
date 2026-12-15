// The operations of arrays on random variables (design/decisions.md S48): the elementary functions,
// comparisons giving events, the operations of events, where and cast — each evaluated at an outcome
// as the same operation on the values, bit for bit; the Monte Carlo estimates, the same bits in any order;
// lever::equal and lever::not_equal, the events {X = Y} and {X ≠ Y}; what is refused at compile time.
#include <lever/probability>
#include <lever/special_functions> // the special functions on families: refused on variables

#include "../support/check.hpp"

#include <bit>
#include <cstdint>
#include <type_traits>

namespace {

double distance(double a, double b) { return a > b ? a - b : b - a; }

namespace proba = lever::probability;
namespace laws = lever::probability::laws;
using lever::generators::philox4x64;

template <class X>
concept has_exp = requires(X const& x) { lever::exp(x); };
template <class A, class B>
concept has_and = requires(A const& a, B const& b) { a && b; };
template <class X>
concept has_less = requires(X const& x) { x < x; };
template <class X>
concept has_erf = requires(X const& x) { lever::erf(x, lever::approximate); };
template <class X>
concept equals_a_constant = requires(X const& x) { x == 3; }; // {X = 3} is lever::equal(X, 3)

constexpr bool constant_evaluation() {
    proba::space omega;
    proba::variable const B(omega, laws::binomial({.trials = 12, .p = 0.25}));
    philox4x64 g(7);
    proba::outcome const w(omega, g);
    auto const b = B(w, lever::approximate);
    auto const A = (B >= 3) && !(B > 6);
    return A(w, lever::approximate) == (b >= 3 && b <= 6) && (B < B)(w, lever::approximate) == false &&
           lever::cast<double>(B)(w, lever::approximate) == static_cast<double>(b) &&
           lever::equal(B, b)(w, lever::approximate) && !lever::not_equal(B, b)(w, lever::approximate) &&
           lever::equal(3, B)(w, lever::approximate) == (b == 3);
}
static_assert(constant_evaluation());

} // namespace

int main() {
    proba::space omega;
    proba::variable const X(omega, laws::normal({.mean = 0, .stddev = 1}));
    proba::variable const U(omega, laws::uniform({.lower = 0.5, .upper = 2.0}));
    proba::variable const N(omega, laws::poisson({.mean = 3.0}));
    philox4x64 g(2026);

    // At each outcome, the expression is the same operation on the values, bit for bit.
    auto const Z = lever::exp(X) / (1.0 + lever::exp(X));
    auto const L = lever::log1p(U) + lever::atan2(X, U) - lever::pow(U, 2.5) * lever::sin(X);
    auto const A = X > 0.0;
    auto const Y = lever::where(A, X, 0.0);
    auto const W = lever::where(X < U, 1.0, U);
    for (std::uint64_t i = 0; i < 1000; ++i) {
        proba::outcome const w(omega, g);
        double const x = X(w), u = U(w, lever::approximate); // the uniform law over double: approximate draws
        LEVER_TEST_CHECK(std::bit_cast<std::uint64_t>(Z(w)) == std::bit_cast<std::uint64_t>(lever::exp(x) / (1.0 + lever::exp(x))));
        double const l = lever::log1p(u) + lever::atan2(x, u) - lever::floating_point_arithmetic::detail::unfused_mul(lever::pow(u, 2.5), lever::sin(x));
        LEVER_TEST_CHECK(std::bit_cast<std::uint64_t>(L(w, lever::approximate)) == std::bit_cast<std::uint64_t>(l));
        LEVER_TEST_CHECK(A(w) == (x > 0.0) && Y(w) == (x > 0.0 ? x : 0.0) && W(w, lever::approximate) == (x < u ? 1.0 : u));
        LEVER_TEST_CHECK(((X > 0.0) || !(X > 0.0))(w) && !((X > 0.0) && (X <= 0.0))(w)); // Ω and ∅
        auto const n = N(w, lever::approximate);
        LEVER_TEST_CHECK(lever::cast<double>(N)(w, lever::approximate) == static_cast<double>(n));
        LEVER_TEST_CHECK(lever::equal(N, 3)(w, lever::approximate) == (n == 3) &&
                         lever::not_equal(N, 3)(w, lever::approximate) == (n != 3));
        LEVER_TEST_CHECK(lever::equal(N, N)(w, lever::approximate) && !lever::not_equal(X, X)(w)); // Ω, ∅
        LEVER_TEST_CHECK(lever::equal(X, U)(w, lever::approximate) == (x == u));
    }

    // The Monte Carlo estimates: P(X > 0) ≈ 1/2, E[max(X, 0)] ≈ 1/√(2π), E[N] ≈ 3, with n = 10⁵ (within
    // 5 standard errors: the bits are fixed by the seed, so this is a deterministic check).
    std::uint64_t const n = 100000;
    LEVER_TEST_CHECK(distance(proba::probability(A, g, n, lever::approximate), 0.5) < 5 * 0.5 / 316.0);
    LEVER_TEST_CHECK(distance(proba::expectation(Y, g, n, lever::approximate), 0.3989422804014327) < 5 * 0.6 / 316.0);
    LEVER_TEST_CHECK(distance(proba::expectation(N, g, n, lever::approximate), 3.0) < 5 * 1.74 / 316.0);
    // P(N = 3) = e⁻³ 3³/3! ≈ 0.22404 (standard deviation of the indicator √(p(1 − p)) ≈ 0.417).
    LEVER_TEST_CHECK(distance(proba::probability(lever::equal(N, 3), g, n, lever::approximate), 0.22404180765538775) < 5 * 0.417 / 316.0);
    // The same bits whatever the order: the estimate over the first n outcomes is a function of (g, n).
    LEVER_TEST_CHECK(proba::expectation(Z, g, 1000, lever::approximate) == proba::expectation(Z, philox4x64(2026), 1000, lever::approximate));

    // Refused at compile time: functions on variables of integers, events of different spaces' types,
    // the order of events, == against a constant (== is the equality of two variables, a bool).
    static_assert(has_exp<decltype(X)> && !has_exp<decltype(N)>);
    static_assert(!has_erf<decltype(X)>); // an approximate functor: its tag could not reach the evaluation (S53)
    static_assert(has_and<decltype(A), decltype(X < U)> && !has_and<decltype(A), decltype(X)>);
    static_assert(has_less<decltype(X)> && std::same_as<typename decltype(A)::value_type, bool>);
    static_assert(!equals_a_constant<decltype(N)> && std::same_as<decltype(N == N), bool>);
    return LEVER_TEST_RESULT();
}
