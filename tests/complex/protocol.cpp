// The protocol of complex numbers (<lever/core/complex_number.hpp>, design/decisions.md S53): the
// functions of lever/elementary apply to lever::complex<double> and to a complex type of the user that
// declares the protocol, with the same bits; std::complex, which declares nothing, is not taken.
#include <lever/complex.hpp>
#include <lever/elementary.hpp>

#include "../support/check.hpp"

#include <bit>
#include <complex>
#include <cstdint>

namespace user {

// A complex number of the user: two doubles, the protocol declared.
struct complex {
    using lever_complex_parts = double;
    double re = 0, im = 0;
    constexpr complex(double r, double i) : re(r), im(i) {}
    constexpr double real() const { return re; }
    constexpr double imag() const { return im; }
};

} // namespace user

template <class Z>
concept has_exp = requires(Z const& z) { lever::exp(z, lever::approximate); };

static_assert(lever::complex_number_over<lever::complex<double>, double> && lever::complex_number_over<user::complex, double>);
static_assert(!lever::complex_number<std::complex<double>> && !has_exp<std::complex<double>>);
static_assert(has_exp<user::complex> && !lever::complex_number_over<lever::complex<float>, double>);

namespace {
bool same(double x, double y) { return std::bit_cast<std::uint64_t>(x) == std::bit_cast<std::uint64_t>(y); }
} // namespace

int main() {
    lever::complex<double> const z{0.75, -2.5};
    user::complex const u{0.75, -2.5};
    auto const ez = lever::exp(z, lever::approximate);
    auto const eu = lever::exp(u, lever::approximate);
    auto const lz = lever::log(z, lever::approximate);
    auto const lu = lever::log(u, lever::approximate);
    auto const sz = lever::sqrt(z, lever::approximate);
    auto const su = lever::sqrt(u, lever::approximate);
    LEVER_TEST_CHECK(same(ez.real(), eu.real()) && same(ez.imag(), eu.imag()));
    LEVER_TEST_CHECK(same(lz.real(), lu.real()) && same(lz.imag(), lu.imag()));
    LEVER_TEST_CHECK(same(sz.real(), su.real()) && same(sz.imag(), su.imag()));
    LEVER_TEST_CHECK(same(lever::arg(z), lever::arg(u)) && same(lever::abs(z, lever::approximate), lever::abs(u, lever::approximate)));
    return LEVER_TEST_RESULT();
}
