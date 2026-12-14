// The accurate phase of correct rounding (Ziv's method), in multiprecision fixed point
// (<lever/notions/floating_point_arithmetic/detail/fixed_point.hpp>): the value is enclosed in [v − E, v + E] with a rigorous bound E;
// when both bounds round alike, that is the correct rounding (rounding is monotonic, and the value
// of exp, log, sin… at a floating-point number other than the exact cases is never a midpoint:
// Lindemann–Weierstrass); otherwise the precision grows (L = 2, 4, 6, 12, 16 words, up to 1008
// fraction bits; the known worst cases of exp need about 120).
//
// Error bounds are counted in units u = 2^−F, each truncating operation adding at most u.
//
// exp(x) = 2^k exp(r), k = floor(x / ln 2), r = x − k ln 2 in [0, ln 2); exp(r) by Taylor's series in
// r' = r / 2^8, then 8 squarings:
//   r:          x truncated (u) + k ln 2 (|k| ≤ 1100 times ln 2 truncated: ≤ 1100 u) ≤ 1101 u;
//   r':         ≤ 1101 u / 256 + u ≤ 6 u;
//   series:     N terms (N ≤ F/8 + 2 ≤ 128 for F ≤ 1008), two truncations each, the rest ≤ 2 u once a
//               term is zero: ≤ (2N + 4) u ≤ 400 u; exp'(r') ≤ 1.003 times the error of r': ≤ 7 u;
//               e₀ ≤ 407 u (value in [1, 1.003]);
//   squarings:  relative error ρ_{i+1} ≤ 2 ρ_i + ρ_i² + u, so after 8 of them
//               ρ ≤ 2^8 · 1.01 · 407 u + 2^9 u ≤ 2^17 u; the value is below 2, so E ≤ 2^18 u.
// The bound used is E = 2^19 u (a margin of 2).
//
// Every function returns the bit pattern of its result in the format T, without the
// environment check (the public functions make it).
#pragma once

#include <lever/notions/elementary_functions/detail/exponential_tables.hpp>
#include <lever/notions/elementary_functions/detail/trigonometric_tables.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/floating_point_arithmetic/detail/fixed_point.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>
#include <lever/notions/floating_point_arithmetic/rounding.hpp>

#include <bit>
#include <cstdint>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::elementary_functions::detail::accurate {
namespace bigint = big_integers;
namespace fpa = floating_point_arithmetic;

using fpa::detail::add;
using fpa::detail::compare_magnitude;
using fpa::detail::divide;
using fpa::detail::fixed;
using fpa::detail::from_double;
using fpa::detail::from_integer;
using fpa::detail::multiply;
using fpa::detail::shift_left;
using fpa::detail::shift_right;
using fpa::detail::subtract;
using fpa::detail::units;

// The sign bit of the format T, in a 64-bit word.
template <class T>
inline constexpr std::uint64_t sign_bit = std::uint64_t{1} << (sizeof(T) * 8 - 1);

// 2^n exactly, |n| ≤ 1000.
constexpr double power_of_two_exact(int n) noexcept {
    return std::bit_cast<double>(static_cast<std::uint64_t>(n + 1023) << 52);
}

// x · 2^n exactly (a normal result), any n: by steps of 2^±1000.
constexpr double scale_exact(double x, int n) noexcept {
    while (n > 1000) {
        x *= power_of_two_exact(1000);
        n -= 1000;
    }
    while (n < -1000) {
        x *= power_of_two_exact(-1000);
        n += 1000;
    }
    return x * power_of_two_exact(n);
}

// A constant c = whole + Σ w_i 2^(−64 (i + 1)) (16 words) as a fixed-point number: the words
// shifted by 16 bits (W = c · 2^F, F = 64 L − 16).
template <int L>
constexpr fixed<L> from_words(std::int64_t whole, std::uint64_t const (&w)[16]) noexcept {
    static_assert(L <= 16, "the constants hold 16 words (1024 bits)");
    fixed<L> r = from_integer<L>(whole);
    for (int i = 0; i < L; ++i) {
        r.w[i] |= (i == 0 ? 0u : w[i - 1] << 48) | (w[i] >> 16);
    }
    return r;
}

template <int L>
constexpr fixed<L> ln2() noexcept {
    return from_words<L>(0, ln2_words);
}

template <int L>
constexpr fixed<L> ln10() noexcept {
    return from_words<L>(2, ln10_words);
}

template <int L>
constexpr fixed<L> half_pi() noexcept {
    return from_words<L>(1, half_pi_words);
}

// exp(r) for r in [0, ln 2) (the error of r is counted in the bound above).
template <int L>
constexpr fixed<L> exp_kernel(fixed<L> const& r) noexcept {
    constexpr int squarings = 8;
    fixed<L> const small = shift_right(r, squarings);
    fixed<L> term = from_integer<L>(1), series = term;
    for (std::uint64_t n = 1; !term.is_zero(); ++n) {
        term = divide(multiply(term, small), n);
        series = add(series, term);
    }
    for (int i = 0; i < squarings; ++i) {
        series = multiply(series, series);
    }
    return series;
}

inline constexpr std::uint64_t error_units = std::uint64_t{1} << 19;

// A decided result (the bit pattern in T, in the low bits) or not.
struct decision {
    bool decided;
    std::uint64_t bits;
};

// v ± e rounded to T (e a bound in fixed point, the value v · 2^E); decided when they coincide.
template <class T, int L>
constexpr decision decide_by(fixed<L> const& v, fixed<L> const& e, int E) noexcept {
    fixed<L> low = subtract(v, e);
    if (low.negative) {
        low = fixed<L>{};
    }
    std::uint64_t const a = fpa::detail::round_nearest<T>(low, E);
    std::uint64_t const b = fpa::detail::round_nearest<T>(add(v, e), E);
    return {a == b, a};
}

// v ± error units (2^−F).
template <class T, int L>
constexpr decision decide(fixed<L> const& v, std::uint64_t error, int E) noexcept {
    return decide_by<T>(v, units<L>(error), E);
}

// The sign of the result set on a decision: a negative value that rounds to zero gives −0 (IEEE
// 754: the sign of an inexact zero result is the sign of the exact value).
template <class T>
constexpr decision with_sign(decision d, bool negative) noexcept {
    if (negative) {
        d.bits |= sign_bit<T>;
    }
    return d;
}

// The magnitude M · 2^−53 of a double a > 0 in fixed point (exact), and its exponent q: a = M · 2^(q + 53),
// with M in [1/2, 1) (subnormals normalized).
template <int L>
constexpr fixed<L> normalized_significand(double a, int& q) noexcept {
    std::uint64_t const b = std::bit_cast<std::uint64_t>(a);
    int const biased = static_cast<int>(b >> 52);
    std::uint64_t m = b & ((std::uint64_t{1} << 52) - 1);
    if (biased != 0) {
        m |= std::uint64_t{1} << 52;
    }
    q = biased == 0 ? -1074 : biased - 1075;
    if (biased == 0) {
        int const lead = std::countl_zero(m) - 11;
        m <<= lead;
        q -= lead;
    }
    fixed<L> M;
    M.w[0] = m >> 5; // m · 2^−53 · 2^F: bit 48 − 53 = −5
    M.w[1] = m << 59;
    return M;
}

