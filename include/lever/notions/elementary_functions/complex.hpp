// The elementary functions on complex numbers over double and float (design/decisions.md S45, S49, S53,
// S54, S56, S57): the argument and the modulus, correctly rounded; the exponential, the logarithm, the
// square root, the trigonometric and hyperbolic functions and their inverses (C's <complex> in full),
// asked for with lever::approximate, each part within its bound measured against mpmath.
//
//     lever::complex<double> const z{1.0, 1.0};
//     lever::arg(z);                              // π/4, correctly rounded (atan2)
//     lever::abs(z);                              // √2, correctly rounded
//     lever::exp(z, lever::approximate);          // e · (cos 1 + i sin 1)
//     lever::log(z, lever::approximate);          // ½ log 2 + i π/4
//     lever::sqrt(lever::Z{-4.0, 0.0}, lever::approximate);   // 2i
//
// Bounds (each part, in units in the last place of the exact value, measured against mpmath on the
// reference vectors, tests/complex/functions.cpp): exp 3 (5 when e^a overflows but the parts do not), log 3, sqrt 3; sin, cos, sinh, cosh 3 (5 beyond 709, as exp), tan and tanh 5, asin, acos,
// asinh and acosh 5, atan and atanh 3 (measured on 5 000 points: 1.8, 1.8, 1.8, 1.8 — 2.8 beyond 709 —,
// 3.1, 3.6, 2.9, 2.6, 3.3, 2.6, 1.8, 1.8). The untagged calls ask for the reference (correct rounding):
// arg and abs have it; for the others it does not exist yet, they are refused at compile time, by a
// deleted overload whose parameter names the rule (S27).
//
// Branch cuts and signed zeros: those of C's Annex G (G.6). log and sqrt are cut along the negative
// real axis, continuous with the side the sign of the imaginary zero names: log(−1 ± 0i) = ±πi,
// sqrt(−4 ± 0i) = ±2i; asin, acos and atanh along the real axis beyond ±1, acosh below 1, asinh and
// atan along the imaginary axis beyond ±i, likewise (asin(2 ± 0i) = π/2 ± 1.3169…i); atanh(±1 ± 0i) =
// ±∞ ± 0i (its poles). Exact cases: arg is atan2 (Annex F: atan2(±0, −1) = ±π); exp(a ± 0i) =
// e^a ± 0i; sqrt(a ± 0i) = √a ± 0i for a ≥ 0; log(0) = −∞ + i arg. Infinite parts follow Annex G for
// exp and sqrt (sqrt(x ± i∞) = +∞ ± i∞, even for a NaN x), the textbook formulas in IEEE arithmetic
// otherwise (NaN propagates).
//
// For every type of the protocol of complex numbers over double (<lever/notions/core/complex_number.hpp>:
// lever::complex<double> declares it), without including it: part of <lever/elementary_functions>, and
// lever::exp(z, lever::approximate) works with the headers of the two libraries, in any order (S53).
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/complex_number.hpp>
#include <lever/notions/elementary_functions/exponential.hpp>
#include <lever/notions/elementary_functions/hyperbolic.hpp>
#include <lever/notions/elementary_functions/trigonometric.hpp>
#include <lever/notions/floating_point_arithmetic/accumulator.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>
#include <lever/notions/floating_point_arithmetic/rounding.hpp>

#include <bit>
#include <concepts>
#include <limits>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever {

