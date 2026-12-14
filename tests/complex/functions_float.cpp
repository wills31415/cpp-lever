// The functions on lever::complex<float> (design/decisions.md S56): computed over double, each part
// rounded once to float: within 1 ulp of float of the exact values (tools/references/complex_functions.py,
// mpmath); arg correctly rounded (atan2 over float); pow(z, n) correctly rounded in binary32 itself,
// against exact powers; the untagged calls refused, as over double.
#include <lever/complex>
#include <lever/elementary_functions>

#include "../support/check.hpp"
#include "function_vectors.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <limits>

namespace {

using C = lever::complex<float>;
namespace vectors = lever::test::complex_function_vectors;
using lever::approximate;

float from32(std::uint32_t b) { return std::bit_cast<float>(b); }
double from64(std::uint64_t b) { return std::bit_cast<double>(b); }

// The ulp of float at |x| (the least subnormal below the normal range).
double float_ulp(double x) {
    float const f = lever::elementary_functions::detail::to_float(x < 0 ? -x : x);
    return static_cast<double>(lever::floating_point_arithmetic::detail::ulp_of(f));
}

double worst = 0;

void check(int index, char const* name, float x, double reference) {
    if (reference != reference || reference == std::numeric_limits<double>::infinity() ||
        reference == -std::numeric_limits<double>::infinity() || (reference < 0 ? -reference : reference) > 3.4e38) {
        return; // beyond the range of float: not measured
    }
    double const error = static_cast<double>(x) - reference;
    double const ulps = (error < 0 ? -error : error) / float_ulp(reference);
    if (ulps > worst) worst = ulps;
    if (!(ulps <= 1.0)) {
        std::fprintf(stderr, "case %d: %s off by %g ulps of float\n", index, name, ulps);
        ++lever::test::failures;
    }
}

template <class Z>
concept untagged = requires(Z z) { lever::exp(z); } || requires(Z z) { lever::sin(z); } ||
                   requires(Z z, float x) { lever::pow(z, x); };
static_assert(!untagged<C>);
static_assert(lever::pow(C{2.0f, 3.0f}, 2) == C{-5.0f, 12.0f} && lever::pow(C{0.0f, 1.0f}, 2) == C{-1.0f, 0.0f});
static_assert(lever::pow(C{-4.0f, 0.0f}, 0.5f, approximate) == C{0.0f, 2.0f});

} // namespace

int main() {
    char const* const names[] = {"exp", "log", "sqrt", "sin", "cos", "tan", "asin", "acos", "atan",
                                 "sinh", "cosh", "tanh", "asinh", "acosh", "atanh"};
    int index = 0;
    for (auto const& c : vectors::float_cases) {
        C const z{from32(c.a), from32(c.b)};
        check(index, "abs", lever::abs(z), from64(c.values[0]));
        LEVER_TEST_CHECK(lever::abs(z) == lever::elementary_functions::detail::to_float(from64(c.values[0]))); // correctly rounded
        LEVER_TEST_CHECK(lever::arg(z) == lever::atan2(z.imag(), z.real()));
        C const results[] = {lever::exp(z, approximate),  lever::log(z, approximate),   lever::sqrt(z, approximate),
                             lever::sin(z, approximate),  lever::cos(z, approximate),   lever::tan(z, approximate),
                             lever::asin(z, approximate), lever::acos(z, approximate),  lever::atan(z, approximate),
                             lever::sinh(z, approximate), lever::cosh(z, approximate),  lever::tanh(z, approximate),
                             lever::asinh(z, approximate), lever::acosh(z, approximate), lever::atanh(z, approximate)};
        for (int f = 0; f < 15; ++f) {
            check(index, names[f], results[f].real(), from64(c.values[1 + 2 * f]));
            check(index, names[f], results[f].imag(), from64(c.values[2 + 2 * f]));
        }
        ++index;
    }
    std::printf("%d points over float; worst %.3f ulps of float\n", index, worst);

    for (auto const& c : vectors::float_power_cases) {
        C const r = lever::pow(C{from32(c.a), from32(c.b)}, c.n);
        float const re = from32(c.re), im = from32(c.im);
        bool const holds = (re == 0 ? r.real() == 0 : std::bit_cast<std::uint32_t>(r.real()) == c.re) &&
                           (im == 0 ? r.imag() == 0 : std::bit_cast<std::uint32_t>(r.imag()) == c.im);
        if (!holds) {
            std::fprintf(stderr, "(%a %+ai)^%lld over float: %a %+ai, expected %a %+ai\n", static_cast<double>(from32(c.a)),
                         static_cast<double>(from32(c.b)), static_cast<long long>(c.n), static_cast<double>(r.real()),
                         static_cast<double>(r.imag()), static_cast<double>(re), static_cast<double>(im));
            ++lever::test::failures;
        }
    }
    return LEVER_TEST_RESULT();
}