// ---- Exponentials -------------------------------------------------------------------------------

// x = k ln 2 + r, k = floor(x / ln 2), r in [0, ln 2).
template <int L>
constexpr fixed<L> reduce(fixed<L> const& X, double estimate, std::int64_t& k) noexcept {
    fixed<L> const LN2 = ln2<L>();
    k = static_cast<std::int64_t>(estimate) - (estimate < 0 ? 1 : 0);
    for (;;) {
        fixed<L> kl = multiply(from_integer<L>(k < 0 ? -k : k), LN2);
        kl.negative = k < 0 && !kl.is_zero();
        fixed<L> const r = subtract(X, kl);
        if (r.negative) {
            --k;
        } else if (compare_magnitude(r, LN2) >= 0) {
            ++k;
        } else {
            return r;
        }
    }
}

// exp(x) in T, x finite where the result is neither certainly +∞ nor certainly +0.
template <class T, int L>
constexpr decision exp_at(double x) noexcept {
    std::int64_t k = 0;
    fixed<L> const r = reduce<L>(from_double<L>(x), x * 1.4426950408889634, k);
    return decide<T>(exp_kernel(r), error_units, static_cast<int>(k));
}

// 2^x = 2^k 2^f, k = floor(x), f = x − k in [0, 1) exact (truncated at u), r = f ln 2.
template <class T, int L>
constexpr decision exp2_at(double x) noexcept {
    auto k = static_cast<std::int64_t>(x); // toward zero, |x| < 1100
    if (x < static_cast<double>(k)) {
        --k;
    }
    fixed<L> const f = subtract(from_double<L>(x), from_integer<L>(k));
    return decide<T>(exp_kernel(multiply(f, ln2<L>())), error_units, static_cast<int>(k));
}

// e^x − 1. |x| < 2^−4: x · g(x), g(x) = Σ x^n/(n+1)!, relatively; otherwise 2^k exp(r) − 1.
template <class T, int L>
constexpr decision expm1_at(double x) noexcept {
    bool const negative = x < 0;
    double const a = negative ? -x : x;
    if (a < 0x1p-4) {
        // g by its series (the sign of x): t_n = t_{n−1} x/(n+1), two truncations per term, at most
        // F/4 + 2 terms: error ≤ (F/2 + 8) u ≤ 800 u.
        fixed<L> const X = from_double<L>(x);
        fixed<L> term = from_integer<L>(1), g = term;
        for (std::uint64_t n = 1; !term.is_zero(); ++n) {
            term = divide(multiply(term, X), n + 1);
            g = add(g, term);
        }
        int q = 0;
        fixed<L> const M = normalized_significand<L>(a, q);
        fixed<L> const p = multiply(g, M); // g < 1.04, M < 1: error ≤ 801 u
        return with_sign<T>(decide<T>(p, 1024, q + 53), negative);
    }
    std::int64_t k = 0;
    fixed<L> const y = exp_kernel(reduce<L>(from_double<L>(x), x * 1.4426950408889634, k));
    if (!negative) {
        // (y − 2^−k) 2^k; 2^−k exact while k < F, negligible (< u) beyond.
        fixed<L> const d = k < fixed<L>::fraction_bits ? subtract(y, shift_right(from_integer<L>(1), static_cast<int>(k))) : y;
        return decide<T>(d, error_units + 1, static_cast<int>(k));
    }
    // 1 − 2^k y, k < 0, a value in (0, 1), made negative.
    fixed<L> const d = subtract(from_integer<L>(1), shift_right(y, static_cast<int>(-k)));
    return with_sign<T>(decide<T>(d, error_units + 1, 0), true);
}

// ---- Logarithms ----------------------------------------------------------------------------------
//
// 1 + x = 2^e m, m in [0.68, 1.46) (e read on fl(1 + x)), m exact in fixed point within u;
// log(1 + x) = e ln 2 + 2 atanh(s), s = (m − 1)/(m + 1), |s| < 0.19: the series of atanh, terms
// s^(2n+1)/(2n+1), at most F/4 terms of two truncations: error ≤ (F/2 + 4) u, doubled, plus s (u)
// and e ln 2 (≤ 1076 u): ≤ (F + 1090) u ≤ 2100 u (F ≤ 1008). Near 0 (|1 + x − 1| < 2^−4 with
// e = 0), relatively: log(1 + t) = t h(t), h(t) = Σ (−t)^n/(n+1), error of h ≤ (F/2 + 8) u. log2
// and log10: a division by ln 2 or ln 10 (one u more, and the error divided by 0.69 at most).

enum class log_base { e, two, ten };

template <log_base Base, int L>
constexpr fixed<L> to_base(fixed<L> const& v) noexcept {
    if constexpr (Base == log_base::two) {
        return divide(v, ln2<L>());
    } else if constexpr (Base == log_base::ten) {
        return divide(v, ln10<L>());
    } else {
        return v;
    }
}

// h(t) = Σ (−t)^n/(n+1) for |t| < 2^−4.
template <int L>
constexpr fixed<L> log_ratio(fixed<L> const& t) noexcept {
    fixed<L> power = from_integer<L>(1), h = power;
    for (std::uint64_t n = 1; !power.is_zero(); ++n) {
        power = fpa::detail::negated(multiply(power, t)); // (−t)^n
        h = add(h, divide(power, n + 1));
    }
    return h;
}

// 2 atanh((m − 1)/(m + 1)) = log m.
template <int L>
constexpr fixed<L> log_of_significand(fixed<L> const& m) noexcept {
    fixed<L> const one = from_integer<L>(1);
    fixed<L> const s = divide(subtract(m, one), add(m, one));
    fixed<L> const s2 = multiply(s, s);
    fixed<L> power = s, series = s;
    for (std::uint64_t n = 1; !power.is_zero(); ++n) {
        power = multiply(power, s2);
        series = add(series, divide(power, 2 * n + 1));
    }
    return add(series, series);
}

// e with 1 + x (one_plus) or x = 2^e m, m in about [√2/2, √2), read on the double whole = fl(·).
constexpr int log_exponent(double whole) noexcept {
    int bias = 0;
    if (whole < 0x1p-1022) { // subnormal: · 2^64, exact
        whole *= 0x1p64;
        bias = 64;
    }
    std::uint64_t const wb = std::bit_cast<std::uint64_t>(whole);
    int e = static_cast<int>(wb >> 52) - 1023 - bias;
    if ((wb & ((std::uint64_t{1} << 52) - 1)) > 0x6'a09e'667f'3bcdu) { // significand > √2: m / 2
        ++e;
    }
    return e;
}

