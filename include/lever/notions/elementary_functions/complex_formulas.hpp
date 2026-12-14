// The elementary functions on complex numbers whose parts have their own functions — certified
// numbers, computable reals (design/decisions.md S58): written once, by their formulas on the parts.
//
//     using Z = lever::complex<lever::real>;
//     Z const z{1, 2};
//     lever::exp(z);                    // e (cos 2 + i sin 2), exactly: each part read correctly rounded
//     lever::log(Z{-1, 0});             // iπ: the principal determination
//     lever::sqrt(lever::complex<lever::certified<double>>{-4, 0});   // enclosures of 0 and 2
//
// For every type of the protocol of complex numbers (<lever/notions/core/complex_number.hpp>) whose parts K
// are not floating-point and have exp, log, sin, cos, sinh, cosh, sqrt and atan2 of their own, found by
// argument-dependent lookup (lever::real with <lever/real>, lever::certified<F> with
// <lever/elementary_functions>): untagged, each part carrying K's guarantee — over reals, the exact value
// (a read is correctly rounded); over certified numbers, an enclosure of it (valid by the inclusion of
// interval arithmetic, not always the tightest: a variable that occurs twice widens it; tighter
// enclosures may come function by function).
//
//   abs z = √(a² + b²), arg z = atan2(b, a), exp z = e^a (cos b + i sin b),
//   log z = ½ log(a² + b²) + i atan2(b, a), √z (the principal root: Re ≥ 0, Im ≥ 0 on the negative
//   axis), sin, cos, tan, sinh, cosh, tanh by their real and imaginary parts (tan z = (sin 2a + i sinh 2b)/
//   (cos 2a + cosh 2b)), the inverses by their defining formulas (NIST Digital Library of Mathematical
//   Functions, §4.23(iv) and §4.37(iv)): asin z = −i ln(√(1 − z²) + iz), acos z = −i ln(z + i√(1 − z²)),
//   atan z = (i/2) ln((i + z)/(i − z)), asinh z = ln(z + √(z² + 1)), acosh z = ln(z + √(z + 1) √(z − 1)),
//   atanh z = ½ ln((1 + z)/(1 − z)); pow(z, w) = e^(w log z).
//
// Principal determination (S49: exact parts have no signed zero): Im log z ∈ ]−π, π], the cuts of the
// formulas above; on a cut itself, the value the formula gives (log(−1 + 0i) = iπ, √(−4 + 0i) = 2i).
// Domains: what the parts' functions decide — log 0 and the poles (atanh(±1), tan(π/2)) throw
// lever::outside_domain, an argument whose enclosure meets a cut or a pole lever::undecidable (over
// reals, when read).
#pragma once

#include <lever/notions/core/complex_number.hpp>

#include <concepts>
#include <type_traits>
#include <utility>

