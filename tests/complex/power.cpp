// Integer powers of complex numbers (design/decisions.md S55): over double, each part of z^n correctly
// rounded, against the exact powers of tools/references/complex_functions.py (Python's fractions,
// rank 1), at run time and on a stride in constant evaluation; exact values and midpoints; the signs
// of the zero parts on the axes (the limit from the side the zero names); the exceptional values.
// Over exact parts, the exact power. z^w and z^x with lever::approximate against mpmath: each part
// within 3 ulps plus 2^−64 (1 + |w log z|) |z^w|; the integer exponents and the axes exact.
#include <lever/complex>
#include <lever/elementary_functions>

#include "../support/check.hpp"
#include "function_vectors.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <limits>
#include <utility>

namespace {

using C = lever::complex<double>;
namespace vectors = lever::test::complex_function_vectors;

constexpr double from(std::uint64_t b) { return std::bit_cast<double>(b); }
constexpr bool negative(double x) { return std::bit_cast<std::uint64_t>(x) >> 63 != 0; }

// Equal values; a zero of either sign matches the exact zero of the reference (whose sign the
// fractions do not carry: the signs are checked below).
constexpr bool matches(double x, std::uint64_t expected) {
    double const e = from(expected);
    return e == 0 ? x == 0 : std::bit_cast<std::uint64_t>(x) == expected;
}

constexpr bool holds(vectors::power_case const& c) {
    C const r = lever::pow(C{from(c.a), from(c.b)}, c.n);
    return matches(r.real(), c.re) && matches(r.imag(), c.im);
}

template <std::size_t stride, std::size_t... k>
constexpr bool strided(std::index_sequence<k...>) {
    return (std::bool_constant<holds(vectors::power_cases[k * stride])>::value && ...);
}
constexpr std::size_t stride = 37;
static_assert(strided<stride>(std::make_index_sequence<std::size(vectors::power_cases) / stride>{}));

constexpr double inf = std::numeric_limits<double>::infinity();

// Exact values, decided exactly.
static_assert(lever::pow(C{2.0, 3.0}, 2) == C{-5.0, 12.0} && lever::pow(C{0.0, 1.0}, 2) == C{-1.0, 0.0});
static_assert(lever::pow(C{1.0, 1.0}, 4) == C{-4.0, 0.0} && lever::pow(C{1.0, 1.0}, -1) == C{0.5, -0.5});
static_assert(lever::pow(C{0.0, 1.0}, -1) == C{0.0, -1.0} && lever::pow(C{3.0, 4.0}, 0) == C{1.0, 0.0});
static_assert(lever::pow(C{0.5, 0.0}, 1100) == C{0.0, 0.0} && lever::pow(C{2.0, 0.0}, 1024).real() == inf);

// The zero parts on the axes: the sign of the first-order term, (a ± 0i)^n = a^n ± i n a^(n−1) 0.
static_assert(!negative(lever::pow(C{2.0, 0.0}, 3).imag()) && negative(lever::pow(C{2.0, -0.0}, 3).imag()));
static_assert(!negative(lever::pow(C{-2.0, 0.0}, 3).imag()) && negative(lever::pow(C{-2.0, 0.0}, 2).imag()) &&
              negative(lever::pow(C{2.0, 0.0}, -1).imag()));
static_assert(!negative(lever::pow(C{0.0, 1.0}, 2).imag()) && negative(lever::pow(C{-0.0, 1.0}, 2).imag()));

template <class Z, class N>
concept power = requires(Z z, N n) { lever::pow(z, n); };
static_assert(power<C, int> && power<C, unsigned long long> && power<C, short> && !power<C, bool>);
static_assert(!power<C, double> && !power<C, C>); // a real or complex exponent: lever::approximate

// The approximate powers: exact on the axes and for the integer exponents.
using lever::approximate;
static_assert(lever::pow(C{-4.0, 0.0}, 0.5, approximate) == C{0.0, 2.0} && lever::pow(C{-4.0, -0.0}, 0.5, approximate) == C{0.0, -2.0});
static_assert(lever::pow(C{2.0, 3.0}, 2.0, approximate) == lever::pow(C{2.0, 3.0}, 2));
static_assert(lever::pow(C{2.0, 3.0}, C{-3.0, 0.0}, approximate) == lever::pow(C{2.0, 3.0}, -3));
static_assert(lever::pow(C{9.0, 0.0}, 0.5, approximate) == C{3.0, 0.0} && lever::pow(C{0.0, 0.0}, C{2.5, 1.0}, approximate) == C{0.0, 0.0});
static_assert(lever::pow(C{0.0, 0.0}, -1.5, approximate).real() == std::numeric_limits<double>::infinity());

// The limits where they exist (S55, reviewed): 0^n = +0 + 0i, the complex infinity for Re w < 0, one
// infinite part by the first-order term, NaN + NaN i for a NaN part.
static_assert(!negative(lever::pow(C{-0.0, -0.0}, 3).real()) && !negative(lever::pow(C{-0.0, -0.0}, 3).imag()));
static_assert(lever::pow(C{0.0, 0.0}, C{-1.0, 2.0}, approximate) == C{std::numeric_limits<double>::infinity(), 0.0});
static_assert(lever::pow(C{std::numeric_limits<double>::infinity(), 1.0}, 3) ==
              C{std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity()});
static_assert(lever::pow(C{-std::numeric_limits<double>::infinity(), 2.0}, 3) ==
              C{-std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity()});
static_assert(lever::pow(C{2.0, std::numeric_limits<double>::infinity()}, 2) ==
              C{-std::numeric_limits<double>::infinity(), std::numeric_limits<double>::infinity()});
static_assert(lever::pow(C{std::numeric_limits<double>::infinity(), 1.0}, -1) == C{0.0, 0.0});
static_assert(lever::pow(C{std::numeric_limits<double>::quiet_NaN(), 1.0}, 2).imag() !=
              lever::pow(C{std::numeric_limits<double>::quiet_NaN(), 1.0}, 2).imag());

double worst_ulps = 0;

void approximate_powers() {
    int index = 0;
    for (auto const& c : vectors::approximate_power_cases) {
        C const r = lever::pow(C{from(c.a), from(c.b)}, C{from(c.c), from(c.d)}, approximate);
        double const modulus = from(c.modulus), scale = from(c.scale);
        for (int part = 0; part < 2; ++part) {
            vectors::value const v = part == 0 ? c.re : c.im;
            double const x = part == 0 ? r.real() : r.imag(), hi = from(v.hi), lo = from(v.lo);
            double const unit = lever::floating_point_arithmetic::detail::ulp_of(hi);
            double const error = (x - hi) - lo < 0 ? -((x - hi) - lo) : (x - hi) - lo;
            double const allowed = 3 * unit + 0x1p-64 * (1 + scale) * modulus;
            if (error / unit > worst_ulps && (hi < 0 ? -hi : hi) > modulus * 0x1p-20) worst_ulps = error / unit;
            if (!(error <= allowed)) {
                std::fprintf(stderr, "case %d: %s part of (%a %+ai)^(%a %+ai) off by %g ulps\n", index, part == 0 ? "real" : "imaginary",
                             from(c.a), from(c.b), from(c.c), from(c.d), error / unit);
                ++lever::test::failures;
            }
        }
        ++index;
    }
    std::printf("%d approximate powers; worst %.3f ulps\n", index, worst_ulps);
}

} // namespace

