// The elementary functions on reals: the read of f(real(x)) in binary64 is the correct rounding of
// f(x), against tools/references/real.py (mpmath, rank 1), for exp, exp2, expm1, log, log2, log10,
// log1p, sin, cos, tan, asin, acos, atan, atan2, pow, sinh, cosh, tanh, asinh, acosh and atanh, and
// of whole expressions rounded once; against the
// correctly rounded functions on double (<lever/elementary_functions>, another algorithm, rank 2) at large
// arguments; exact values, compositions and domains.
#include <lever/elementary_functions>
#include <lever/real>
#include <lever/rational>

#include "../support/check.hpp"
#include "check.hpp"
#include "vectors.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace {

using lever::real;
using lever::test::as_double;
using lever::test::bits_of;
using lever::test::read64;
using lever::test::throws;
using namespace lever::literals;
namespace vectors = lever::test::real_vectors;

int failures = 0;

template <std::size_t n, class Function>
void unary(char const* name, vectors::unary_case const (&cases)[n], Function f) {
    for (auto const& c : cases) {
        std::uint64_t const got = read64(f(real(as_double(c.x))));
        if (got != c.result && ++failures <= 20) {
            std::fprintf(stderr, "%s(%a): %a, expected %a\n", name, as_double(c.x), as_double(got),
                         as_double(c.result));
        }
    }
}

template <std::size_t n, class Function>
void binary(char const* name, vectors::binary_case const (&cases)[n], Function f) {
    for (auto const& c : cases) {
        std::uint64_t const got = read64(f(real(as_double(c.first)), real(as_double(c.second))));
        if (got != c.result && ++failures <= 20) {
            std::fprintf(stderr, "%s(%a, %a): %a, expected %a\n", name, as_double(c.first), as_double(c.second),
                         as_double(got), as_double(c.result));
        }
    }
}

void references() {
    unary("exp", vectors::exp, [](real const& x) { return lever::exp(x); });
    unary("exp2", vectors::exp2, [](real const& x) { return lever::exp2(x); });
    unary("expm1", vectors::expm1, [](real const& x) { return lever::expm1(x); });
    unary("log", vectors::log, [](real const& x) { return lever::log(x); });
    unary("log2", vectors::log2, [](real const& x) { return lever::log2(x); });
    unary("log10", vectors::log10, [](real const& x) { return lever::log10(x); });
    unary("log1p", vectors::log1p, [](real const& x) { return lever::log1p(x); });
    unary("sin", vectors::sin, [](real const& x) { return lever::sin(x); });
    unary("cos", vectors::cos, [](real const& x) { return lever::cos(x); });
    unary("tan", vectors::tan, [](real const& x) { return lever::tan(x); });
    unary("atan", vectors::atan, [](real const& x) { return lever::atan(x); });
    binary("atan2", vectors::atan2, [](real const& y, real const& x) { return lever::atan2(y, x); });
    binary("pow", vectors::pow, [](real const& x, real const& y) { return lever::pow(x, y); });
    unary("sinh", vectors::sinh, [](real const& x) { return lever::sinh(x); });
    unary("cosh", vectors::cosh, [](real const& x) { return lever::cosh(x); });
    unary("tanh", vectors::tanh, [](real const& x) { return lever::tanh(x); });
    unary("asinh", vectors::asinh, [](real const& x) { return lever::asinh(x); });
    unary("acosh", vectors::acosh, [](real const& x) { return lever::acosh(x); });
    unary("atanh", vectors::atanh, [](real const& x) { return lever::atanh(x); });
    unary("asin", vectors::asin, [](real const& x) { return lever::asin(x); });
    unary("acos", vectors::acos, [](real const& x) { return lever::acos(x); });
    real const pi = lever::numbers::pi_v<real>;
    real const e = lever::numbers::e_v<real>;
    binary("expression 0", vectors::expression0,
           [](real const& x, real const& y) { return lever::exp(x) * lever::sin(y) + 1/3_q; });
    binary("expression 1", vectors::expression1,
           [](real const& x, real const& y) { return lever::log(x * x + 1) - lever::atan(y); });
    binary("expression 2", vectors::expression2,
           [&](real const& x, real const&) { return sqrt(real(2)) * pi * x / 7; });
    binary("expression 3", vectors::expression3,
           [&](real const& x, real const& y) { return lever::cos(x) * lever::pow(abs(y), 1/3_q) - e; });
    LEVER_TEST_CHECK(failures == 0);
}