// log_Base(1 + x) (one_plus) or log_Base(x), for an argument > 0 finite and ≠ 1.
template <class T, log_base Base, int L>
constexpr decision log_at(double x, bool one_plus) noexcept {
    if (one_plus && x <= -0.5) { // 1 + x exact (Sterbenz)
        x = 1.0 + x;
        one_plus = false;
    }
    // m may leave [√2/2, √2) a little (the rounding of fl(1 + x)), without effect on the bounds.
    int const e = log_exponent(one_plus ? 1.0 + x : x);
    fixed<L> m;
    if (one_plus) { // x > −0.5: e ≥ −1
        m = add(from_double<L>(scale_exact(x, -e)), e >= 0 ? shift_right(from_integer<L>(1), e) : from_integer<L>(2));
    } else {
        m = from_double<L>(scale_exact(x, -e)); // exact
    }
    fixed<L> const one = from_integer<L>(1);
    fixed<L> const t = subtract(m, one);
    // Near 0, relatively (e = 0 and |t| < 2^−4): t h(t), t exact as a double.
    if (e == 0 && compare_magnitude(t, shift_right(one, 4)) < 0) {
        double const td = one_plus ? x : x - 1.0; // exact (Sterbenz for log)
        int q = 0;
        fixed<L> const M = normalized_significand<L>(td < 0 ? -td : td, q);
        fixed<L> const p = to_base<Base>(multiply(log_ratio(from_double<L>(td)), M));
        return with_sign<T>(decide<T>(p, 4096, q + 53), td < 0);
    }
    fixed<L> value = log_of_significand(m);
    if (e != 0) {
        fixed<L> el = multiply(from_integer<L>(e < 0 ? -e : e), ln2<L>());
        el.negative = e < 0;
        value = add(el, value);
    }
    value = to_base<Base>(value);
    bool const negative = value.negative;
    value.negative = false;
    return with_sign<T>(decide<T>(value, 8192, 0), negative);
}

template <class T, int L>
constexpr decision log_e_at(double x) noexcept {
    return log_at<T, log_base::e, L>(x, false);
}
template <class T, int L>
constexpr decision log2_at(double x) noexcept {
    return log_at<T, log_base::two, L>(x, false);
}
template <class T, int L>
constexpr decision log10_at(double x) noexcept {
    return log_at<T, log_base::ten, L>(x, false);
}
template <class T, int L>
constexpr decision log1p_at(double x) noexcept {
    return log_at<T, log_base::e, L>(x, true);
}

// ---- pow ------------------------------------------------------------------------------------------
//
// x^y = exp(a), a = y log x, x > 0 finite ≠ 1, y finite (|y| ≥ 2^−64), |a| ≤ 746 (the caller returns
// 0 or ∞ beyond). log x = V 2^G, V ≥ 0 (its sign apart), by the two ways of log_at: near 1 (e = 0,
// |t| < 2^−4), V = h(t) M relatively (t = M 2^G), error ≤ 513 u; otherwise V = |log x|, G = 0, error
// ≤ 2100 u. a = (M_y V) 2^T, T = q_y + 53 + G, M_y the significand of y (exact): |M_y V| ≥ 2^−5.1 and
// |a| < 2^9.6, so T ≤ 14; a left shift multiplies the error by 2^T, a right shift adds one unit.
// exp(a) = 2^k exp(r), r = a − k ln 2, error of r ≤ e_a + 1101 u; exp_kernel: relative error
// ≤ 1.01 e_r + 2^18 u, value < 2: E ≤ 3 e_r + 2^19 u.

template <class T, int L>
constexpr decision pow_at(double x, double y) noexcept {
    int const e = log_exponent(x);
    fixed<L> const m = from_double<L>(scale_exact(x, -e)); // exact
    fixed<L> const one = from_integer<L>(1);
    fixed<L> const t = subtract(m, one);
    fixed<L> V;
    int G = 0;
    std::uint64_t error_v = 0;
    bool log_negative = false;
    if (e == 0 && compare_magnitude(t, shift_right(one, 4)) < 0) {
        double const td = x - 1.0; // exact (Sterbenz)
        int q = 0;
        fixed<L> const M = normalized_significand<L>(td < 0 ? -td : td, q);
        V = multiply(log_ratio(from_double<L>(td)), M);
        G = q + 53;
        error_v = 513;
        log_negative = td < 0;
    } else {
        fixed<L> value = log_of_significand(m);
        if (e != 0) {
            fixed<L> el = multiply(from_integer<L>(e < 0 ? -e : e), ln2<L>());
            el.negative = e < 0;
            value = add(el, value);
        }
        log_negative = value.negative;
        value.negative = false;
        V = value;
        error_v = 2100;
    }

    // a = y log x.
    int qy = 0;
    fixed<L> P = multiply(normalized_significand<L>(y < 0 ? -y : y, qy), V);
    int const shift = qy + 53 + G;
    std::uint64_t error_a = 0;
    if (shift >= 0) {
        P = shift_left(P, shift);
        error_a = (error_v + 1) << shift;
    } else {
        P = -shift < fixed<L>::fraction_bits ? shift_right(P, -shift) : fixed<L>{};
        error_a = error_v + 2;
    }
    P.negative = (log_negative != (y < 0)) && !P.is_zero();

    // exp(a) = 2^k exp(r), k = floor(a / ln 2).
    std::int64_t k = 0;
    fixed<L> const r = reduce<L>(P, fpa::detail::approximate(P) * 1.4426950408889634, k);
    return decide<T>(exp_kernel(r), 3 * (error_a + 1101) + error_units, static_cast<int>(k));
}

// v = significand odd · 2^exponent, for v > 0 finite.
constexpr std::uint64_t odd_part(double v, int& exponent) noexcept {
    std::uint64_t const b = std::bit_cast<std::uint64_t>(v);
    int const biased = static_cast<int>(b >> 52);
    std::uint64_t m = b & ((std::uint64_t{1} << 52) - 1);
    if (biased != 0) {
        m |= std::uint64_t{1} << 52;
    }
    exponent = biased == 0 ? -1074 : biased - 1075;
    int const zeros = std::countr_zero(m);
    exponent += zeros;
    return m >> zeros;
}

