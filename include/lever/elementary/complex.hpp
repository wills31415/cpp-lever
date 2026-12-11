// The elementary functions on complex numbers over double (design/decisions.md S45, S49, S53): the argument,
// correctly rounded; the modulus, the exponential, the logarithm and the square root, asked for with
// lever::approximate, each part within its bound measured against mpmath.
//
//     lever::complex<double> const z{1.0, 1.0};
//     lever::arg(z);                              // π/4, correctly rounded (atan2)
//     lever::abs(z, lever::approximate);          // √2
//     lever::exp(z, lever::approximate);          // e · (cos 1 + i sin 1)
//     lever::log(z, lever::approximate);          // ½ log 2 + i π/4
//     lever::sqrt(lever::Z{-4.0, 0.0}, lever::approximate);   // 2i
//
// Bounds (each part, in units in the last place of the exact value, measured against mpmath on the
// reference vectors, tests/complex/functions.cpp): abs 1.5, exp 3 (5 when e^a overflows but the parts
// do not), log 3, sqrt 3. The untagged calls ask for the reference (correct rounding), which does not
// exist yet: refused at compile time, by a deleted overload whose parameter names the rule (S27).
//
// Branch cuts and signed zeros: those of C's Annex G (G.6). log and sqrt are cut along the negative
// real axis, continuous with the side the sign of the imaginary zero names: log(−1 ± 0i) = ±πi,
// sqrt(−4 ± 0i) = ±2i. Exact cases: arg is atan2 (Annex F: atan2(±0, −1) = ±π); exp(a ± 0i) =
// e^a ± 0i; sqrt(a ± 0i) = √a ± 0i for a ≥ 0; log(0) = −∞ + i arg. Infinite parts follow Annex G for
// exp and sqrt (sqrt(x ± i∞) = +∞ ± i∞, even for a NaN x), the textbook formulas in IEEE arithmetic
// otherwise (NaN propagates).
//
// For every type of the protocol of complex numbers over double (<lever/core/complex_number.hpp>:
// lever::complex<double> declares it), without including it: part of <lever/elementary.hpp>, and
// lever::exp(z, lever::approximate) works with the headers of the two domains, in any order (S53).
#pragma once

#include <lever/core/approximate.hpp>
#include <lever/core/complex_number.hpp>
#include <lever/elementary/exponential.hpp>
#include <lever/elementary/trigonometric.hpp>
#include <lever/fpa/accumulator.hpp>
#include <lever/fpa/representation.hpp>
#include <lever/fpa/rounding.hpp>

#include <bit>
#include <concepts>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever {

namespace detail::complex_functions {

using fpa::detail::is_finite;
using fpa::detail::is_nan;
using fpa::detail::is_zero;
using fpa::detail::sign_bit;
using fpa::detail::two_to;
using fpa::detail::unfused_mul;

inline constexpr double infinity = std::bit_cast<double>(fpa::detail::infinity_bits<double>);

constexpr double absolute(double x) noexcept { return sign_bit(x) ? -x : x; }
constexpr double copysign(double x, double s) noexcept { return sign_bit(x) == sign_bit(s) ? x : -x; }
constexpr bool is_infinite(double x) noexcept { return !is_finite(x) && !is_nan(x); }

// a² + b², exactly computed and rounded once, of a and b scaled by 2^−k: the scale keeps the squares
// within the range of double (k = 600 for large parts, −600 for tiny ones, 0 otherwise).
struct scaled_square {
    double sum;
    int k;
};

constexpr scaled_square square_of_modulus(double a, double b) noexcept {
    double const m = absolute(a) > absolute(b) ? absolute(a) : absolute(b);
    int const k = m > 0x1p500 ? 600 : (m < 0x1p-500 && m != 0) ? -600 : 0;
    double const as = unfused_mul(a, two_to<double>(-k)), bs = unfused_mul(b, two_to<double>(-k));
    fpa::detail::long_accumulator s;
    s.add_product(as, as);
    s.add_product(bs, bs);
    return {s.rounded(), k};
}

// |z| for finite parts: √(a² + b²), the sum rounded once, the root correctly rounded, scaled back.
constexpr double modulus(double a, double b) noexcept {
    auto const [s, k] = square_of_modulus(a, b);
    return unfused_mul(fpa::sqrt(s), two_to<double>(k));
}

} // namespace detail::complex_functions

// arg z ∈ [−π, π], correctly rounded: atan2(b, a) (Annex F for the zeros and infinities).
template <complex_number_over<double> Z>
constexpr double arg(Z const& z) { return lever::atan2(z.imag(), z.real()); }

// |z|, within 1.5 ulps; +∞ when a part is infinite (even with a NaN), NaN when a part is NaN.
template <complex_number_over<double> Z>
constexpr double abs(Z const& z, approximate_t) {
    using namespace detail::complex_functions;
    double const a = z.real(), b = z.imag();
    if (is_infinite(a) || is_infinite(b)) {
        return infinity;
    }
    if (is_nan(a) || is_nan(b)) {
        return a + b;
    }
    return modulus(a, b);
}