// Large arguments, against the correctly rounded functions on double (rank 2).
void large_arguments() {
    for (double const x :
         {1e10, -3e15, 12345.678, 0x1.8p60, 1e300, -0x1.ffffffffffffp1000, 6381956970095103.0 * 0x1p797}) {
        LEVER_TEST_CHECK(static_cast<double>(lever::sin(real(x))) == lever::sin(x));
        LEVER_TEST_CHECK(static_cast<double>(lever::cos(real(x))) == lever::cos(x));
        LEVER_TEST_CHECK(static_cast<double>(lever::atan(real(x))) == lever::atan(x));
    }
    for (double const x : {700.0, -740.0, 709.78, -745.1, 0x1p-60}) {
        LEVER_TEST_CHECK(bits_of(static_cast<double>(lever::exp(real(x)))) == bits_of(lever::exp(x)));
    }
    for (double const x : {0x1p-1074, 1e-300, 1e300, 0x1.fffffffffffffp1023}) {
        LEVER_TEST_CHECK(static_cast<double>(lever::log(real(x))) == lever::log(x));
    }
    // The hyperbolic functions and their inverses, the cancellations included (sinh near 0, asinh far
    // below 0, acosh near 1, asin and atanh near ±1).
    for (double const x : {700.0, -0x1p-40, 3.5, -20.0}) {
        LEVER_TEST_CHECK(bits_of(static_cast<double>(lever::sinh(real(x)))) == bits_of(lever::sinh(x)));
        LEVER_TEST_CHECK(bits_of(static_cast<double>(lever::cosh(real(x)))) == bits_of(lever::cosh(x)));
        LEVER_TEST_CHECK(bits_of(static_cast<double>(lever::tanh(real(x)))) == bits_of(lever::tanh(x)));
    }
    for (double const x : {1e300, -1e300, -0x1p-40, 7.0}) {
        LEVER_TEST_CHECK(bits_of(static_cast<double>(lever::asinh(real(x)))) == bits_of(lever::asinh(x)));
    }
    for (double const x : {1 + 0x1p-52, 1e300, 2.0}) {
        LEVER_TEST_CHECK(bits_of(static_cast<double>(lever::acosh(real(x)))) == bits_of(lever::acosh(x)));
    }
    for (double const x : {1 - 0x1p-53, -0.5, 0x1p-40}) {
        LEVER_TEST_CHECK(bits_of(static_cast<double>(lever::atanh(real(x)))) == bits_of(lever::atanh(x)));
        LEVER_TEST_CHECK(bits_of(static_cast<double>(lever::asin(real(x)))) == bits_of(lever::asin(x)));
        LEVER_TEST_CHECK(bits_of(static_cast<double>(lever::acos(real(x)))) == bits_of(lever::acos(x)));
    }
    // Beyond the range of a double: ±∞ and 0, as IEEE 754.
    LEVER_TEST_CHECK(static_cast<double>(lever::exp(real(1000))) == lever::exp(1000.0));
    LEVER_TEST_CHECK(bits_of(static_cast<double>(lever::exp(real(-1000)))) == 0);
}