// Is x^y exactly the midpoint of two numbers of T (x > 0 finite, y finite)? Then decided, with the
// pattern of the even neighbour (ties to even): the only case where Ziv's loop would not stop.
// x = m 2^e, y = Y 2^s (m, Y odd): x^y dyadic with an odd significand M needs y > 0 and m > 1; for
// s < 0, m must be an exact 2^−s-th power, so m^(2^−s) < 2^53 with m ≥ 3: s ≥ −5; M = m^y < 2^(p + 1)
// with m ≥ 3: y ≤ 35. A midpoint is M 2^f with f one step below the ulp of the value.
template <class T>
constexpr decision pow_midpoint(double x, double y) noexcept {
    if (!(y > 0) || y > 35) {
        return {false, 0};
    }
    int s = 0, e = 0;
    std::uint64_t const Y = odd_part(y, s);
    std::uint64_t m = odd_part(x, e);
    if (s < -5 || m == 1) {
        return {false, 0};
    }
    for (int i = 0; i < -s; ++i) { // the 2^−s-th root, exact or nothing
        if (e % 2 != 0) {
            return {false, 0};
        }
        std::uint64_t r = m, next = (m + 1) / 2; // integer square root (Newton)
        while (next < r) {
            r = next;
            next = (r + m / r) / 2;
        }
        if (r * r != m) {
            return {false, 0};
        }
        m = r;
        e /= 2;
    }
    constexpr int p = fpa::detail::precision<T>;
    constexpr int least = fpa::detail::min_exponent<T>;
    std::uint64_t const n = s > 0 ? Y << s : Y; // an integer exponent, ≤ 35
    constexpr std::uint64_t limit = std::uint64_t{1} << (p + 1);
    std::uint64_t M = 1;
    for (std::uint64_t i = 0; i < n; ++i) {
        auto const product = bigint::detail::multiply(M, m);
        if (product.high != 0 || product.low >= limit) {
            return {false, 0};
        }
        M = product.low;
    }
    int const f = e * static_cast<int>(n);
    int const width = std::bit_width(M); // M < 2^(p + 1)
    int const top = f + width - 1;       // 2^top ≤ M 2^f < 2^(top + 1)
    int const unit = top > least ? top - (p - 1) : least - (p - 1);
    if (f != unit - 1) {
        return {false, 0};
    }
    // The neighbours K 2^(f + 1), K = (M ± 1)/2: the even one, as a fixed-point number for the
    // (exact) rounding: K < 2^(p + 1) ≤ 2^54.
    std::uint64_t const low = (M - 1) / 2;
    std::uint64_t const K = low % 2 == 0 ? low : low + 1;
    fixed<2> V;
    V.w[0] = K >> 6; // K · 2^−54: bit 48 − 54 = −6
    V.w[1] = K << 58;
    return {true, fpa::detail::round_nearest<T>(V, f + 1 + 54)};
}

// ---- Trigonometric functions ----------------------------------------------------------------------
//
// x > 0: y = x · 2/π modulo 4 from a window of the bits of 2/π (a table of 2560 bits: the bits of
// weight ≥ 4 do not change the quadrant, those beyond the window weigh less than 2^−(F+7));
// k = round(y), r = (y − k) π/2, |r| ≤ π/4; error of r ≤ 4 u. sin r and cos r by Taylor's series
// (terms t_{n+1} = −t_n r²/((2n+2)(2n+3)), two truncations per term, at most F/3 terms):
// ≤ (F + 16) u. Near 0 (|x| < 2^−4), relatively: x · Σ (−x²)^n/(2n+1)!. The tiny values near the
// zeros (x close to k π/2) are decided by raising the precision (the absolute bound is large
// beside the value there).

// x · 2/π modulo 4, x > 0 finite, in fixed point (in [0, 4)).
template <int L>
constexpr fixed<L> times_two_over_pi(double x) noexcept {
    constexpr int F = fixed<L>::fraction_bits;
    std::uint64_t const b = std::bit_cast<std::uint64_t>(x);
    int const biased = static_cast<int>(b >> 52);
    std::uint64_t m = b & ((std::uint64_t{1} << 52) - 1);
    if (biased != 0) {
        m |= std::uint64_t{1} << 52;
    }
    int const q = biased == 0 ? -1074 : biased - 1075; // x = m 2^q
    // The bits of 2/π of rank i (2/π = Σ b_i 2^−i, i ≥ 1); the product m · b_i 2^(q − i); the ranks
    // kept are [first, last]: first = max(1, q − 1) (below: multiples of 4), last = q + F + 60.
    int const first = q - 1 > 1 ? q - 1 : 1;
    int const last = q + F + 60;
    // The window W = Σ_{i = first … last} b_i 2^(last − i), an integer, in words (the most
    // significant first).
    constexpr int window_words = (64 * L + 128) / 64 + 2;
    std::uint64_t w[window_words]{};
    for (int i = first; i <= last; ++i) {
        if (i > 64 * 40) {
            break; // beyond the table: 0
        }
        int const position = last - i; // the weight 2^position in W
        if (position >= 64 * window_words) {
            continue;
        }
        if (((two_over_pi_words[(i - 1) / 64] >> (63 - (i - 1) % 64)) & 1u) != 0) {
            w[window_words - 1 - position / 64] |= std::uint64_t{1} << (position % 64);
        }
    }
    // P = m · W, then y = P · 2^(q − last); F fraction bits and 2 integer bits are kept:
    // y mod 4 = (P >> (last − q − F)) mod 2^(F + 2), a shift of 60 bits.
    std::uint64_t p[window_words + 1]{};
    std::uint64_t carry = 0;
    for (int i = window_words - 1; i >= 0; --i) {
        auto const t = fpa::detail::multiply_add(w[i], m, carry, 0);
        p[i + 1] = t.low;
        carry = t.high;
    }
    p[0] = carry;
    int const drop = last - q - F; // 60
    fixed<L> y;
    // y.W = (P >> drop) mod 2^(F + 2): the L least significant words of P >> drop.
    for (int i = 0; i < L; ++i) {
        int const source_bit = drop + 64 * (L - 1 - i); // the bit of P at the bottom of word i of y
        int const word = window_words - source_bit / 64; // its index in p (most significant first)
        int const bit_shift = source_bit % 64;
        std::uint64_t v = word >= 0 && word <= window_words ? p[word] >> bit_shift : 0u;
        if (bit_shift != 0 && word - 1 >= 0) {
            v |= p[word - 1] << (64 - bit_shift);
        }
        y.w[i] = v;
    }
    y.w[0] &= (std::uint64_t{1} << (64 - fixed<L>::integer_bits + 2)) - 1; // modulo 4
    return y;
}

// r and the quadrant: x = k π/2 + r, |r| ≤ π/4.
template <int L>
constexpr fixed<L> reduce_trigonometric(double x, int& quadrant) noexcept {
    fixed<L> const y = times_two_over_pi<L>(x);
    // k = round(y): the integer part (2 bits) plus the first fraction bit.
    std::uint64_t const top = y.w[0] >> (64 - fixed<L>::integer_bits); // the integer part, < 4
    std::uint64_t const half = (y.w[0] >> (64 - fixed<L>::integer_bits - 1)) & 1u;
    quadrant = static_cast<int>((top + half) & 3u);
    fixed<L> const k = from_integer<L>(static_cast<std::int64_t>(top + half));
    return multiply(subtract(y, k), half_pi<L>());
}

// sin r and cos r, |r| ≤ π/4 + ε.
template <int L>
constexpr fixed<L> sine_series(fixed<L> const& r) noexcept {
    fixed<L> const r2 = multiply(r, r);
    fixed<L> term = r, series = r;
    for (std::uint64_t n = 1; !term.is_zero(); ++n) {
        term = fpa::detail::negated(divide(multiply(term, r2), (2 * n) * (2 * n + 1)));
        series = add(series, term);
    }
    return series;
}

template <int L>
constexpr fixed<L> cosine_series(fixed<L> const& r) noexcept {
    fixed<L> const r2 = multiply(r, r);
    fixed<L> term = from_integer<L>(1), series = term;
    for (std::uint64_t n = 1; !term.is_zero(); ++n) {
        term = fpa::detail::negated(divide(multiply(term, r2), (2 * n - 1) * (2 * n)));
        series = add(series, term);
    }
    return series;
}

