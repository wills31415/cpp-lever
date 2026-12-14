// K[X] over rings of a user (tests/support/foreign.hpp): 𝔽₇ (a field with no order), an ordered
// field of exact fractions, and ℤ/6ℤ, a commutative ring that is no integral domain. None is known
// to the library: the polynomials need the ring, and the division needs the field.
#include <lever/polynomial>

#include "../support/check.hpp"
#include "../support/conformance.hpp"
#include "../support/foreign.hpp"

#include <cstddef>
#include <cstdint>

namespace {

using foreign::fraction;
using foreign::gf7;
using foreign::z6;
using lever::polynomial;

static_assert(lever::commutative_ring<polynomial<gf7>> && lever::commutative_ring<polynomial<z6>>);
static_assert(lever::commutative_ring<polynomial<polynomial<fraction>>>);          // K[X][Y]
static_assert(!lever::field<polynomial<gf7>>);                                      // X has no inverse
template <class P>
concept divisible = requires(P a, P b) { divide(a, b); };
static_assert(divisible<polynomial<gf7>> && divisible<polynomial<fraction>>);
static_assert(!divisible<polynomial<z6>>);                                          // the division needs a field

template <class K, class Draw>
polynomial<K> polynomial_of(Draw draw, std::uint64_t u) {
    polynomial<K> p;
    auto const X = polynomial<K>::monomial(1);
    for (std::size_t k = 0; k < 1 + u % 4; ++k) {
        p = p * X + polynomial<K>(draw(lever::mix(u, k)));
    }
    return p;
}

} // namespace

int main() {
    namespace conformance = lever::conformance;
    using lever::test::failure;

    LEVER_TEST_CHECK(failure(conformance::check_commutative_ring<polynomial<gf7>>(
        [](std::uint64_t u) { return polynomial_of<gf7>(foreign::draw_gf7, u); })).empty());
    LEVER_TEST_CHECK(failure(conformance::check_commutative_ring<polynomial<z6>>(
        [](std::uint64_t u) { return polynomial_of<z6>(foreign::draw_z6, u); })).empty());
    LEVER_TEST_CHECK(failure(conformance::check_commutative_ring<polynomial<fraction>>(
        [](std::uint64_t u) { return polynomial_of<fraction>(foreign::draw_fraction, u); }, {.cases = 64})).empty());

    // Over 𝔽₇: the Euclidean division, the gcd (monic), the characteristic.
    using P = polynomial<gf7>;
    auto const X = P::monomial(1);
    P const p{1, 0, 5};                                            // 1 + 5X² = 1 − 2X²
    LEVER_TEST_CHECK(p == 1 - 2 * X * X && p(gf7(3)) == gf7(4));   // 1 − 18 = −17 = 4 mod 7
    auto const [quotient, remainder] = divide(p, X + 1);
    LEVER_TEST_CHECK(quotient * (X + 1) + remainder == p && degree(remainder) < degree(X + 1));
    LEVER_TEST_CHECK(gcd((X - 1) * (X - 1) * (X + 2), (X - 1) * (X + 3)) == X - 1);
    LEVER_TEST_CHECK(derivative(pow(X, 7)).is_zero());             // (X⁷)′ = 7X⁶ = 0 in 𝔽₇[X]
    LEVER_TEST_CHECK(degree(pow(X + 1, 7)) == 7 && pow(X + 1, 7) == pow(X, 7) + 1);   // Frobenius

    // Over ℤ/6ℤ: the product of two nonzero polynomials may be zero, and degrees do not add.
    using Q = polynomial<z6>;
    auto const Y = Q::monomial(1);
    LEVER_TEST_CHECK((Q(2) * Y) * (Q(3) * Y) == Q() && ((Q(2) * Y) * (Q(3) * Y)).is_zero());
    LEVER_TEST_CHECK(degree((2 * Y + 1) * (3 * Y + 1)) == 1);      // 6Y² + 5Y + 1 = 5Y + 1
    LEVER_TEST_CHECK(degree(Q()) == -lever::sets::infinity && leading(2 * Y + 1) == z6(2));
    LEVER_TEST_CHECK((Y + 1)(z6(5)) == z6(0) && (Y * Y)(Y + 1) == Y * Y + 2 * Y + 1);

    // Over the ordered field: the same division, exactly.
    using R = polynomial<fraction>;
    auto const Z = R::monomial(1);
    auto const [q, r] = divide(Z * Z * Z - 1, 2 * Z - 1);
    LEVER_TEST_CHECK(q * (2 * Z - 1) + r == Z * Z * Z - 1 && r == R(fraction(-7, 8)));
    LEVER_TEST_CHECK(gcd(Z * Z - 1, Z * Z - 2 * Z + 1) == Z - 1 && derivative(Z * Z * Z) == 3 * Z * Z);
    return LEVER_TEST_RESULT();
}