void exact_values() {
    real const zero = 0;
    real const one = 1;
    // Exact balls: decided.
    LEVER_TEST_CHECK((lever::exp(zero) == 1).is_true() && (lever::log(one) == 0).is_true());
    LEVER_TEST_CHECK((lever::sin(zero) == 0).is_true() && (lever::cos(zero) == 1).is_true());
    LEVER_TEST_CHECK((lever::atan(zero) == 0).is_true() && (lever::expm1(zero) == 0).is_true());
    LEVER_TEST_CHECK((lever::tan(zero) == 0).is_true() && (lever::log1p(zero) == 0).is_true());
    LEVER_TEST_CHECK((lever::pow(zero, real(2)) == 0).is_true());
    LEVER_TEST_CHECK((lever::sinh(zero) == 0).is_true() && (lever::cosh(zero) == 1).is_true());
    LEVER_TEST_CHECK((lever::tanh(zero) == 0).is_true() && (lever::asinh(zero) == 0).is_true());
    LEVER_TEST_CHECK((lever::atanh(zero) == 0).is_true() && (lever::acosh(one) == 0).is_true());
    LEVER_TEST_CHECK((lever::asin(zero) == 0).is_true());
    LEVER_TEST_CHECK(static_cast<double>(lever::acos(one)) == 0.0 && static_cast<double>(lever::acos(zero)) == lever::numbers::pi_v<double> / 2);
    LEVER_TEST_CHECK(static_cast<double>(lever::asin(one)) == lever::numbers::pi_v<double> / 2);
    LEVER_TEST_CHECK(static_cast<double>(lever::acos(-one)) == lever::numbers::pi_v<double>);
    // Exact values reached by compositions are read exactly.
    LEVER_TEST_CHECK(static_cast<double>(lever::exp(lever::log(real(7)))) == 7.0);
    LEVER_TEST_CHECK(static_cast<double>(lever::exp2(real(10))) == 1024.0);
    LEVER_TEST_CHECK(static_cast<double>(lever::log2(real(1024))) == 10.0);
    LEVER_TEST_CHECK(static_cast<double>(lever::log10(real(1000))) == 3.0);
    LEVER_TEST_CHECK(static_cast<double>(lever::pow(real(8), 1/3_q)) == 2.0);
    LEVER_TEST_CHECK(static_cast<double>(lever::atan2(real(1), real(1)) * 4) == lever::numbers::pi_v<double>);
    LEVER_TEST_CHECK(static_cast<double>(lever::atan2(real(0), real(-1))) == lever::numbers::pi_v<double>);
    // On exact numbers: a real (ℚ is not closed under exp).
    LEVER_TEST_CHECK(static_cast<double>(lever::exp(lever::rational(1, 2))) == lever::exp(0.5));
    LEVER_TEST_CHECK(static_cast<double>(lever::log(lever::integer(10))) == lever::log(10.0));
}

void domains() {
    real const two = 2;
    real const root = sqrt(two);
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return static_cast<double>(lever::log(real(0))); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return static_cast<double>(lever::log(real(-1))); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return static_cast<double>(lever::atan2(real(0), real(0))); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return static_cast<double>(lever::pow(real(-1), 1/2_q)); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return static_cast<double>(lever::pow(real(0), real(-1))); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return static_cast<double>(lever::asin(real(2))); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return static_cast<double>(lever::acos(real(-3))); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return static_cast<double>(lever::acosh(1/2_q)); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return static_cast<double>(lever::atanh(real(1))); }));
    LEVER_TEST_CHECK(throws<lever::outside_domain>([] { return static_cast<double>(lever::atanh(real(-2))); }));
    // At the edge of the domain without proof: lever::undecidable.
    LEVER_TEST_CHECK(throws<lever::undecidable>([&] { return static_cast<double>(lever::asin(root * root / 2)); }));
    LEVER_TEST_CHECK(throws<lever::undecidable>([&] { return static_cast<double>(lever::atanh(root * root / 2)); }));
    LEVER_TEST_CHECK(throws<lever::undecidable>([&] { return static_cast<double>(lever::log(root * root - 2)); }));
    LEVER_TEST_CHECK(
        throws<lever::undecidable>([&] { return static_cast<double>(lever::atan2(root * root - 2, real(-1))); }));
    LEVER_TEST_CHECK(
        throws<lever::undecidable>([] { return static_cast<double>(lever::tan(lever::numbers::pi_v<real> / 2)); }));
}

} // namespace

int main() {
    references();
    large_arguments();
    exact_values();
    domains();
    return LEVER_TEST_RESULT();
}