// Σ (−a²)^n/(2n+1)!: sin a / a, for |a| < 2^−4.
template <int L>
constexpr fixed<L> sine_ratio(fixed<L> const& a) noexcept {
    fixed<L> const a2 = multiply(a, a);
    fixed<L> term = from_integer<L>(1), h = term;
    for (std::uint64_t n = 1; !term.is_zero(); ++n) {
        term = fpa::detail::negated(divide(multiply(term, a2), (2 * n) * (2 * n + 1)));
        h = add(h, term);
    }
    return h;
}

enum class trigonometric { sine, cosine, tangent };

// q / d in fixed point, d > 0 possibly tiny: d is first brought into [1/2, 1) (an exact shift), the
// quotient returned with its exponent; relative error of the quotient ≤ e_q / q + e_d / d + 2 u
// (absolute bounds e_q, e_d in units).
template <class T, int L>
constexpr decision decide_quotient(fixed<L> q, fixed<L> d, std::uint64_t error) noexcept {
    bool const negative = q.negative != d.negative;
    q.negative = false;
    d.negative = false;
    int shift = 0; // d · 2^shift in [1/2, 1)
    fixed<L> const half = shift_right(from_integer<L>(1), 1);
    while (compare_magnitude(d, half) < 0 && shift < fixed<L>::fraction_bits) {
        d = add(d, d);
        ++shift;
    }
    // Bound: |e_Q| ≤ (e_d 2^shift / d' + e_q / q) Q + 2 u, e = error u; bounded above in double
    // (values approximated from below on two words, a margin of 1 %), then in fixed point.
    double const dv = fpa::detail::approximate(d), qv = fpa::detail::approximate(q);
    if (dv <= 0 || qv <= 0) {
        return {false, 0};
    }
    fixed<L> const quotient = divide(q, d);
    double const bound_units = static_cast<double>(error) * (scale_exact(1.0, shift) / dv + 1.0 / qv) *
                                   (fpa::detail::approximate(quotient) + 0x1p-40) * 1.01 +
                               4.0;
    if (!(bound_units < 0x1p900)) {
        return {false, 0};
    }
    fixed<L> const e = add(from_double<L>(scale_exact(bound_units, -fixed<L>::fraction_bits)), units<L>(4));
    return with_sign<T>(decide_by<T>(quotient, e, shift), negative);
}

template <class T, trigonometric Function, int L>
constexpr decision trigonometric_at(double x) noexcept {
    bool const x_negative = x < 0;
    double const a = x_negative ? -x : x;
    constexpr std::uint64_t error = 8192;
    if constexpr (Function != trigonometric::cosine) {
        if (a < 0x1p-4) {
            // Relatively: sin a = a Σ (−a²)^n/(2n+1)!; tan a = sin a / cos a.
            fixed<L> const A = from_double<L>(a);
            int q = 0;
            fixed<L> const M = normalized_significand<L>(a, q);
            fixed<L> value = multiply(sine_ratio(A), M); // sin a / 2^(q + 53)
            if constexpr (Function == trigonometric::tangent) {
                value = divide(value, cosine_series(A));
            }
            return with_sign<T>(decide<T>(value, error, q + 53), x_negative);
        }
    }
    int quadrant = 0;
    fixed<L> const r = a <= 0x1.921fb54442d18p-1 ? from_double<L>(a) : reduce_trigonometric<L>(a, quadrant);
    bool const odd = (quadrant & 1) != 0;
    if constexpr (Function == trigonometric::tangent) {
        fixed<L> const s = sine_series(r), c = cosine_series(r);
        // tan = s/c (k even) or −c/s (k odd).
        decision d = odd ? decide_quotient<T>(c, s, error) : decide_quotient<T>(s, c, error);
        if (odd != x_negative) {
            d.bits ^= sign_bit<T>;
        }
        return d;
    } else {
        constexpr bool sine = Function == trigonometric::sine;
        fixed<L> v = sine != odd ? sine_series(r) : cosine_series(r);
        // sin(kπ/2 + r) = sin r, cos r, −sin r, −cos r; cos(kπ/2 + r) = cos r, −sin r, −cos r, sin r;
        // sin is odd, cos even.
        bool negative = sine ? (quadrant >= 2) != x_negative : (quadrant == 1 || quadrant == 2);
        if (v.negative) {
            negative = !negative;
            v.negative = false;
        }
        return with_sign<T>(decide<T>(v, error, 0), negative);
    }
}

template <class T, int L>
constexpr decision sin_at(double x) noexcept {
    return trigonometric_at<T, trigonometric::sine, L>(x);
}
template <class T, int L>
constexpr decision cos_at(double x) noexcept {
    return trigonometric_at<T, trigonometric::cosine, L>(x);
}
template <class T, int L>
constexpr decision tan_at(double x) noexcept {
    return trigonometric_at<T, trigonometric::tangent, L>(x);
}

// ---- atan, atan2 ----------------------------------------------------------------------------------
//
// atan(z), z > 0 in fixed point: z > 1 → π/2 − atan(1/z); t > tan(π/8) → π/4 + atan((t − 1)/(t + 1)),
// |u| < 0.18; the series Σ (−1)^n u^(2n+1)/(2n+1), two truncations per term, at most F/5 terms:
// error ≤ (2F/5 + 10) u. Small ratios relatively: atan z = z Σ (−z²)^n/(2n+1).

template <int L>
constexpr fixed<L> atan_series(fixed<L> const& u) noexcept {
    fixed<L> const u2 = multiply(u, u);
    fixed<L> power = u, series = u;
    for (std::uint64_t n = 1; !power.is_zero(); ++n) {
        power = fpa::detail::negated(multiply(power, u2));
        series = add(series, divide(power, 2 * n + 1));
    }
    return series;
}

// atan z, 0 ≤ z < 2^15.
template <int L>
constexpr fixed<L> atan_fixed(fixed<L> z) noexcept {
    fixed<L> const one = from_integer<L>(1);
    bool const invert = compare_magnitude(z, one) > 0;
    if (invert) {
        z = divide(one, z);
    }
    fixed<L> const tan_pi_8 = from_double<L>(0x1.a827999fcef32p-2);
    fixed<L> value;
    if (compare_magnitude(z, tan_pi_8) > 0) {
        value = add(shift_right(half_pi<L>(), 1), atan_series(divide(subtract(z, one), add(z, one))));
    } else {
        value = atan_series(z);
    }
    return invert ? subtract(half_pi<L>(), value) : value;
}

// atan(z) / z = Σ (−z²)^n/(2n+1), z small (|z| < 2^−3).
template <int L>
constexpr fixed<L> atan_ratio(fixed<L> const& z) noexcept {
    fixed<L> const z2 = multiply(z, z);
    fixed<L> power = from_integer<L>(1), h = power;
    for (std::uint64_t n = 1; !power.is_zero(); ++n) {
        power = fpa::detail::negated(multiply(power, z2));
        h = add(h, divide(power, 2 * n + 1));
    }
    return h;
}