// e^z = e^a (cos b + i sin b), each part within 3 ulps (5 when e^a overflows and the parts do not).
template <complex_number_over<double> Z>
constexpr Z exp(Z const& z, approximate_t) {
    using namespace detail::complex_functions;
    double const a = z.real(), b = z.imag();
    if (is_zero(b) && !is_nan(a)) {
        return {lever::exp(a), b}; // Annex G: exp(a ± 0i) = e^a ± 0i
    }
    if (!is_finite(a) || !is_finite(b)) {
        if (a == -infinity && is_finite(b)) {
            return {copysign(0.0, lever::cos(b)), copysign(0.0, lever::sin(b))}; // +0 cis b
        }
        double const e = lever::exp(a);
        return {unfused_mul(e, lever::cos(b)), unfused_mul(e, lever::sin(b))};
    }
    double const c = lever::cos(b), s = lever::sin(b);
    if (a > 709.0) { // e^a may overflow while e^a cos b does not: e^(a/2) twice
        double const h = lever::exp(0.5 * a);
        return {unfused_mul(unfused_mul(h, c), h), unfused_mul(unfused_mul(h, s), h)};
    }
    double const e = lever::exp(a);
    return {unfused_mul(e, c), unfused_mul(e, s)};
}

// log z = log |z| + i arg z, the real part within 3 ulps, the imaginary part correctly rounded.
// log(0) = −∞ + i arg 0; |z| = ∞ gives +∞.
template <complex_number_over<double> Z>
constexpr Z log(Z const& z, approximate_t) {
    using namespace detail::complex_functions;
    double const a = z.real(), b = z.imag();
    double const imaginary = lever::atan2(b, a);
    if (is_infinite(a) || is_infinite(b)) {
        return {infinity, imaginary};
    }
    if (is_nan(a) || is_nan(b)) {
        return {a + b, imaginary};
    }
    if (is_zero(a) && is_zero(b)) {
        return {-infinity, imaginary};
    }
    auto const [s, k] = square_of_modulus(a, b);
    if (k == 0 && s >= 0.5 && s <= 2.0) {
        // Near |z| = 1, log |z| = ½ log1p(a² + b² − 1), the argument exact then rounded once.
        fpa::detail::long_accumulator t;
        t.add_product(a, a);
        t.add_product(b, b);
        t.add(-1.0);
        return {0.5 * lever::log1p(t.rounded()), imaginary};
    }
    // ½ log(s) + k log 2, log 2 in two parts (its high part times k exact for |k| ≤ 600).
    constexpr double ln2_high = 0x1.62e42fefa3800p-1, ln2_low = 0x1.ef35793c76730p-45;
    double const kd = static_cast<double>(k);
    return {(0.5 * lever::log(s) + unfused_mul(kd, ln2_low)) + unfused_mul(kd, ln2_high), imaginary};
}

// √z, the root of non-negative real part (the principal one), each part within 3 ulps; Kahan's
// formulation of the Annex G algorithm: t = √((|z| + |a|)/2), then b/(2t).
template <complex_number_over<double> Z>
constexpr Z sqrt(Z const& z, approximate_t) {
    using namespace detail::complex_functions;
    double const a = z.real(), b = z.imag();
    if (is_infinite(b)) {
        return {infinity, b}; // Annex G: √(x ± i∞) = +∞ ± i∞, even for a NaN x
    }
    if (is_nan(a) || is_nan(b)) {
        if (a == infinity) return {a, b + b}; // +∞ + i NaN
        if (a == -infinity) return {b + b, copysign(infinity, b)}; // NaN ± i∞
        return {a + b, a + b};
    }
    if (is_infinite(a)) {
        return a > 0 ? Z{a, copysign(0.0, b)} : Z{0.0, copysign(infinity, b)};
    }
    if (is_zero(b)) {
        return a >= 0 ? Z{fpa::sqrt(a), b} : Z{0.0, copysign(fpa::sqrt(-a), b)};
    }
    // Scaled by 4^±j so that |z| + |a| neither overflows nor loses its last bits to the subnormals:
    // √(4^j z) = 2^j √z, each scaling exact.
    double const m = absolute(a) > absolute(b) ? absolute(a) : absolute(b);
    int const j = m > 0x1p1020 ? -1 : m < 0x1p-1000 ? 300 : 0;
    double const as = unfused_mul(a, two_to<double>(2 * j)), bs = unfused_mul(b, two_to<double>(2 * j));
    double const r = modulus(as, bs);
    double const t = fpa::sqrt(0.5 * (r + absolute(as)));
    double const other = absolute(bs) / (2.0 * t);
    double const back = two_to<double>(-j);
    if (a >= 0) {
        return {unfused_mul(t, back), copysign(unfused_mul(other, back), b)};
    }
    return {unfused_mul(other, back), copysign(unfused_mul(t, back), b)};
}

// Without lever::approximate the reference is asked for, and none exists yet: refused, by a deleted
// overload whose parameter names the rule (design/decisions.md S27).
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires complex_number_over<Z, double>
double abs(Z const&) = delete;
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires complex_number_over<Z, double>
Z exp(Z const&) = delete;
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires complex_number_over<Z, double>
Z log(Z const&) = delete;
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires complex_number_over<Z, double>
Z sqrt(Z const&) = delete;

} // namespace lever

LEVER_FPA_PROTECTED_END
