// Trigonometric functions and their inverses, correctly rounded (design/decisions.md S13):
//
//   lever::sin(x)   lever::cos(x)   lever::tan(x)
//   lever::asin(x)  lever::acos(x)  lever::atan(x)   lever::atan2(y, x)
//
// Angles in radians. For float and double (binary32 and binary64), each returns f(x) rounded to
// nearest, ties to even: the correct rounding of IEEE 754-2019 §9.2, unique, hence the same bits on
// every compiler, platform and option set (charter R3), in constant evaluation too, for every finite
// argument, the largest included (exact argument reduction: Cody and Waite below 2^20, Payne and
// Hanek beyond). Other argument types are refused (no overload). Exceptional values follow IEEE 754
// §9.2.1 and Annex F of the C standard, and a NaN argument gives a NaN:
//   sin(±0) = ±0, tan(±0) = ±0, cos(±0) = 1; sin, cos and tan of ±∞ are NaN;
//   asin(±0) = ±0, asin(±1) = ±π/2 (rounded), acos(1) = +0, acos(−1) = π (rounded), asin and acos
//   of |x| > 1 are NaN (±∞ included);
//   atan(±0) = ±0, atan(±∞) = ±π/2 (rounded);
//   atan2(y, x) in [−π, π], the angle of the point (x, y): atan2(±0, −0) = ±π, atan2(±0, +0) = ±0,
//   atan2(±0, x < 0) = ±π, atan2(±0, x > 0) = ±0, atan2(y ≠ 0, ±0) = ±π/2, atan2(±y, −∞) = ±π,
//   atan2(±y, +∞) = ±0 (y finite > 0), atan2(±∞, x finite) = ±π/2, atan2(±∞, −∞) = ±3π/4,
//   atan2(±∞, +∞) = ±π/4 (the multiples of π rounded).
// Cost: a fast phase in double-double (tens of nanoseconds), decided by Ziv's rounding test except
// rarely, when the accurate phase in fixed point decides (microseconds). Wide contracts, noexcept;
// they refuse to run in an environment that flushes subnormals to zero
// (lever/notions/floating_point_arithmetic/environment.hpp). Floating-point exception flags are not part of the guarantee.
#pragma once

#include <lever/notions/big_integers/word.hpp>
#include <lever/notions/elementary_functions/detail/accurate.hpp>
#include <lever/notions/elementary_functions/detail/primitives.hpp>
#include <lever/notions/elementary_functions/detail/trigonometric_tables.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>

#include <bit>
#include <cstdint>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::elementary_functions::detail {
namespace bigint = big_integers;
namespace fpa = floating_point_arithmetic;

// ---- Reduction ------------------------------------------------------------------------------------
//
// x = (4n + quadrant) π/2 + r, |r| ≤ π/4 (within an epsilon), r in double-double, within 2^−70
// relatively even when r is tiny (some doubles have a remainder of barely 2^−61; the worst known is
// 6381956970095103 · 2^797).

struct trigonometric_reduction {
    int quadrant;
    double r_hi, r_lo;
};

// |x| < 2^20: Cody and Waite, π/2 in five pieces of 33 bits (within 2^−165): each k pio2_n is exact
// (|k| < 2^20, 20 + 33 bits), and the first three are subtracted exactly (two_sum); the last two, of
// the order of 2^−99 at most, weigh on the tail only.
constexpr trigonometric_reduction reduce_medium(double x) noexcept {
    constexpr double shift = 0x1.8p52;
    double const t = x * inv_pio2 + shift;
    auto const k = static_cast<std::int64_t>(bits(t) - bits(shift)); // round(2x/π)
    double const kd = t - shift;
    double const a = x - kd * pio2_1; // exact (Sterbenz)
    auto const [t2, e2] = two_sum(a, -fpa::detail::unfused_mul(kd, pio2_2)); // the inputs of exact sums
    auto const [t3, e3] = two_sum(t2, -fpa::detail::unfused_mul(kd, pio2_3));
    double const lo = (e2 + e3) - (kd * pio2_4 + kd * pio2_5);
    auto const [r_hi, r_lo] = two_sum(t3, lo);
    return {static_cast<int>(k & 3), r_hi, r_lo};
}

