// lever::polynomial<K> opts in to the commutative rings when K does (ℤ[X], ℚ[X], 𝔽ₚ[X]), and the
// conformance suite holds on samples of degree up to 6, the zero polynomial and the constants
// included; ℤ/12ℤ[X] has zero divisors (2X · 6X = 0), and its products are normalized.
#include <lever/notions/algebra/conformance.hpp>
#include <lever/integer>
#include <lever/modular>
#include <lever/polynomial>
#include <lever/rational>

#include "../support/check.hpp"
#include "../support/conformance.hpp"

#include <cstdint>
#include <cstdio>

namespace {

using lever::polynomial;

static_assert(lever::commutative_ring<polynomial<lever::integer>>);
static_assert(lever::commutative_ring<polynomial<lever::rational>>);
static_assert(lever::commutative_ring<polynomial<lever::modular<12>>>);
static_assert(!lever::field<polynomial<lever::rational>>); // X has no inverse
static_assert(lever::commutative_ring<polynomial<polynomial<lever::integer>>>); // ℤ[X][Y]

// A polynomial of degree below 7 drawn from u: coefficients from small integers, by `coefficient`.
template <class K, class Coefficient>
polynomial<K> draw(std::uint64_t u, Coefficient coefficient) {
    polynomial<K> p;
    std::uint64_t const degree = u % 8; // 7: the zero polynomial
    std::uint64_t state = u;
    for (std::uint64_t k = 0; degree < 7 && k <= degree; ++k) {
        state = lever::mix(state, k + 1);
        p += polynomial<K>::monomial(static_cast<std::size_t>(k), coefficient(state));
    }
    return p;
}

polynomial<lever::integer> integers(std::uint64_t u) {
    return draw<lever::integer>(u, [](std::uint64_t s) {
        return lever::integer(static_cast<std::int64_t>(s % 41) - 20) * lever::integer(s >> 40);
    });
}

polynomial<lever::rational> rationals(std::uint64_t u) {
    return draw<lever::rational>(u, [](std::uint64_t s) {
        return lever::rational(static_cast<std::int64_t>(s % 41) - 20, static_cast<std::int64_t>(1 + (s >> 59)));
    });
}

template <std::uint64_t n>
polynomial<lever::modular<n>> residues(std::uint64_t u) {
    return draw<lever::modular<n>>(u, [](std::uint64_t s) { return lever::modular<n>(s); });
}

polynomial<polynomial<lever::integer>> nested(std::uint64_t u) {
    return draw<polynomial<lever::integer>>(u % 4, [](std::uint64_t s) { return integers(s); });
}

void expect(lever::conformance::report const& report, std::size_t cases) {
    if (!report) {
        std::fprintf(stderr, "%s\n", lever::test::failure(report).c_str());
    }
    LEVER_TEST_CHECK(report.passed && report.cases == cases);
}

} // namespace

int main() {
    using lever::conformance::check_commutative_ring;
    expect(check_commutative_ring<polynomial<lever::integer>>(integers, {.cases = 128}), 128);
    expect(check_commutative_ring<polynomial<lever::rational>>(rationals, {.cases = 64}), 64);
    expect(check_commutative_ring<polynomial<lever::modular<5>>>(residues<5>, {.cases = 128}), 128);
    expect(check_commutative_ring<polynomial<lever::modular<12>>>(residues<12>, {.cases = 128}), 128);
    expect(check_commutative_ring<polynomial<lever::modular<18446744073709551557u>>>(
               residues<18446744073709551557u>, {.cases = 64}),
           64);
    expect(check_commutative_ring<polynomial<polynomial<lever::integer>>>(nested, {.cases = 16}), 16);
    // Zero divisors: 2X · 6X = 12X² = 0 in ℤ/12ℤ[X], and the product is the zero polynomial.
    using Z12 = polynomial<lever::modular<12>>;
    LEVER_TEST_CHECK((Z12::monomial(1, 2) * Z12::monomial(1, 6)).is_zero());
    return LEVER_TEST_RESULT();
}