template <class T, int L>
constexpr decision atan_at(double x) noexcept {
    bool const negative = x < 0;
    double const a = negative ? -x : x;
    int q = 0;
    fixed<L> const M = normalized_significand<L>(a, q); // a = M 2^(q + 53)
    if (a < 0x1p-4) {
        fixed<L> const h = atan_ratio(from_double<L>(a));
        return with_sign<T>(decide<T>(multiply(h, M), 8192, q + 53), negative);
    }
    fixed<L> z;
    if (a <= 1.0) {
        z = from_double<L>(a);
    } else {
        z = q + 53 < fixed<L>::fraction_bits ? shift_right(divide(from_integer<L>(1), M), q + 53) : fixed<L>{};
    }
    fixed<L> const value = a <= 1.0 ? atan_fixed(z) : subtract(half_pi<L>(), atan_fixed(z));
    return with_sign<T>(decide<T>(value, 8192, 0), negative);
}

// atan2(y, x), y and x finite and nonzero.
template <class T, int L>
constexpr decision atan2_at(double y, double x) noexcept {
    bool const y_negative = y < 0, x_negative = x < 0;
    int qy = 0, qx = 0;
    fixed<L> const My = normalized_significand<L>(y_negative ? -y : y, qy);
    fixed<L> const Mx = normalized_significand<L>(x_negative ? -x : x, qx);
    fixed<L> const Q = divide(My, Mx); // in (1/2, 2)
    int const D = qy - qx;              // |y/x| = Q 2^D
    fixed<L> const pi = add(half_pi<L>(), half_pi<L>());
    if (D <= -5) { // |y/x| < 2^−3: a small angle
        fixed<L> const z = -D < fixed<L>::fraction_bits ? shift_right(Q, -D) : fixed<L>{};
        fixed<L> const p = multiply(atan_ratio(z), Q); // atan(|y/x|) / 2^D
        if (!x_negative) {
            return with_sign<T>(decide<T>(p, 8192, D), y_negative);
        }
        fixed<L> const angle = subtract(pi, -D < fixed<L>::fraction_bits ? shift_right(p, -D) : fixed<L>{});
        return with_sign<T>(decide<T>(angle, 8192, 0), y_negative);
    }
    fixed<L> angle;
    if (D >= 5) { // |y/x| > 8: π/2 − atan(|x/y|)
        fixed<L> const v = D < fixed<L>::fraction_bits ? shift_right(divide(Mx, My), D) : fixed<L>{};
        angle = subtract(half_pi<L>(), atan_fixed(v));
    } else {
        fixed<L> z = Q;
        for (int i = 0; i < D; ++i) {
            z = add(z, z);
        }
        if (D < 0) {
            z = shift_right(z, -D);
        }
        angle = atan_fixed(z);
    }
    if (x_negative) {
        angle = subtract(pi, angle);
    }
    return with_sign<T>(decide<T>(angle, 8192, 0), y_negative);
}

// ---- Hyperbolic functions -------------------------------------------------------------------------
//
// a = |x| > 0. e^a = 2^k Y, k = floor(a / ln 2), Y = exp_kernel(r) in [1, 2) within E_Y = 2^19 u (the
// bound of exp_at); e^−a = 2^k W, W = 2^−2k / Y, within E_Y + 2 u (1/Y within E_Y/Y² + u, then a
// shift), or 0 within u when 2k ≥ F. Then sinh a = 2^(k−1) (Y − W), cosh a = 2^(k−1) (Y + W), tanh a =
// (Y − W)/(Y + W): Y ± W within 2 E_Y + 2 u. Y − W ≥ 2 sinh(2^−4) > 1/8 beyond 2^−4; below,
// relatively: sinh a = a Σ a^2n/(2n+1)!, tanh a = sinh a / cosh a with cosh a = Σ a^2n/(2n)!, each
// series within (F/2 + 8) u (two truncations per term, at most F/8 terms), 8192 u used as for sin.

// Σ a^2n/(2n+1)! (odd: sinh a / a) or Σ a^2n/(2n)! (cosh a), a small.
template <int L>
constexpr fixed<L> hyperbolic_series(fixed<L> const& a, bool odd) noexcept {
    fixed<L> const a2 = multiply(a, a);
    fixed<L> term = from_integer<L>(1), series = term;
    for (std::uint64_t n = 1; !term.is_zero(); ++n) {
        term = divide(multiply(term, a2), odd ? (2 * n) * (2 * n + 1) : (2 * n - 1) * (2 * n));
        series = add(series, term);
    }
    return series;
}

// Y and W above, and k.
template <int L>
constexpr void exponential_pair(double a, fixed<L>& Y, fixed<L>& W, std::int64_t& k) noexcept {
    Y = exp_kernel(reduce<L>(from_double<L>(a), a * 1.4426950408889634, k));
    W = 2 * k < fixed<L>::fraction_bits ? shift_right(divide(from_integer<L>(1), Y), static_cast<int>(2 * k)) : fixed<L>{};
}

inline constexpr std::uint64_t hyperbolic_error_units = 2 * error_units + 4;

enum class hyperbolic { sine, cosine, tangent };

template <class T, hyperbolic Function, int L>
constexpr decision hyperbolic_at(double x) noexcept {
    bool const negative = Function != hyperbolic::cosine && x < 0;
    double const a = x < 0 ? -x : x;
    if (Function != hyperbolic::cosine && a < 0x1p-4) {
        fixed<L> const A = from_double<L>(a);
        int q = 0;
        fixed<L> value = multiply(hyperbolic_series(A, true), normalized_significand<L>(a, q)); // / 2^(q + 53)
        if constexpr (Function == hyperbolic::tangent) {
            value = divide(value, hyperbolic_series(A, false));
        }
        return with_sign<T>(decide<T>(value, 8192, q + 53), negative);
    }
    fixed<L> Y, W;
    std::int64_t k = 0;
    exponential_pair<L>(a, Y, W, k);
    if constexpr (Function == hyperbolic::tangent) {
        return with_sign<T>(decide_quotient<T>(subtract(Y, W), add(Y, W), hyperbolic_error_units), negative);
    } else {
        fixed<L> const v = Function == hyperbolic::sine ? subtract(Y, W) : add(Y, W);
        return with_sign<T>(decide<T>(v, hyperbolic_error_units, static_cast<int>(k) - 1), negative);
    }
}

template <class T, int L>
constexpr decision sinh_at(double x) noexcept {
    return hyperbolic_at<T, hyperbolic::sine, L>(x);
}
template <class T, int L>
constexpr decision cosh_at(double x) noexcept {
    return hyperbolic_at<T, hyperbolic::cosine, L>(x);
}
template <class T, int L>
constexpr decision tanh_at(double x) noexcept {
    return hyperbolic_at<T, hyperbolic::tangent, L>(x);
}