namespace lever {

namespace detail::complex_formulas {

// Parts with their own elementary functions (found by argument-dependent lookup), not floating-point.
template <class K>
concept analytic_parts = !std::floating_point<K> && std::constructible_from<K, int> && requires(K const x) {
    { exp(x) } -> std::same_as<K>;
    { log(x) } -> std::same_as<K>;
    { sin(x) } -> std::same_as<K>;
    { cos(x) } -> std::same_as<K>;
    { sinh(x) } -> std::same_as<K>;
    { cosh(x) } -> std::same_as<K>;
    { sqrt(x) } -> std::same_as<K>;
    { atan2(x, x) } -> std::same_as<K>;
    { x + x } -> std::convertible_to<K>;
    { x - x } -> std::convertible_to<K>;
    { x * x } -> std::convertible_to<K>;
    { x / x } -> std::convertible_to<K>;
    { -x } -> std::convertible_to<K>;
};

template <class Z>
concept analytic = complex_number<Z> && analytic_parts<complex_parts_t<Z>>;

// A three-valued (or two-valued) verdict proven true.
template <class B>
constexpr bool certainly(B const& b) {
    if constexpr (std::same_as<B, bool>) {
        return b;
    } else {
        return b.is_true();
    }
}

// Complex arithmetic on parts.
template <class K>
struct pair {
    K re, im;
};

template <class K>
pair<K> plus(pair<K> const& z, pair<K> const& w) {
    return {z.re + w.re, z.im + w.im};
}
template <class K>
pair<K> minus(pair<K> const& z, pair<K> const& w) {
    return {z.re - w.re, z.im - w.im};
}
template <class K>
pair<K> times(pair<K> const& z, pair<K> const& w) {
    return {z.re * w.re - z.im * w.im, z.re * w.im + z.im * w.re};
}
template <class K>
pair<K> divided(pair<K> const& z, pair<K> const& w) {
    K const n = w.re * w.re + w.im * w.im;
    return {(z.re * w.re + z.im * w.im) / n, (z.im * w.re - z.re * w.im) / n};
}
template <class K>
pair<K> times_i(pair<K> const& z) { // i z
    return {-z.im, z.re};
}
template <class K>
pair<K> constant(int re, int im) {
    return {K(re), K(im)};
}

template <class K>
pair<K> logarithm(pair<K> const& z) {
    return {log(z.re * z.re + z.im * z.im) / K(2), atan2(z.im, z.re)};
}

// The principal root: an exact zero imaginary part by the sign of the real part; otherwise the larger
// root first, √((r + |a|)/2), the other part from b over twice it (no cancellation of r and a).
template <class K>
pair<K> square_root(pair<K> const& z) {
    K const r = sqrt(z.re * z.re + z.im * z.im);
    if (certainly(z.im == K(0))) {
        if (certainly(z.re < K(0))) {
            return {K(0), sqrt(-z.re)};
        }
        if (certainly(z.re >= K(0))) {
            return {sqrt(z.re), K(0)};
        }
        return {sqrt((r + z.re) / K(2)), sqrt((r - z.re) / K(2))};
    }
    bool const negative_part = !certainly(z.re >= K(0));
    if (negative_part && (certainly(z.im > K(0)) || certainly(z.im < K(0)))) {
        K const t = sqrt((r - z.re) / K(2)); // |Im √z|
        K const im = certainly(z.im > K(0)) ? t : -t;
        return {(certainly(z.im > K(0)) ? z.im : -z.im) / (K(2) * t), im};
    }
    K const t = sqrt((r + z.re) / K(2));
    return {t, z.im / (K(2) * t)};
}

template <class K>
pair<K> exponential(pair<K> const& z) {
    K const e = exp(z.re);
    return {e * cos(z.im), e * sin(z.im)};
}

template <class Z>
pair<complex_parts_t<Z>> parts(Z const& z) {
    return {z.real(), z.imag()};
}

template <class Z, class K>
Z make(pair<K> const& p) {
    return Z(p.re, p.im);
}

} // namespace detail::complex_formulas

// |z| and arg z, of the parts' type.
template <detail::complex_formulas::analytic Z>
complex_parts_t<Z> abs(Z const& z) {
    using K = complex_parts_t<Z>;
    K const a = z.real(), b = z.imag();
    return sqrt(a * a + b * b);
}
template <detail::complex_formulas::analytic Z>
complex_parts_t<Z> arg(Z const& z) {
    return atan2(z.imag(), z.real());
}

template <detail::complex_formulas::analytic Z>
Z exp(Z const& z) {
    using namespace detail::complex_formulas;
    return make<Z>(exponential(parts(z)));
}
template <detail::complex_formulas::analytic Z>
Z log(Z const& z) {
    using namespace detail::complex_formulas;
    return make<Z>(logarithm(parts(z)));
}
template <detail::complex_formulas::analytic Z>
Z sqrt(Z const& z) {
    using namespace detail::complex_formulas;
    return make<Z>(square_root(parts(z)));
}

template <detail::complex_formulas::analytic Z>
Z sin(Z const& z) {
    complex_parts_t<Z> const a = z.real(), b = z.imag();
    return Z(sin(a) * cosh(b), cos(a) * sinh(b));
}
template <detail::complex_formulas::analytic Z>
Z cos(Z const& z) {
    complex_parts_t<Z> const a = z.real(), b = z.imag();
    return Z(cos(a) * cosh(b), -(sin(a) * sinh(b)));
}
template <detail::complex_formulas::analytic Z>
Z tan(Z const& z) {
    using K = complex_parts_t<Z>;
    K const a2 = K(2) * z.real(), b2 = K(2) * z.imag();
    K const d = cos(a2) + cosh(b2);
    return Z(sin(a2) / d, sinh(b2) / d);
}
template <detail::complex_formulas::analytic Z>
Z sinh(Z const& z) {
    complex_parts_t<Z> const a = z.real(), b = z.imag();
    return Z(sinh(a) * cos(b), cosh(a) * sin(b));
}
template <detail::complex_formulas::analytic Z>
Z cosh(Z const& z) {
    complex_parts_t<Z> const a = z.real(), b = z.imag();
    return Z(cosh(a) * cos(b), sinh(a) * sin(b));
}
template <detail::complex_formulas::analytic Z>
Z tanh(Z const& z) {
    using K = complex_parts_t<Z>;
    K const a2 = K(2) * z.real(), b2 = K(2) * z.imag();
    K const d = cosh(a2) + cos(b2);
    return Z(sinh(a2) / d, sin(b2) / d);
}

// The inverses, by their defining formulas (DLMF §4.23(iv), §4.37(iv)).
template <detail::complex_formulas::analytic Z>
Z asin(Z const& z) { // −i ln(√(1 − z²) + iz)
    using namespace detail::complex_formulas;
    using K = complex_parts_t<Z>;
    auto const w = parts(z);
    auto const l = logarithm(plus(square_root(minus(constant<K>(1, 0), times(w, w))), times_i(w)));
    return Z(l.im, -l.re);
}
template <detail::complex_formulas::analytic Z>
Z acos(Z const& z) { // −i ln(z + i √(1 − z²))
    using namespace detail::complex_formulas;
    using K = complex_parts_t<Z>;
    auto const w = parts(z);
    auto const l = logarithm(plus(w, times_i(square_root(minus(constant<K>(1, 0), times(w, w))))));
    return Z(l.im, -l.re);
}
template <detail::complex_formulas::analytic Z>
Z atan(Z const& z) { // (i/2) ln((i + z)/(i − z))
    using namespace detail::complex_formulas;
    using K = complex_parts_t<Z>;
    auto const w = parts(z);
    auto const l = logarithm(divided(plus(constant<K>(0, 1), w), minus(constant<K>(0, 1), w)));
    return Z(-l.im / K(2), l.re / K(2));
}
template <detail::complex_formulas::analytic Z>
Z asinh(Z const& z) { // ln(z + √(z² + 1))
    using namespace detail::complex_formulas;
    using K = complex_parts_t<Z>;
    auto const w = parts(z);
    return make<Z>(logarithm(plus(w, square_root(plus(times(w, w), constant<K>(1, 0))))));
}
template <detail::complex_formulas::analytic Z>
Z acosh(Z const& z) { // ln(z + √(z + 1) √(z − 1))
    using namespace detail::complex_formulas;
    using K = complex_parts_t<Z>;
    auto const w = parts(z);
    auto const root = times(square_root(plus(w, constant<K>(1, 0))), square_root(minus(w, constant<K>(1, 0))));
    return make<Z>(logarithm(plus(w, root)));
}
template <detail::complex_formulas::analytic Z>
Z atanh(Z const& z) { // ½ ln((1 + z)/(1 − z))
    using namespace detail::complex_formulas;
    using K = complex_parts_t<Z>;
    auto const w = parts(z);
    auto const l = logarithm(divided(plus(constant<K>(1, 0), w), minus(constant<K>(1, 0), w)));
    return Z(l.re / K(2), l.im / K(2));
}

// z^w = e^(w log z) (principal); z^x likewise for a part x.
template <detail::complex_formulas::analytic Z>
Z pow(Z const& z, Z const& w) {
    using namespace detail::complex_formulas;
    return make<Z>(exponential(times(parts(w), logarithm(parts(z)))));
}
template <detail::complex_formulas::analytic Z>
Z pow(Z const& z, complex_parts_t<Z> const& x) {
    using namespace detail::complex_formulas;
    using K = complex_parts_t<Z>;
    return make<Z>(exponential(times(pair<K>{x, K(0)}, logarithm(parts(z)))));
}

} // namespace lever