// 64 bits of 2/π from the bit `position`, in the sequence of its words preceded by a zero word.
constexpr std::uint64_t two_over_pi_chunk(int position) noexcept {
    auto const word = [](int i) { return i == 0 ? std::uint64_t{0} : two_over_pi_words[i - 1]; };
    int const index = position >> 6, offset = position & 63;
    if (offset == 0) {
        return word(index);
    }
    return (word(index) << offset) | (word(index + 1) >> (64 - offset));
}

// |x| ≥ 2^20: Payne and Hanek. x = m 2^e (m an integer of 53 bits); x · 2/π modulo 4 depends only
// on the bits of 2/π of rank ≥ e − 1 (the previous ones give multiples of 4). m is multiplied by a
// window of 256 bits of 2/π in integers: an exact product, the integer part (the quadrant) and the
// fraction (within 2^−254) exact, hence deterministic.
constexpr trigonometric_reduction reduce_large(double ax) noexcept { // ax ≥ 2^20, finite
    std::uint64_t const b = bits(ax);
    int const e = static_cast<int>(b >> 52) - 1075; // ax = m 2^e
    std::uint64_t const m = (b & 0x000f'ffff'ffff'ffffu) | 0x0010'0000'0000'0000u;

    // The window: the bits of rank e − 1 to e + 254 of 2/π (position e + 62 in the sequence preceded
    // by a zero word). x · 2/π ≡ m · W · 2^−254 (mod 4).
    int const position = e + 62;
    std::uint64_t const w0 = two_over_pi_chunk(position);
    std::uint64_t const w1 = two_over_pi_chunk(position + 64);
    std::uint64_t const w2 = two_over_pi_chunk(position + 128);
    std::uint64_t const w3 = two_over_pi_chunk(position + 192);

    auto product = bigint::detail::multiply(m, w3);
    std::uint64_t const l0 = product.low;
    product = fpa::detail::multiply_add(m, w2, product.high, 0);
    std::uint64_t l1 = product.low;
    product = fpa::detail::multiply_add(m, w1, product.high, 0);
    std::uint64_t l2 = product.low;
    product = fpa::detail::multiply_add(m, w0, product.high, 0);
    std::uint64_t l3 = product.low; // bits 192 … 255 (the rest: multiples of 4)

    int quadrant = static_cast<int>(l3 >> 62);
    l3 &= (std::uint64_t{1} << 62) - 1; // the fraction: 254 bits
    std::uint64_t l0f = l0;
    bool negative = false;
    if ((l3 >> 61) != 0) { // fraction ≥ 1/2: the next quadrant, a negative remainder
        ++quadrant;
        negative = true;
        // 2^254 − fraction, on four words.
        l0f = ~l0f + 1;
        std::uint64_t carry = l0f == 0 ? 1u : 0u;
        l1 = ~l1 + carry;
        carry = (carry != 0 && l1 == 0) ? 1u : 0u;
        l2 = ~l2 + carry;
        carry = (carry != 0 && l2 == 0) ? 1u : 0u;
        l3 = (~l3 + carry) & ((std::uint64_t{1} << 62) - 1);
    }

    // The fraction in double-double: the 106 bits after its leading 1.
    std::uint64_t const limbs[4] = {l3, l2, l1, l0f};
    int first = 0;
    while (first < 3 && limbs[first] == 0) {
        ++first;
    }
    std::uint64_t const a0 = limbs[first];
    std::uint64_t const a1 = first + 1 < 4 ? limbs[first + 1] : 0u;
    std::uint64_t const a2 = first + 2 < 4 ? limbs[first + 2] : 0u;
    int const c = std::countl_zero(a0);
    std::uint64_t const top = c == 0 ? a0 : (a0 << c) | (a1 >> (64 - c));
    std::uint64_t const next = c == 0 ? a1 : (a1 << c) | (a2 >> (64 - c));
    int const weight = 64 * (3 - first) - c - 254; // the leading bit weighs 2^(weight + 63)
    double const f_hi = static_cast<double>(top >> 11) * power_of_two(weight + 11); // exact
    double const f_lo = static_cast<double>(((top & 0x7ffu) << 42) | (next >> 22)) * power_of_two(weight - 42);

    // r = fraction · π/2.
    auto const [p, p_error] = two_product(f_hi, pio2_hi);
    double const lo = p_error + (f_hi * pio2_lo + f_lo * pio2_hi);
    auto const [r_hi, r_lo] = fast_two_sum(p, lo);
    if (negative) {
        return {quadrant & 3, -r_hi, -r_lo};
    }
    return {quadrant & 3, r_hi, r_lo};
}

// ax ≥ 0 finite.
constexpr trigonometric_reduction reduce(double ax) noexcept {
    if (ax <= 0x1.921fb54442d18p-1) { // ≤ π/4: nothing to reduce
        return {0, ax, 0.0};
    }
    if (ax < 0x1p20) {
        return reduce_medium(ax);
    }
    return reduce_large(ax);
}

// ---- sin(r) and cos(r), |r| ≤ π/4 + ε, in double-double ----------------------------------------
//
// r = c + d, c = i/64 (exact), |d| ≤ 1/128, and
//     sin(r) = S + C d + S (cos d − 1) + C (sin d − d)
//     cos(r) = C − S d + C (cos d − 1) − S (sin d − d)
// with S = sin c, C = cos c tabulated in double-double. The term of order 1 is formed exactly (an
// exact product, two_sum); sin d − d and cos d − 1 by Taylor (rests < 2^−74 and 2^−91).

struct sincos_point {
    bool negative;
    double s_hi, s_lo, c_hi, c_lo; // sin c, cos c
    double d, d_lo, sm, cm;        // d, sin d − d, cos d − 1
};

constexpr sincos_point sincos_prepare(double r_hi, double r_lo) noexcept {
    bool const negative = r_hi < 0;
    double const a_hi = negative ? -r_hi : r_hi;
    double const a_lo = negative ? -r_lo : r_lo;

    constexpr double shift = 0x1.8p52;
    double const t = a_hi * 64.0 + shift; // an exact product
    auto const i = static_cast<int>(bits(t) - bits(shift)); // in [0, 51]
    double const d = a_hi - (t - shift) * 0x1p-6;          // exact
    double const d_lo = a_lo;

    double const d2 = d * d;
    // sin d − d = d³ (−1/6 + d²/120 − d⁴/5040)
    double const sm = d * d2 * (-0x1.5555555555555p-3 + d2 * (0x1.1111111111111p-7 + d2 * -0x1.a01a01a01a01ap-13));
    // cos(d + d_lo) − 1 = d² (−1/2 + d²/24 − d⁴/720 + d⁶/40320) − d d_lo
    double const cm = d2 * (-0x1p-1 + d2 * (0x1.5555555555555p-5 + d2 * (-0x1.6c16c16c16c17p-10 + d2 * 0x1.a01a01a01a01ap-16))) - d * d_lo;

    auto const& entry = sincos_table[i];
    return {negative, entry[0], entry[1], entry[2], entry[3], d, d_lo, sm, cm};
}

// sin(r) = S + C d + S (cos d − 1) + C (sin d − d)
constexpr double_double sin_of(sincos_point const& u) noexcept {
    auto const [p, p_error] = two_product(u.c_hi, u.d);
    auto const [s0, s_error] = two_sum(u.s_hi, p);
    double const tail = ((s_error + p_error) + (u.s_lo + (u.c_hi * u.d_lo + u.c_lo * u.d))) + (u.s_hi * u.cm + u.c_hi * u.sm);
    auto const [hi, lo] = fast_two_sum(s0, tail);
    return u.negative ? double_double{-hi, -lo} : double_double{hi, lo};
}

// cos(r) = C − S d + C (cos d − 1) − S (sin d − d)
constexpr double_double cos_of(sincos_point const& u) noexcept {
    auto const [q, q_error] = two_product(u.s_hi, u.d);
    auto const [c0, c_error] = two_sum(u.c_hi, -q);
    double const tail = ((c_error - q_error) + (u.c_lo - (u.s_hi * u.d_lo + u.s_lo * u.d))) + (u.c_hi * u.cm - u.s_hi * u.sm);
    return fast_two_sum(c0, tail);
}

// ---- atan(v), v = v_hi + v_lo in [0, 1], in double-double ---------------------------------------
//
// c = i/64 nearest to v, t = (v − c)/(1 + v c) in double-double, |t| ≤ 1/128, and atan(v) = atan(c)
// + atan(t), atan(c) tabulated in double-double, atan(t) − t by Taylor (rest < 2^−73 relatively).

constexpr double_double atan_kernel(double v_hi, double v_lo) noexcept {
    constexpr double shift = 0x1.8p52;
    double const t = v_hi * 64.0 + shift;
    auto const i = static_cast<int>(bits(t) - bits(shift)); // in [0, 64]
    double t_hi = v_hi, t_lo = v_lo;
    if (i != 0) {
        double const c = (t - shift) * 0x1p-6;
        double const n = v_hi - c; // exact (Sterbenz)
        auto const [m, m_error] = two_product(v_hi, c);
        auto const [den, den_error] = two_sum(1.0, m);
        double const den_lo = (den_error + m_error) + v_lo * c;
        t_hi = n / den;
        auto const [p, p_error] = two_product(t_hi, den);
        t_lo = (((n - p) - p_error) + (v_lo - t_hi * den_lo)) / den;
    }
    double const t2 = t_hi * t_hi;
    // atan t − t = t³ (−1/3 + t²/5 − t⁴/7 + t⁶/9)
    double const at = t_hi * t2 * (-0x1.5555555555555p-2 + t2 * (0x1.999999999999ap-3 + t2 * (-0x1.2492492492492p-3 + t2 * 0x1.c71c71c71c71cp-4)));
    auto const& entry = atan_table[i];
    auto const [s, s_error] = two_sum(entry[0], t_hi);
    return fast_two_sum(s, (s_error + entry[1]) + (t_lo + at));
}

// (c_hi + c_lo) − a, in double-double.
constexpr double_double subtract_from(double c_hi, double c_lo, double_double a) noexcept {
    auto const [u, u_error] = two_sum(c_hi, -a.hi);
    return fast_two_sum(u, (u_error + c_lo) - a.lo);
}

// ---- sin, cos, tan -------------------------------------------------------------------------------
//
// The fast phase: reduction (2^−70 relatively), sin_of, cos_of (rests < 2^−74), the division in
// double-double. The rests are not all: the terms of order 3 (S (cos d − 1), C (sin d − d)) are
// computed in double, within a few units of 2^−53 of themselves, and near r = 1/128 (i = 1, d close to
// −1/128) they weigh 2^−13 of a result that S + C d halves by cancellation: measured against mpmath,
// up to 2^−65.98 relatively (sin), 2^−66.5 (cos), 2^−65.98 (tan); atan_kernel likewise near v = 1/128
// (atan(1/64) + atan(t), t close to −1/128): up to 2^−66.04. The bound used is 2^−63, eight times the
// largest measured. |x| < 2^−27: x (sin, tan) and 1 (cos), already correctly rounded.
inline constexpr double trigonometric_fast_error = 0x1p-63;

constexpr double sin(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    if (is_infinite(x)) {
        return quiet_nan;
    }
    double const ax = x < 0 ? -x : x;
    if (ax < 0x1p-27) { // sin x = x (1 − x²/6), x²/6 < 2^−55; ±0 included
        return x;
    }
    auto const [quadrant, r_hi, r_lo] = reduce(ax);
    auto const point = sincos_prepare(r_hi, r_lo);
    auto [hi, lo] = (quadrant & 1) == 0 ? sin_of(point) : cos_of(point); // only the one needed
    if ((quadrant >= 2) != (x < 0)) {
        hi = -hi;
        lo = -lo;
    }
    if (rounding_decided(hi, lo, trigonometric_fast_error)) {
        return hi;
    }
    return from_bits(accurate::sin<double>(x));
}

constexpr double cos(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    if (is_infinite(x)) {
        return quiet_nan;
    }
    double const ax = x < 0 ? -x : x;
    if (ax < 0x1p-27) { // cos x = 1 − x²/2, x²/2 < 2^−55
        return 1.0;
    }
    auto const [quadrant, r_hi, r_lo] = reduce(ax);
    auto const point = sincos_prepare(r_hi, r_lo);
    auto [hi, lo] = (quadrant & 1) == 0 ? cos_of(point) : sin_of(point);
    if (!(quadrant == 0 || quadrant == 3)) {
        hi = -hi;
        lo = -lo;
    }
    if (rounding_decided(hi, lo, trigonometric_fast_error)) {
        return hi;
    }
    return from_bits(accurate::cos<double>(x));
}

// tan = sin/cos, or −cos/sin in the odd quadrants, the division in double-double.
constexpr double tan(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    if (is_infinite(x)) {
        return quiet_nan;
    }
    double const ax = x < 0 ? -x : x;
    if (ax < 0x1p-27) { // tan x = x (1 + x²/3), x²/3 < 2^−55; ±0 included
        return x;
    }
    auto const [quadrant, r_hi, r_lo] = reduce(ax);
    auto const point = sincos_prepare(r_hi, r_lo);
    double_double const s = sin_of(point), c = cos_of(point);
    auto [hi, lo] = (quadrant & 1) == 0 ? divide(s, c) : divide(c, s);
    if (((quadrant & 1) != 0) != (x < 0)) {
        hi = -hi;
        lo = -lo;
    }
    if (rounding_decided(hi, lo, trigonometric_fast_error)) {
        return hi;
    }
    return from_bits(accurate::tan<double>(x));
}

// ---- atan, atan2 ---------------------------------------------------------------------------------
//
// The fast phase: atan_kernel (rest < 2^−73, a division in double-double, the terms of order 3 in double:
// the bound of sin above, 2^−63); atan2 with a tiny ratio (its low part omitted) and the undecided
// cases: the accurate phase.

constexpr double atan(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    double const ax = x < 0 ? -x : x;
    if (ax < 0x1p-27) {
        return x; // x − x³/3 rounds to x; ±0 included
    }
    if (ax > 0x1p60) {
        return x < 0 ? -pio2_hi : pio2_hi; // π/2 − 1/x rounds to the rounding of π/2; ±∞ included
    }
    double_double a{};
    if (ax <= 1) {
        a = atan_kernel(ax, 0.0);
    } else {
        double const v = 1.0 / ax;
        auto const [m, m_error] = two_product(v, ax);
        double const v_lo = ((1.0 - m) - m_error) / ax;
        a = subtract_from(pio2_hi, pio2_lo, atan_kernel(v, v_lo));
    }
    double const hi = x < 0 ? -a.hi : a.hi, lo = x < 0 ? -a.lo : a.lo;
    if (rounding_decided(hi, lo, trigonometric_fast_error)) {
        return hi;
    }
    return from_bits(accurate::atan<double>(x));
}

constexpr double atan2(double y, double x) noexcept {
    if (is_nan(x) || is_nan(y)) {
        return propagate(is_nan(x) ? x : y);
    }
    bool const y_negative = (bits(y) >> 63) != 0;
    bool const x_negative = (bits(x) >> 63) != 0;
    double const sign = y_negative ? -1.0 : 1.0;
    if (y == 0) {
        return x_negative ? sign * pi_hi : y;
    }
    if (x == 0) {
        return sign * pio2_hi;
    }
    if (is_infinite(x)) {
        if (is_infinite(y)) {
            return sign * (x_negative ? three_pio4 : pio4);
        }
        return sign * (x_negative ? pi_hi : 0.0);
    }
    if (is_infinite(y)) {
        return sign * pio2_hi;
    }
    // A scaling by a power of 2 (only the ratio matters): no overflow (Veltkamp's splitting of d
    // multiplies by 2^27 + 1: d must stay below 2^995), no subnormal partial products in the exact
    // product q·d ≈ n. When the smaller value stays tiny while the larger forbids raising it, their
    // ratio is below 2^−1500: the accurate phase decides.
    double ay = y_negative ? -y : y;
    double ax = x_negative ? -x : x;
    double const largest = ay > ax ? ay : ax;
    double const smallest = ay > ax ? ax : ay;
    if (largest > 0x1p900) {
        ay = ay * 0x1p-200; // exact: they enter n − p
        ax = ax * 0x1p-200;
    } else if (smallest < 0x1p-800 && largest < 0x1p700) {
        ay = ay * 0x1p200;
        ax = ax * 0x1p200;
    }
    bool const swap = ay > ax;
    double const n = swap ? ax : ay;
    double const d = swap ? ay : ax;
    if (n < 0x1p-800) { // the low part of the ratio would be omitted
        return from_bits(accurate::atan2<double>(y, x));
    }
    double const q = n / d; // in [0, 1]
    auto const [p, p_error] = two_product(q, d);
    double const q_lo = ((n - p) - p_error) / d;
    double_double a = atan_kernel(q, q_lo);
    if (swap) {
        a = subtract_from(pio2_hi, pio2_lo, a);
    }
    if (x_negative) {
        a = subtract_from(pi_hi, pi_lo, a);
    }
    double const hi = sign * a.hi, lo = sign * a.lo;
    if (rounding_decided(hi, lo, trigonometric_fast_error)) {
        return hi;
    }
    return from_bits(accurate::atan2<double>(y, x));
}

// ---- asin, acos ----------------------------------------------------------------------------------
//
// The angle of the point (√(1 − a²), a): 1 − a² in double-double (a² exact, then an exact sum: within
// 2^−104 relatively even near a = 1), its square root (2^−104), the ratio of the smaller side to the
// larger in [0, 1] (2^−104), atan_kernel, and π/2 or π minus it without cancellation (the angles
// subtracted are at most π/4 from the side chosen, π/2 below a = 0 for acos): the bound of atan,
// 2^−63 (measured: 2^−65.9). asin a = a (1 + a²/6 + …) rounds to a below 2^−26; acos x = π/2 − x − x³/6 … within
// 2^−80 below 2^−27, decided like the others.

// √(1 − a²) in double-double, 2^−27 ≤ a < 1.
constexpr double_double complement_root(double a) noexcept {
    auto const [p, p_error] = two_product(a, a); // exact: a² ≥ 2^−54
    auto const [v, v_error] = two_sum(1.0, -p);
    return square_root(fast_two_sum(v, v_error - p_error)); // 1 − a² ≥ 2^−53
}

// The largest double below 1/√2: a ≤ this, a ≤ √(1 − a²), the ratio a/√(1 − a²) ≤ 1.
inline constexpr double below_half_sqrt2 = 0x1.6a09e667f3bccp-1;

// asin a in double-double, 2^−26 ≤ a < 1.
constexpr double_double asin_positive(double a) noexcept {
    double_double const s = complement_root(a);
    if (a <= below_half_sqrt2) {
        auto const [r, r_lo] = divide({a, 0.0}, s);
        return atan_kernel(r, r_lo);
    }
    auto const [r, r_lo] = divide(s, {a, 0.0});
    return subtract_from(pio2_hi, pio2_lo, atan_kernel(r, r_lo));
}

constexpr double asin(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    double const a = x < 0 ? -x : x;
    double const sign = x < 0 ? -1.0 : 1.0;
    if (a > 1.0) {
        return quiet_nan; // ±∞ included
    }
    if (a == 1.0) {
        return sign * pio2_hi;
    }
    if (a < 0x1p-26) {
        return x; // x (1 + x²/6), x²/6 < 2^−54.5: rounds to x (±0 and subnormals included)
    }
    auto const [h, l] = asin_positive(a);
    if (rounding_decided(sign * h, sign * l, trigonometric_fast_error)) {
        return sign * h;
    }
    return from_bits(accurate::asin<double>(x));
}

constexpr double acos(double x) noexcept {
    if (is_nan(x)) {
        return propagate(x);
    }
    double const a = x < 0 ? -x : x;
    if (a > 1.0) {
        return quiet_nan; // ±∞ included
    }
    if (x == 1.0) {
        return 0.0;
    }
    if (x == -1.0) {
        return pi_hi;
    }
    double_double angle{};
    if (a < 0x1p-27) {
        angle = subtract_from(pio2_hi, pio2_lo, {x, 0.0}); // ±0 included: π/2
    } else {
        double_double const s = complement_root(a);
        if (a <= below_half_sqrt2) { // π/2 − asin a
            auto const [r, r_lo] = divide({a, 0.0}, s);
            angle = subtract_from(pio2_hi, pio2_lo, atan_kernel(r, r_lo));
        } else { // the angle of (a, √(1 − a²))
            auto const [r, r_lo] = divide(s, {a, 0.0});
            angle = atan_kernel(r, r_lo);
        }
        if (x < 0) {
            angle = subtract_from(pi_hi, pi_lo, angle);
        }
    }
    if (rounding_decided(angle.hi, angle.lo, trigonometric_fast_error)) {
        return angle.hi;
    }
    return from_bits(accurate::acos<double>(x));
}

// binary32, two arguments: as narrowed (primitives.hpp).
constexpr float atan2(float y, float x) noexcept {
    double const d = atan2(static_cast<double>(y), static_cast<double>(x));
    if (!float_midpoint(d)) {
        return to_float(d);
    }
    return std::bit_cast<float>(accurate::atan2<float>(y, x));
}

} // namespace lever::elementary_functions::detail