// ---- Inverse hyperbolic functions -----------------------------------------------------------------
//
// asinh a = log(a + √(1 + a²)), acosh x = log(x + √(x² − 1)), atanh a = (log(1 + a) − log(1 − a))/2,
// with log v = e ln 2 + log m, v = 2^e m, m in [√2/2, √2) (log_positive: exact doublings, at most 15
// halvings of one unit each, the series of log_of_significand within (F + 10) u, e ln 2 within (|e| + 1)
// u: ≤ (F + 100) u for the |e| ≤ 60 met here), and √v by Newton's iteration (square_root: within
// 2 e_v + 2 u for v ≥ 1/16, e_v the error of v). Beyond 3/2 (2 for acosh), with b = 1/a exact to a unit:
// asinh a = log a + log(1 + √(1 + b²)), acosh x = log x + log(1 + √(1 − b²)), log a from the double
// (log_of_double: exact reduction, ≤ (F + 1100) u). Near 0 (near 1), relatively: asinh a = a G(a²),
// acosh(1 + t) = √(2t) G(t/2), atanh a = a Σ a^2n/(2n + 1), each series within (5F/8 + 8) u. Every
// bound is below 8192 u (F ≤ 1008), the one used.

// √v, v ≥ 1/16 below 2^14: s ← (s + v/s)/2 from the double estimate (53 bits), doubling the bits each
// step, one step more at the end.
template <int L>
constexpr fixed<L> square_root(fixed<L> const& v) noexcept {
    fixed<L> s = from_double<L>(fpa::detail::sqrt(fpa::detail::approximate(v)));
    for (int precision = 40; precision < fixed<L>::fraction_bits + 4; precision *= 2) {
        s = shift_right(add(s, divide(v, s)), 1);
    }
    return shift_right(add(s, divide(v, s)), 1);
}

// log v, v > 0.
template <int L>
constexpr fixed<L> log_positive(fixed<L> v) noexcept {
    fixed<L> const high = from_double<L>(0x1.6a09e667f3bcdp+0), low = from_double<L>(0x1.6a09e667f3bcdp-1);
    int e = 0;
    while (compare_magnitude(v, high) >= 0) {
        v = shift_right(v, 1);
        ++e;
    }
    while (compare_magnitude(v, low) < 0) {
        v = add(v, v);
        --e;
    }
    fixed<L> value = log_of_significand(v);
    if (e != 0) {
        fixed<L> el = multiply(from_integer<L>(e < 0 ? -e : e), ln2<L>());
        el.negative = e < 0;
        value = add(el, value);
    }
    return value;
}

// log x, x ≥ 1 a double (any magnitude): x = 2^e m exactly.
template <int L>
constexpr fixed<L> log_of_double(double x) noexcept {
    int const e = log_exponent(x);
    fixed<L> value = log_of_significand(from_double<L>(scale_exact(x, -e)));
    if (e != 0) {
        fixed<L> el = multiply(from_integer<L>(e < 0 ? -e : e), ln2<L>());
        el.negative = e < 0;
        value = add(el, value);
    }
    return value;
}

// G(y) = Σ (−1)^n (2n)!/(4^n n!² (2n + 1)) y^n, y small: the ratio of two terms is
// −y (2n − 1)²/((2n)(2n + 1)).
template <int L>
constexpr fixed<L> asinh_ratio(fixed<L> const& y) noexcept {
    fixed<L> term = from_integer<L>(1), series = term;
    for (std::int64_t n = 1; !term.is_zero(); ++n) {
        fixed<L> const odd = from_integer<L>(2 * n - 1);
        term = divide(multiply(multiply(term, y), odd), static_cast<std::uint64_t>(2 * n));
        term = fpa::detail::negated(divide(multiply(term, odd), static_cast<std::uint64_t>(2 * n + 1)));
        series = add(series, term);
    }
    return series;
}

// log(1 + √(1 ± b²)) + log a, a = M 2^(q + 53) ≥ 3/2 (b = 1/a): asinh (plus) and acosh (minus).
template <int L>
constexpr fixed<L> inverse_hyperbolic_far(double a, bool plus) noexcept {
    int q = 0;
    fixed<L> const M = normalized_significand<L>(a, q);
    fixed<L> const one = from_integer<L>(1);
    int const shift = q + 53; // ≥ 1
    fixed<L> const b = shift < fixed<L>::fraction_bits ? shift_right(divide(one, M), shift) : fixed<L>{};
    fixed<L> const b2 = multiply(b, b);
    fixed<L> const root = square_root(plus ? add(one, b2) : subtract(one, b2));
    return add(log_of_double<L>(a), log_positive(add(one, root)));
}

template <class T, int L>
constexpr decision asinh_at(double x) noexcept {
    bool const negative = x < 0;
    double const a = negative ? -x : x;
    if (a < 0x1p-4) {
        fixed<L> const A = from_double<L>(a);
        int q = 0;
        fixed<L> const M = normalized_significand<L>(a, q);
        return with_sign<T>(decide<T>(multiply(asinh_ratio(multiply(A, A)), M), 8192, q + 53), negative);
    }
    fixed<L> value;
    if (a < 1.5) {
        fixed<L> const A = from_double<L>(a), one = from_integer<L>(1);
        value = log_positive(add(A, square_root(add(one, multiply(A, A)))));
    } else {
        value = inverse_hyperbolic_far<L>(a, true);
    }
    return with_sign<T>(decide<T>(value, 8192, 0), negative);
}

// x > 1 finite.
template <class T, int L>
constexpr decision acosh_at(double x) noexcept {
    fixed<L> const one = from_integer<L>(1);
    if (x >= 2.0) {
        return decide<T>(inverse_hyperbolic_far<L>(x, false), 8192, 0);
    }
    double const t = x - 1.0; // exact (Sterbenz)
    fixed<L> const X = from_double<L>(x), difference = from_double<L>(t);
    if (t >= 0x1p-4) {
        return decide<T>(log_positive(add(X, square_root(multiply(difference, add(X, one))))), 8192, 0);
    }
    // √(2t) G(t/2), 2t = M 2^p (p = q + 54): √M 2^(p/2) or √(2M) 2^((p − 1)/2).
    int q = 0;
    fixed<L> const M = normalized_significand<L>(t, q);
    int const p = q + 54;
    bool const odd = (p % 2 + 2) % 2 != 0;
    fixed<L> const root = square_root(odd ? add(M, M) : M);
    fixed<L> const ratio = asinh_ratio(from_double<L>(0.5 * t));
    return decide<T>(multiply(root, ratio), 8192, odd ? (p - 1) / 2 : p / 2);
}

// 0 < |x| < 1.
template <class T, int L>
constexpr decision atanh_at(double x) noexcept {
    bool const negative = x < 0;
    double const a = negative ? -x : x;
    fixed<L> const A = from_double<L>(a);
    fixed<L> const one = from_integer<L>(1);
    if (a < 0x1p-4) {
        fixed<L> const y = multiply(A, A);
        fixed<L> power = one, h = one;
        for (std::uint64_t n = 1; !power.is_zero(); ++n) {
            power = multiply(power, y);
            h = add(h, divide(power, 2 * n + 1));
        }
        int q = 0;
        fixed<L> const M = normalized_significand<L>(a, q);
        return with_sign<T>(decide<T>(multiply(h, M), 8192, q + 53), negative);
    }
    fixed<L> const value = subtract(log_positive(add(one, A)), log_positive(subtract(one, A)));
    return with_sign<T>(decide<T>(value, 8192, -1), negative);
}

