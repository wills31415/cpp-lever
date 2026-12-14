// lever::complex<K> over the exact rings: ℚ(i) and 𝔽ₚ² (p ≡ 3 mod 4) are fields, ℤ[i] and 𝔽ₚ[i] for
// p = 2 or p ≡ 1 (mod 4) are rings (zero divisors in 𝔽₅[i]); the conformance suites hold on samples
// of each; conversions, conjugate, norm, division; vectors and polynomials over complex numbers (S36).
#include <lever/notions/algebra/conformance.hpp>
#include <lever/complex>
#include <lever/integer>
#include <lever/linear_algebra>
#include <lever/modular>
#include <lever/polynomial>
#include <lever/rational>

#include "../support/check.hpp"
#include "../support/conformance.hpp"

#include <complex>
#include <cstdint>
#include <cstdio>

namespace {

using lever::complex;
using lever::integer;
using lever::rational;

static_assert(lever::field<complex<rational>>);
static_assert(lever::field<complex<lever::modular<7>>> && lever::field<complex<lever::modular<2305843009213693951u>>>);
static_assert(!lever::field<complex<lever::modular<5>>> && lever::commutative_ring<complex<lever::modular<5>>>);
static_assert(!lever::field<complex<lever::modular<2>>> && lever::commutative_ring<complex<lever::modular<2>>>);
static_assert(lever::commutative_ring<complex<integer>> && !lever::field<complex<integer>>);
static_assert(lever::commutative_ring<complex<lever::modular<12>>>);
static_assert(!lever::ring<complex<double>> && !lever::ring<complex<float>>);
template <class T>
concept divisible = requires(T a) { a / a; };
static_assert(divisible<complex<rational>> && divisible<complex<double>>);
static_assert(!divisible<complex<integer>> && !divisible<complex<lever::modular<5>>>);
// The machine integers overflow, vectors have no product: refused (S36).
static_assert(!lever::complex_component<int> && !lever::complex_component<lever::vector<rational, 3>>);

constexpr bool compile_time() {
    complex<rational> const z{1, 2};
    complex<lever::modular<5>> const a{2, 1}, b{2, -1};
    return z * conj(z) == 5 && 1 / z == complex<rational>{rational(1, 5), rational(-2, 5)} && norm(z) == 5 &&
           a * b == 0 && complex<integer>{3, 4} * complex<integer>{3, -4} == 25;
}
static_assert(compile_time());

complex<rational> rationals(std::uint64_t u) {
    auto const part = [](std::uint64_t v) {
        return rational(static_cast<std::int64_t>(v % 41) - 20, static_cast<std::int64_t>(1 + (v >> 60)));
    };
    return u % 8 == 0 ? complex<rational>() : complex<rational>{part(u), part(u >> 8)};
}

complex<integer> gaussian(std::uint64_t u) {
    return {integer(static_cast<std::int64_t>(u % 2001) - 1000) * integer(u >> 40),
            integer(static_cast<std::int64_t>((u >> 12) % 2001) - 1000)};
}

template <std::uint64_t n>
complex<lever::modular<n>> residues(std::uint64_t u) {
    return {lever::modular<n>(u), lever::modular<n>(u >> 32)};
}

void expect(lever::conformance::report const& report) {
    if (!report) {
        std::fprintf(stderr, "%s\n", lever::test::failure(report).c_str());
    }
    LEVER_TEST_CHECK(report.passed && report.cases == 256);
}

} // namespace

int main() {
    using namespace lever::conformance;
    expect(check_field<complex<rational>>(rationals, {.cases = 256}));
    expect(check_field<complex<lever::modular<7>>>(residues<7>, {.cases = 256}));
    expect(check_field<complex<lever::modular<2305843009213693951u>>>(residues<2305843009213693951u>, {.cases = 256}));
    expect(check_commutative_ring<complex<integer>>(gaussian, {.cases = 256}));
    expect(check_commutative_ring<complex<lever::modular<5>>>(residues<5>, {.cases = 256}));
    expect(check_commutative_ring<complex<lever::modular<2>>>(residues<2>, {.cases = 256}));

    // 2^61 − 1 ≡ 3 (mod 4): 𝔽ₚ² for a double-word p as well. 𝔽₄₉ = 𝔽₇[i] has 48 nonzero elements, each with an inverse.
    for (int a = 0; a < 7; ++a) {
        for (int b = 0; b < 7; ++b) {
            complex<lever::modular<7>> const z{a, b};
            if (z != 0) {
                LEVER_TEST_CHECK(z * (1 / z) == 1);
            }
        }
    }
    // Division by zero: K's rule (lever::outside_domain over ℚ).
    bool thrown = false;
    try {
        static_cast<void>(complex<rational>{1, 1} / complex<rational>());
    } catch (lever::outside_domain const&) {
        thrown = true;
    }
    LEVER_TEST_CHECK(thrown);

    // Conversions: K ⊂ K[i]; std::complex both ways (explicit).
    complex<rational> const two = 2;
    LEVER_TEST_CHECK(two.real() == 2 && two.imag() == 0);
    std::complex<double> const s(1.5, -2.0);
    complex<double> const z(s);
    LEVER_TEST_CHECK(z.real() == 1.5 && z.imag() == -2.0 && static_cast<std::complex<double>>(z) == s);
    LEVER_TEST_CHECK((complex{1.0, 2.0} == complex<double>{1.0, 2.0})); // deduced from the parts

    // Compositions (S36): a vector space over ℚ(i), polynomials over ℚ(i): X² + 1 = (X − i)(X + i).
    using Qi = complex<rational>;
    lever::vector<Qi, 2> const u{Qi{1, 1}, Qi{0, 2}};
    LEVER_TEST_CHECK((Qi{0, 1} * u)[0] == Qi{-1, 1});
    using P = lever::polynomial<Qi>;
    auto const X = P::monomial(1);
    LEVER_TEST_CHECK((X - Qi{0, 1}) * (X + Qi{0, 1}) == X * X + 1);
    LEVER_TEST_CHECK((X * X + 1)(Qi{0, 1}) == 0);
    return LEVER_TEST_RESULT();
}