namespace lever {

// sin x, correctly rounded (the guarantee and the exceptional values: the top of this file).
constexpr double sin(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::sin(x);
}
constexpr float sin(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::sin(v); },
        [](double v) { return elementary_functions::detail::accurate::sin<float>(v); });
}

// cos x, correctly rounded.
constexpr double cos(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::cos(x);
}
constexpr float cos(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::cos(v); },
        [](double v) { return elementary_functions::detail::accurate::cos<float>(v); });
}

// tan x, correctly rounded (never infinite: no binary64 is a multiple of π/2 but 0).
constexpr double tan(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::tan(x);
}
constexpr float tan(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::tan(v); },
        [](double v) { return elementary_functions::detail::accurate::tan<float>(v); });
}

// atan x in [−π/2, π/2], correctly rounded.
constexpr double atan(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::atan(x);
}
constexpr float atan(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::atan(v); },
        [](double v) { return elementary_functions::detail::accurate::atan<float>(v); });
}

// asin x in [−π/2, π/2], the inverse of sin, correctly rounded; domain −1 ≤ x ≤ 1 (NaN beyond),
// asin(±1) = ±π/2 (rounded), asin(±0) = ±0.
constexpr double asin(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::asin(x);
}
constexpr float asin(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::asin(v); },
        [](double v) { return elementary_functions::detail::accurate::asin<float>(v); });
}

// acos x in [0, π], the inverse of cos, correctly rounded; domain −1 ≤ x ≤ 1 (NaN beyond),
// acos(1) = +0, acos(−1) = π (rounded).
constexpr double acos(double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::acos(x);
}
constexpr float acos(float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::narrowed(
        x, [](double v) { return elementary_functions::detail::acos(v); },
        [](double v) { return elementary_functions::detail::accurate::acos<float>(v); });
}

// The angle of the point (x, y) in [−π, π], correctly rounded (note the order: y first).
constexpr double atan2(double y, double x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::atan2(y, x);
}
constexpr float atan2(float y, float x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    return elementary_functions::detail::atan2(y, x);
}

} // namespace lever

LEVER_FPA_PROTECTED_END