// ---- asin, acos -----------------------------------------------------------------------------------
//
// a = |x| in [2^−4, 1) (asin near 0 relatively: a G(−a²), the series of asinh with the signs of
// asin). The sides of the angle: a and s = √(1 − a²), s from (1 − a)(1 + a) within 4 u below a = 1/2;
// beyond, 1 − a = M 2^p exactly (Sterbenz) and s = √(M (1 + a)) 2^(p/2) (√(2 M (1 + a)) 2^((p − 1)/2)
// for an odd p), the root R within 4 u and the scale exact. The ratio of the smaller side to the
// larger, z in [0, 1], within 8 u (a division by a side ≥ 1/√2 doubles the error of the other, one
// more unit, the shift one more), and atan_fixed(z) within (2F/5 + 10) u more; then π/2 − or π − it:
// every bound below 8192 u.

// The ratio z in [0, 1] of the smaller side to the larger of the point (s, a), s = √(1 − a²), and
// whether a is the larger (the angle is then π/2 − atan z).
template <int L>
constexpr fixed<L> side_ratio(double a, bool& a_larger) noexcept {
    fixed<L> const one = from_integer<L>(1), A = from_double<L>(a);
    fixed<L> root;     // s = root 2^−h
    int h = 0;
    if (a <= 0.5) {
        root = square_root(multiply(subtract(one, A), add(one, A)));
    } else {
        int q = 0;
        fixed<L> const M = normalized_significand<L>(1.0 - a, q); // 1 − a exact: M 2^(q + 53)
        int const p = q + 53;
        fixed<L> const w = multiply(M, add(one, A));
        bool const odd = (p % 2 + 2) % 2 != 0;
        root = square_root(odd ? add(w, w) : w);
        h = odd ? (1 - p) / 2 : -p / 2;
    }
    a_larger = a > 0x1.6a09e667f3bccp-1; // a > s
    if (a_larger) {
        fixed<L> const z = divide(root, A);
        return h < fixed<L>::fraction_bits ? shift_right(z, h) : fixed<L>{};
    }
    return divide(A, h == 0 ? root : shift_right(root, h));
}

template <class T, int L>
constexpr decision asin_at(double x) noexcept {
    bool const negative = x < 0;
    double const a = negative ? -x : x;
    if (a < 0x1p-4) {
        fixed<L> const A = from_double<L>(a);
        int q = 0;
        fixed<L> const M = normalized_significand<L>(a, q);
        fixed<L> const ratio = asinh_ratio(fpa::detail::negated(multiply(A, A)));
        return with_sign<T>(decide<T>(multiply(ratio, M), 8192, q + 53), negative);
    }
    bool a_larger = false;
    fixed<L> const angle = atan_fixed(side_ratio<L>(a, a_larger));
    return with_sign<T>(decide<T>(a_larger ? subtract(half_pi<L>(), angle) : angle, 8192, 0), negative);
}

// −1 < x < 1.
template <class T, int L>
constexpr decision acos_at(double x) noexcept {
    double const a = x < 0 ? -x : x;
    fixed<L> angle;
    if (a < 0x1p-4) { // π/2 − asin x, asin x = x G(−x²)
        fixed<L> const X = from_double<L>(x);
        fixed<L> const arcsine = multiply(X, asinh_ratio(fpa::detail::negated(multiply(X, X))));
        return decide<T>(subtract(half_pi<L>(), arcsine), 8192, 0);
    }
    bool a_larger = false;
    fixed<L> const t = atan_fixed(side_ratio<L>(a, a_larger));
    angle = a_larger ? t : subtract(half_pi<L>(), t); // acos a
    if (x < 0) {
        angle = subtract(add(half_pi<L>(), half_pi<L>()), angle);
    }
    return decide<T>(angle, 8192, 0);
}

// ---- Ziv's loop: the precision raised until the decision -----------------------------------------

// The pattern of f's result in T, by f_at<T, L>(arguments…) for L = 2, 4, 6, 12, 16.
template <class T, class F>
constexpr fpa::detail::bits_of<T> ziv(F at) noexcept {
    decision d = at.template operator()<2>();
    if (!d.decided) {
        d = at.template operator()<4>();
    }
    if (!d.decided) {
        d = at.template operator()<6>();
    }
    if (!d.decided) {
        d = at.template operator()<12>();
    }
    if (!d.decided) {
        d = at.template operator()<16>();
    }
    return static_cast<fpa::detail::bits_of<T>>(d.bits);
}

template <class T>
constexpr fpa::detail::bits_of<T> exp(double x) noexcept {
    return ziv<T>([x]<int L>() { return exp_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> exp2(double x) noexcept {
    return ziv<T>([x]<int L>() { return exp2_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> expm1(double x) noexcept {
    return ziv<T>([x]<int L>() { return expm1_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> log(double x) noexcept {
    return ziv<T>([x]<int L>() { return log_e_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> log2(double x) noexcept {
    return ziv<T>([x]<int L>() { return log2_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> log10(double x) noexcept {
    return ziv<T>([x]<int L>() { return log10_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> log1p(double x) noexcept {
    return ziv<T>([x]<int L>() { return log1p_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> pow(double x, double y) noexcept {
    return ziv<T>([x, y]<int L>() { return pow_at<T, L>(x, y); });
}
template <class T>
constexpr fpa::detail::bits_of<T> sin(double x) noexcept {
    return ziv<T>([x]<int L>() { return sin_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> cos(double x) noexcept {
    return ziv<T>([x]<int L>() { return cos_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> tan(double x) noexcept {
    return ziv<T>([x]<int L>() { return tan_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> atan(double x) noexcept {
    return ziv<T>([x]<int L>() { return atan_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> atan2(double y, double x) noexcept {
    return ziv<T>([x, y]<int L>() { return atan2_at<T, L>(y, x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> sinh(double x) noexcept {
    return ziv<T>([x]<int L>() { return sinh_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> cosh(double x) noexcept {
    return ziv<T>([x]<int L>() { return cosh_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> tanh(double x) noexcept {
    return ziv<T>([x]<int L>() { return tanh_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> asinh(double x) noexcept {
    return ziv<T>([x]<int L>() { return asinh_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> acosh(double x) noexcept {
    return ziv<T>([x]<int L>() { return acosh_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> atanh(double x) noexcept {
    return ziv<T>([x]<int L>() { return atanh_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> asin(double x) noexcept {
    return ziv<T>([x]<int L>() { return asin_at<T, L>(x); });
}
template <class T>
constexpr fpa::detail::bits_of<T> acos(double x) noexcept {
    return ziv<T>([x]<int L>() { return acos_at<T, L>(x); });
}

} // namespace lever::elementary_functions::detail::accurate

LEVER_FPA_PROTECTED_END