namespace detail::complex_functions {
namespace fpa = floating_point_arithmetic;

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

// The two parts of a complex result.
struct parts {
    double re, im;
};

// √(a + bi), the root of non-negative real part (the principal one), each part within 3 ulps; Kahan's
// formulation of the Annex G algorithm: t = √((|z| + |a|)/2), then b/(2t).
constexpr parts square_root(double a, double b) noexcept {
    if (is_infinite(b)) {
        return {infinity, b}; // Annex G: √(x ± i∞) = +∞ ± i∞, even for a NaN x
    }
    if (is_nan(a) || is_nan(b)) {
        if (a == infinity) return {a, b + b}; // +∞ + i NaN
        if (a == -infinity) return {b + b, copysign(infinity, b)}; // NaN ± i∞
        return {a + b, a + b};
    }
    if (is_infinite(a)) {
        return a > 0 ? parts{a, copysign(0.0, b)} : parts{0.0, copysign(infinity, b)};
    }
    if (is_zero(b)) {
        return a >= 0 ? parts{fpa::sqrt(a), b} : parts{0.0, copysign(fpa::sqrt(-a), b)};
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

// The sign of (2q + d)² − 4(a² + b²), exactly (the long accumulator: every term a product of doubles):
// the position of the square of the point q + d/2 against a² + b².
constexpr int compare_square(double q, double d, double a, double b) noexcept {
    fpa::detail::long_accumulator t;
    for (int i = 0; i < 4; ++i) { // 4q² + 4qd + d² − 4a² − 4b², without forming 4q (no overflow)
        t.add_product(q, q);
        t.add_product(q, d);
        t.add_product(-a, a);
        t.add_product(-b, b);
    }
    t.add_product(d, d);
    return t.sign();
}

// The fast phase of the modulus (Ziv): the larger part scaled into [1, 2) by 2^−k (exact; the smaller
// too, unless its square weighs less than 2^−2044 of the larger's), a² + b² in double-double (exact
// products, an exact sum then one rounding: 2^−105), its square root in double-double (2^−104): within
// 2^−102 relatively, the bound 2^−100. The result in T when the rounding test decides it; false near
// the subnormals and the overflow (|k| > 1000) and when undecided.
template <class T>
constexpr bool fast_modulus(double a, double b, T& out) noexcept {
    namespace ed = elementary_functions::detail;
    double const ax = absolute(a), ay = absolute(b);
    int const k = fpa::detail::exponent_of(ax > ay ? ax : ay);
    if (k < -1000 || k > 1000) {
        return false;
    }
    double const scale = two_to<double>(-k);
    double const as = unfused_mul(ax, scale), bs = unfused_mul(ay, scale);
    auto const [p, p_error] = ed::two_product(as, as);
    auto const [q, q_error] = ed::two_product(bs, bs);
    auto const [h, h_error] = ed::two_sum(p, q);
    auto const [r, r_low] = ed::square_root(ed::fast_two_sum(h, h_error + (p_error + q_error)));
    constexpr double bound = 0x1p-100;
    if constexpr (std::is_same_v<T, double>) {
        if (!ed::rounding_decided(r, r_low, bound)) {
            return false;
        }
        out = unfused_mul(r, two_to<double>(k)); // exact: a normal result
        return true;
    } else {
        if (k < -120 || k > 120) {
            return false;
        }
        double const margin = r * (bound + 0x1p-52); // the roundings of the two bounds in double
        float const low = ed::to_float(unfused_mul(r + (r_low - margin), two_to<double>(k)));
        float const high = ed::to_float(unfused_mul(r + (r_low + margin), two_to<double>(k)));
        if (std::bit_cast<std::uint32_t>(low) != std::bit_cast<std::uint32_t>(high)) {
            return false;
        }
        out = low;
        return true;
    }
}

// √(a² + b²) correctly rounded in T (double or float), a and b finite (T values): the fast phase; when it
// does not decide, a candidate within two ulps, then the midpoints q ± gap/2 compared exactly with
// a² + b²; a tie goes to the even neighbour (a Pythagorean hypotenuse may be a midpoint); beyond the
// largest finite value plus half its gap, +∞.
template <class T>
constexpr T correct_modulus(double a, double b) noexcept {
    if (is_zero(a) && is_zero(b)) {
        return T(0);
    }
    if (T fast{}; fast_modulus<T>(a, b, fast)) {
        return fast;
    }
    constexpr T largest = std::numeric_limits<T>::max(), least = std::numeric_limits<T>::denorm_min();
    // The candidate √s 2^k (s the scaled sum of squares), held within [least, largest]: no overflow.
    auto const [squares, k] = square_of_modulus(a, b);
    double const root = fpa::sqrt(squares);
    double estimate = 0;
    if (fpa::detail::exponent_of(root) + k > 1023) {
        // √s 2^k is beyond every double: the candidate is the largest value of T. Not the largest
        // double, which the conversion to float below would have to bring back from beyond its
        // range: the candidate would be the same, but MSVC's optimizer, under /O1, evaluates that
        // conversion of a constant ahead of time and reports an overflow in constant arithmetic
        // (C4756, an error with warnings as errors; issue #161, the cause found by measure).
        estimate = static_cast<double>(largest);
    } else {
        estimate = unfused_mul(root, two_to<double>(k));
    }
    // The candidate in T: by the library's conversion for float, which gives +∞ from the overflow
    // threshold on; by the built-in one for double, exact. Each is compiled for its type only.
    T q{};
    if constexpr (std::is_same_v<T, float>) {
        q = elementary_functions::detail::to_float(estimate);
    } else {
        q = static_cast<T>(estimate);
    }
    if (!(q <= largest)) {
        q = largest;
    }
    if (q < least) {
        q = least;
    }
    for (;;) {
        T const up = fpa::detail::next_up(q), down = fpa::detail::next_down(q);
        // The gap above the largest value is its own ulp (the overflow threshold is largest + ulp/2).
        double const gap_up = q == largest ? static_cast<double>(q) - static_cast<double>(down) : static_cast<double>(up) - static_cast<double>(q);
        double const gap_down = static_cast<double>(q) - static_cast<double>(down);
        int const above = compare_square(static_cast<double>(q), gap_up, a, b);    // (q + gap_up/2)² − s
        int const below = compare_square(static_cast<double>(q), -gap_down, a, b); // (q − gap_down/2)² − s
        if (above > 0 && below < 0) {
            return q;
        }
        bool const even = (std::bit_cast<std::conditional_t<std::is_same_v<T, float>, std::uint32_t, std::uint64_t>>(q) & 1u) == 0;
        if (above == 0) { // s is the square of the midpoint above: ties to even
            return q == largest ? std::numeric_limits<T>::infinity() : (even ? q : up);
        }
        if (below == 0) {
            return even ? q : down;
        }
        if (above < 0) {
            if (q == largest) {
                return std::numeric_limits<T>::infinity();
            }
            q = up;
        } else {
            q = down;
        }
    }
}

} // namespace detail::complex_functions

// arg z ∈ [−π, π], correctly rounded: atan2(b, a) (Annex F for the zeros and infinities).
template <complex_number_over<double> Z>
constexpr double arg(Z const& z) { return lever::atan2(z.imag(), z.real()); }

// |z| = √(a² + b²), correctly rounded (the reference, untagged; S57): +∞ when a part is infinite (even
// with a NaN), NaN when a part is NaN; over double and over float.
template <class Z>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
constexpr complex_parts_t<Z> abs(Z const& z) {
    using namespace detail::complex_functions;
    using T = complex_parts_t<Z>;
    floating_point_arithmetic::detail::require_subnormals();
    double const a = static_cast<double>(z.real()), b = static_cast<double>(z.imag());
    if (is_infinite(a) || is_infinite(b)) {
        return std::numeric_limits<T>::infinity();
    }
    if (is_nan(a) || is_nan(b)) {
        return static_cast<T>(z.real() + z.imag());
    }
    return correct_modulus<T>(a, b);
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
        floating_point_arithmetic::detail::long_accumulator t;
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
    auto const [re, im] = detail::complex_functions::square_root(z.real(), z.imag());
    return {re, im};
}

namespace detail::complex_functions {
namespace fpa = floating_point_arithmetic;

// The rounded value of a·b + c·d, the sum exact then rounded once (floating_point_arithmetic's long accumulator).
constexpr double dot(double a, double b, double c, double d) noexcept {
    fpa::detail::long_accumulator s;
    s.add_product(a, b);
    s.add_product(c, d);
    return s.rounded();
}

// sinh z = sinh a cos b + i cosh a sin b; beyond |a| = 709 (where cosh a may overflow while the parts
// do not), cosh a = |sinh a| = e^|a|/2 within 2^−2000: e^(|a|/2) twice.
constexpr parts hyperbolic_sine(double a, double b) noexcept {
    double const c = lever::cos(b), s = lever::sin(b);
    if (absolute(a) > 709.0 && is_finite(a)) {
        double const h = lever::exp(0.5 * absolute(a));
        double const re = unfused_mul(unfused_mul(h, c) * 0.5, h), im = unfused_mul(unfused_mul(h, s) * 0.5, h);
        return {a < 0 ? -re : re, im};
    }
    return {unfused_mul(lever::sinh(a), c), unfused_mul(lever::cosh(a), s)};
}

// cosh z = cosh a cos b + i sinh a sin b.
constexpr parts hyperbolic_cosine(double a, double b) noexcept {
    double const c = lever::cos(b), s = lever::sin(b);
    if (absolute(a) > 709.0 && is_finite(a)) {
        double const h = lever::exp(0.5 * absolute(a));
        double const re = unfused_mul(unfused_mul(h, c) * 0.5, h), im = unfused_mul(unfused_mul(h, s) * 0.5, h);
        return {re, a < 0 ? -im : im};
    }
    return {unfused_mul(lever::cosh(a), c), unfused_mul(lever::sinh(a), s)};
}

// tanh z, Kahan's formulation: t = tan b, β = 1 + t², s = sinh a, ρ = √(1 + s²) = cosh a;
// tanh z = (β ρ s + i t)/(1 + β s²). Beyond |a| = 22, ±1 + i 4 sin b cos b e^(−2|a|).
constexpr parts hyperbolic_tangent(double a, double b) noexcept {
    if (is_zero(b) && !is_nan(a)) {
        return {lever::tanh(a), b}; // tanh(a ± 0i) = tanh a ± 0i
    }
    if (absolute(a) > 22.0) {
        double const e = lever::exp(-2.0 * absolute(a));
        return {copysign(1.0, a), unfused_mul(unfused_mul(4.0 * lever::sin(b), lever::cos(b)), e)};
    }
    // 1 + β s² = 1 + s² + (t s)² and β s = s + (t s) t exactly (t s = p + e an exact product, |t s| <
    // 2^90), then rounded once.
    double const t = lever::tan(b), s = lever::sinh(a);
    double const rho = fpa::sqrt(dot(s, s, 1.0, 1.0));
    auto const [p, e] = fpa::detail::dekker_product(t, s);
    fpa::detail::long_accumulator d;
    d.add(1.0);
    d.add_product(s, s);
    d.add_product(p, p);
    d.add_product(2.0 * p, e);
    d.add_product(e, e);
    fpa::detail::long_accumulator n;
    n.add(s);
    n.add_product(p, t);
    n.add_product(e, t);
    double const denominator = d.rounded();
    return {unfused_mul(rho, n.rounded()) / denominator, t / denominator};
}

// asin z, Kahan's formulation: p = √(1 − z), q = √(1 + z) (the cuts and signed zeros of Annex G
// carried by the square roots), Re = atan2(a, Re(p q)), Im = asinh(Im(p̄ q)). Beyond |z| = 2^500,
// asin z = atan2(a, |b|) ± i log 2|z| within 2^−1000.
constexpr parts inverse_sine(double a, double b) noexcept {
    if (is_nan(a) || is_nan(b) || absolute(a) > 0x1p500 || absolute(b) > 0x1p500) {
        double const r = modulus(0.5 * a, 0.5 * b); // |z/2|: no overflow
        return {lever::atan2(a, absolute(b)), copysign(lever::log(r) + 2 * 0x1.62e42fefa39efp-1, b)};
    }
    parts const p = square_root(1.0 - a, -b);
    parts const q = square_root(1.0 + a, b);
    double const re = lever::atan2(a, dot(p.re, q.re, -p.im, q.im));
    double const im = lever::asinh(dot(p.re, q.im, -p.im, q.re));
    return {re, im};
}

// acos z: Re = 2 atan2(Re p, Re q), Im = asinh(Im(q̄ p)); beyond 2^500, atan2(|b|, a) ∓ i log 2|z|.
constexpr parts inverse_cosine(double a, double b) noexcept {
    if (is_nan(a) || is_nan(b) || absolute(a) > 0x1p500 || absolute(b) > 0x1p500) {
        double const r = modulus(0.5 * a, 0.5 * b);
        return {lever::atan2(absolute(b), a), -copysign(lever::log(r) + 2 * 0x1.62e42fefa39efp-1, b)};
    }
    parts const p = square_root(1.0 - a, -b);
    parts const q = square_root(1.0 + a, b);
    double const re = 2.0 * lever::atan2(p.re, q.re);
    double const im = lever::asinh(dot(q.re, p.im, -q.im, p.re));
    return {re, im};
}

// acosh z: p = √(z − 1), q = √(z + 1), Re = asinh(Re(p̄ q)), Im = 2 atan2(Im p, Re q); beyond 2^500,
// log 2|z| + i atan2(b, a).
constexpr parts inverse_hyperbolic_cosine(double a, double b) noexcept {
    if (is_nan(a) || is_nan(b) || absolute(a) > 0x1p500 || absolute(b) > 0x1p500) {
        double const r = modulus(0.5 * a, 0.5 * b);
        return {lever::log(r) + 2 * 0x1.62e42fefa39efp-1, lever::atan2(b, a)};
    }
    parts const p = square_root(a - 1.0, b);
    parts const q = square_root(a + 1.0, b);
    double const re = lever::asinh(dot(p.re, q.re, p.im, q.im));
    double const im = 2.0 * lever::atan2(p.im, q.re);
    return {re, im};
}

// atanh z = ±¼ log1p(4|a|/((1 − |a|)² + b²)) + i ½ atan2(2b, (1 − a)(1 + a) − b²) (the sign of a),
// both sums exact then rounded once (no cancellation near |z| = 1); beyond |z| = 2^500, Re 1/z + i ±π/2.
constexpr parts inverse_hyperbolic_tangent(double a, double b) noexcept {
    if (absolute(a) > 0x1p500 || absolute(b) > 0x1p500) {
        constexpr double s = 0x1p-600; // a/|z|², the parts scaled exactly
        double const as = unfused_mul(a, s), bs = unfused_mul(b, s);
        double const re = is_finite(a) && is_finite(b) ? unfused_mul(as / dot(as, as, bs, bs), s) : copysign(0.0, a);
        return {re, copysign(0x1.921fb54442d18p+0, b)};
    }
    if (is_nan(a) || is_nan(b)) {
        return {a + b, a + b};
    }
    // The real part is odd in a: computed at |a|, where 4|a|/d ≥ 0 (no cancellation in 1 + 4a/d).
    double const m = absolute(a);
    fpa::detail::long_accumulator d; // (1 − |a|)² + b² = 1 − 2|a| + a² + b²
    d.add(1.0);
    d.add_product(-2.0, m);
    d.add_product(m, m);
    d.add_product(b, b);
    fpa::detail::long_accumulator n; // (1 − a)(1 + a) − b² = 1 − a² − b²
    n.add(1.0);
    n.add_product(-a, a);
    n.add_product(-b, b);
    double const re = copysign(0.25 * lever::log1p(4.0 * m / d.rounded()), a);
    double const im = 0.5 * lever::atan2(2.0 * b, n.rounded());
    return {re, im};
}

} // namespace detail::complex_functions

// The trigonometric and hyperbolic functions and their inverses (C's Annex G, G.6): each part within
// its bound measured against mpmath (the top of this file). sin z = −i sinh(iz), cos z = cosh(iz),
// tan z = −i tanh(iz), asinh z = −i asin(iz), atan z = −i atanh(iz). Cuts: asin, acos and atanh along
// the real axis beyond ±1, acosh below 1, asinh and atan along the imaginary axis beyond ±i, each part
// continuous with the side the sign of a zero names (asin(2 ± 0i) = π/2 ± 1.3169…i).
template <complex_number_over<double> Z>
constexpr Z sinh(Z const& z, approximate_t) {
    auto const [re, im] = detail::complex_functions::hyperbolic_sine(z.real(), z.imag());
    return {re, im};
}
template <complex_number_over<double> Z>
constexpr Z cosh(Z const& z, approximate_t) {
    auto const [re, im] = detail::complex_functions::hyperbolic_cosine(z.real(), z.imag());
    return {re, im};
}
template <complex_number_over<double> Z>
constexpr Z tanh(Z const& z, approximate_t) {
    auto const [re, im] = detail::complex_functions::hyperbolic_tangent(z.real(), z.imag());
    return {re, im};
}
template <complex_number_over<double> Z>
constexpr Z sin(Z const& z, approximate_t) {
    auto const [re, im] = detail::complex_functions::hyperbolic_sine(-z.imag(), z.real()); // sinh(iz)
    return {im, -re};
}
template <complex_number_over<double> Z>
constexpr Z cos(Z const& z, approximate_t) {
    auto const [re, im] = detail::complex_functions::hyperbolic_cosine(-z.imag(), z.real());
    return {re, im};
}
template <complex_number_over<double> Z>
constexpr Z tan(Z const& z, approximate_t) {
    auto const [re, im] = detail::complex_functions::hyperbolic_tangent(-z.imag(), z.real());
    return {im, -re};
}
template <complex_number_over<double> Z>
constexpr Z asin(Z const& z, approximate_t) {
    auto const [re, im] = detail::complex_functions::inverse_sine(z.real(), z.imag());
    return {re, im};
}
template <complex_number_over<double> Z>
constexpr Z acos(Z const& z, approximate_t) {
    auto const [re, im] = detail::complex_functions::inverse_cosine(z.real(), z.imag());
    return {re, im};
}
template <complex_number_over<double> Z>
constexpr Z atan(Z const& z, approximate_t) {
    auto const [re, im] = detail::complex_functions::inverse_hyperbolic_tangent(-z.imag(), z.real()); // atanh(iz)
    return {im, -re};
}
template <complex_number_over<double> Z>
constexpr Z asinh(Z const& z, approximate_t) {
    auto const [re, im] = detail::complex_functions::inverse_sine(-z.imag(), z.real()); // asin(iz)
    return {im, -re};
}
template <complex_number_over<double> Z>
constexpr Z acosh(Z const& z, approximate_t) {
    auto const [re, im] = detail::complex_functions::inverse_hyperbolic_cosine(z.real(), z.imag());
    return {re, im};
}
template <complex_number_over<double> Z>
constexpr Z atanh(Z const& z, approximate_t) {
    auto const [re, im] = detail::complex_functions::inverse_hyperbolic_tangent(z.real(), z.imag());
    return {re, im};
}

// ---- Over float ------------------------------------------------------------------------------------
//
// The same functions on complex numbers over float (S56): computed over double, each part rounded once
// to float, so within 0.5 ulp of float plus the bound over double, measured in units of 2^−29 of an
// ulp of float — 1 ulp of float for every function, the angle term of pow included. arg is atan2 over
// float, correctly rounded.

namespace detail::complex_functions {

// A complex number over double of the protocol, for the computations of the overloads over float.
struct wide {
    using lever_complex_parts = double;
    constexpr wide(double r, double i) noexcept : re(r), im(i) {}
    constexpr double real() const noexcept { return re; }
    constexpr double imag() const noexcept { return im; }
    double re, im;
};

template <class Z>
constexpr wide widened(Z const& z) noexcept {
    return {static_cast<double>(z.real()), static_cast<double>(z.imag())};
}

template <class Z>
constexpr Z narrowed(wide const& w) noexcept {
    return Z(elementary_functions::detail::to_float(w.re), elementary_functions::detail::to_float(w.im));
}

} // namespace detail::complex_functions

template <complex_number_over<float> Z>
constexpr float arg(Z const& z) { return lever::atan2(z.imag(), z.real()); }

#define LEVER_COMPLEX_OVER_FLOAT(name)                                                                       \
    template <complex_number_over<float> Z>                                                                \
    constexpr Z name(Z const& z, approximate_t) {                                                          \
        return detail::complex_functions::narrowed<Z>(lever::name(detail::complex_functions::widened(z), approximate)); \
    }
LEVER_COMPLEX_OVER_FLOAT(exp)
LEVER_COMPLEX_OVER_FLOAT(log)
LEVER_COMPLEX_OVER_FLOAT(sqrt)
LEVER_COMPLEX_OVER_FLOAT(sin)
LEVER_COMPLEX_OVER_FLOAT(cos)
LEVER_COMPLEX_OVER_FLOAT(tan)
LEVER_COMPLEX_OVER_FLOAT(asin)
LEVER_COMPLEX_OVER_FLOAT(acos)
LEVER_COMPLEX_OVER_FLOAT(atan)
LEVER_COMPLEX_OVER_FLOAT(sinh)
LEVER_COMPLEX_OVER_FLOAT(cosh)
LEVER_COMPLEX_OVER_FLOAT(tanh)
LEVER_COMPLEX_OVER_FLOAT(asinh)
LEVER_COMPLEX_OVER_FLOAT(acosh)
LEVER_COMPLEX_OVER_FLOAT(atanh)
#undef LEVER_COMPLEX_OVER_FLOAT

// Without lever::approximate the reference is asked for, and none exists yet: refused, by a deleted
// overload whose parameter names the rule (design/decisions.md S27).
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
Z exp(Z const&) = delete;
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
Z log(Z const&) = delete;
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
Z sqrt(Z const&) = delete;
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
Z sin(Z const&) = delete;
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
Z cos(Z const&) = delete;
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
Z tan(Z const&) = delete;
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
Z asin(Z const&) = delete;
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
Z acos(Z const&) = delete;
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
Z atan(Z const&) = delete;
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
Z sinh(Z const&) = delete;
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
Z cosh(Z const&) = delete;
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
Z tanh(Z const&) = delete;
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
Z asinh(Z const&) = delete;
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
Z acosh(Z const&) = delete;
template <class Z, class complex_functions_have_no_correctly_rounded_version_yet_ask_for_lever_approximate = void>
    requires(complex_number_over<Z, double> || complex_number_over<Z, float>)
Z atanh(Z const&) = delete;

} // namespace lever

LEVER_FPA_PROTECTED_END
