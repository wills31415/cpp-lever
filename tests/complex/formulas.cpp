// The functions on complex numbers over computable reals and certified numbers (design/decisions.md
// S58), by their formulas on the parts: over lever::real each part reads as the correct rounding of
// the exact value (tools/references/complex_functions.py, mpmath); over lever::certified<double> each
// part encloses it. The principal determination on the cuts, the domains.
#include <lever/certified>
#include <lever/complex>
#include <lever/elementary_functions>
#include <lever/real>

#include "../certified/check.hpp"
#include "../real/check.hpp"
#include "../support/check.hpp"
#include "function_vectors.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>

namespace {

using R = lever::complex<lever::real>;
using E = lever::complex<lever::certified<double>>;
namespace vectors = lever::test::complex_function_vectors;

double from(std::uint64_t b) { return std::bit_cast<double>(b); }

template <class Z>
Z function(int f, Z const& z) {
    switch (f) {
    case 0: return lever::sin(z);
    case 1: return lever::cos(z);
    case 2: return lever::tan(z);
    case 3: return lever::asin(z);
    case 4: return lever::acos(z);
    case 5: return lever::atan(z);
    case 6: return lever::sinh(z);
    case 7: return lever::cosh(z);
    case 8: return lever::tanh(z);
    case 9: return lever::asinh(z);
    case 10: return lever::acosh(z);
    default: return lever::atanh(z);
    }
}

char const* const names[] = {"sin", "cos", "tan", "asin", "acos", "atan", "sinh", "cosh", "tanh", "asinh", "acosh", "atanh"};

// x within [lower, upper], the exact value hi + lo (the enclosure's bounds are doubles: hi + lo is
// inside when hi is strictly inside, or hi on a bound and lo on the inner side).
bool encloses(lever::certified<double> const& x, vectors::value v) {
    double const hi = from(v.hi), lo = from(v.lo);
    bool const above = x.lower() < hi || (x.lower() == hi && lo >= 0);
    bool const below = hi < x.upper() || (hi == x.upper() && lo <= 0);
    return above && below;
}

} // namespace

int main() {
    int checked = 0;
    for (auto const& c : vectors::trigonometric_cases) {
        double const a = from(c.a), b = from(c.b);
        double const m = (a < 0 ? -a : a) > (b < 0 ? -b : b) ? (a < 0 ? -a : a) : (b < 0 ? -b : b);
        if (a == 0 || b == 0 || m > 20 || m < 0x1p-30) {
            continue; // the cuts (conventions of their own), the huge and the tiny (costly reads)
        }
        R const zr{lever::real(a), lever::real(b)};
        E const ze{lever::certified<double>(a), lever::certified<double>(b)};
        for (int f = 0; f < 12; ++f) {
            R const r = function(f, zr);
            E const e = function(f, ze);
            for (int part = 0; part < 2; ++part) {
                vectors::value const v = c.parts[2 * f + part];
                if (from(v.hi) != from(v.hi)) {
                    continue;
                }
                double const read = static_cast<double>(part == 0 ? r.real() : r.imag());
                if (std::bit_cast<std::uint64_t>(read) != v.hi && !(read == 0 && from(v.hi) == 0)) {
                    std::fprintf(stderr, "%s(%a %+ai) over reals: %s part %a, expected %a\n", names[f], a, b, part == 0 ? "real" : "imaginary",
                                 read, from(v.hi));
                    ++lever::test::failures;
                }
                if (!encloses(part == 0 ? e.real() : e.imag(), v)) {
                    std::fprintf(stderr, "%s(%a %+ai) over certified: the %s part not enclosed\n", names[f], a, b, part == 0 ? "real" : "imaginary");
                    ++lever::test::failures;
                }
                ++checked;
            }
        }
    }
    std::printf("%d parts checked over reals and certified numbers\n", checked);

    // exp, log, sqrt, abs, arg, pow over reals; the principal determination on the cuts.
    using lever::real;
    real const pi = lever::numbers::pi_v<real>;
    LEVER_TEST_CHECK(static_cast<double>(lever::log(R{-1, 0}).imag()) == static_cast<double>(pi));
    LEVER_TEST_CHECK(static_cast<double>(lever::sqrt(R{-4, 0}).imag()) == 2.0 && static_cast<double>(lever::sqrt(R{-4, 0}).real()) == 0.0);
    LEVER_TEST_CHECK(static_cast<double>(lever::sqrt(R{3, 4}).real()) == 2.0 && static_cast<double>(lever::sqrt(R{3, 4}).imag()) == 1.0);
    LEVER_TEST_CHECK(static_cast<double>(lever::sqrt(R{-3, -4}).real()) == 1.0 && static_cast<double>(lever::sqrt(R{-3, -4}).imag()) == -2.0);
    LEVER_TEST_CHECK(static_cast<double>(lever::abs(R{3, 4})) == 5.0 && static_cast<double>(lever::arg(R{0, 1})) == lever::numbers::pi_v<double> / 2);
    LEVER_TEST_CHECK(static_cast<double>(lever::exp(R{0, 0}).real()) == 1.0);
    R const i_i = lever::pow(R{0, 1}, R{0, 1}); // i^i = e^(−π/2)
    LEVER_TEST_CHECK(static_cast<double>(i_i.real()) == 0x1.a9bcc46f767dfp-3 && static_cast<double>(i_i.imag()) == 0.0);
    LEVER_TEST_CHECK(static_cast<double>(lever::pow(R{-8, 0}, lever::real(1) / 3).imag()) == lever::floating_point_arithmetic::sqrt(3.0)); // 1 + i√3
    // Over certified numbers: enclosures; across a cut, undecidable.
    E const root = lever::sqrt(E{-4, 0});
    LEVER_TEST_CHECK(root.imag().lower() <= 2 && 2 <= root.imag().upper() && root.real().upper() >= 0);
    LEVER_TEST_CHECK(lever::test::throws<lever::undecidable>([] {
        return lever::log(E{lever::certified<double>(-2), lever::test::enclosure(-0.1, 0.1)});
    }));
    LEVER_TEST_CHECK(lever::test::throws<lever::outside_domain>([] { return lever::log(E{0, 0}); }));
    return LEVER_TEST_RESULT();
}