int main() {
    int count = 0;
    for (auto const& c : vectors::power_cases) {
        if (!holds(c)) {
            C const r = lever::pow(C{from(c.a), from(c.b)}, c.n);
            std::fprintf(stderr, "(%a %+ai)^%lld: %a %+ai, expected %a %+ai\n", from(c.a), from(c.b), static_cast<long long>(c.n),
                         r.real(), r.imag(), from(c.re), from(c.im));
            ++lever::test::failures;
        }
        ++count;
    }
    std::printf("%d powers checked\n", count);
    // The most negative exponent, and the exceptional values.
    LEVER_TEST_CHECK(lever::pow(C{1.0, 0.0}, std::numeric_limits<long long>::min()) == C{1.0, 0.0});
    LEVER_TEST_CHECK(lever::pow(C{0.0, 1.0}, std::numeric_limits<long long>::min()) == C{1.0, 0.0});
    LEVER_TEST_CHECK(lever::pow(C{0.0, 0.0}, -2) == C{inf, 0.0} && lever::pow(C{0.0, 0.0}, 3) == C{0.0, 0.0});
    LEVER_TEST_CHECK(lever::pow(C{inf, 0.0}, 2).real() == inf);

    approximate_powers();

    // Over exact parts: the exact power.
    using G = lever::complex<lever::integer>;
    using Q = lever::complex<lever::rational>;
    LEVER_TEST_CHECK(lever::pow(G{2, 3}, 2) == G{-5, 12} && lever::pow(G{1, 1}, 40) == G{lever::pow(lever::integer(2), 20), 0});
    LEVER_TEST_CHECK(lever::pow(Q{1, 2}, -1) == Q{lever::rational(1, 5), lever::rational(-2, 5)});
    LEVER_TEST_CHECK(lever::pow(Q{0, 1}, -3) == Q{0, 1} && lever::pow(G{7, -2}, 0) == G{1, 0});
    return LEVER_TEST_RESULT();
}
