// The floating-point means of the elementary functions: double-double values (Muller et al.,
// Handbook of Floating-Point Arithmetic, 2nd ed., 2018, §14.1), the rounding test of the fast phase
// of Ziv's method, and the narrowing of a correctly rounded binary64 to binary32. Built on floating_point_arithmetic's
// error-free transformations; no public guarantee of their own (design/decisions.md S13).
//
// Writing rule: contraction of a product and a sum into a fused multiply-add is forbidden in the
// protected region (charter §4.1); where the code generator may still fuse (-ffp-contract=fast), the
// error bounds of the fast phases hold with or without the fusion, and a product whose rounded value
// an algorithm relies on (Veltkamp's splitting, the product of an error-free transformation, the
// rounding tricks) goes through floating_point_arithmetic::detail::unfused_mul.
#pragma once

#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/floating_point_arithmetic/error_free.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>
#include <lever/notions/floating_point_arithmetic/rounding.hpp>

#include <bit>
#include <cstdint>
#include <limits>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::elementary_functions::detail {
namespace fpa = floating_point_arithmetic;

// hi + lo, |lo| far below |hi|.
struct double_double {
    double hi, lo;
};

// a + b = sum + error exactly (Knuth's two_sum, six operations).
constexpr double_double two_sum(double a, double b) noexcept {
    auto const [s, e] = fpa::detail::exact_sum(a, b);
    return {s, e};
}

// The same when |a| ≥ |b| or a = 0 (Dekker, three operations); every call states why it holds.
constexpr double_double fast_two_sum(double a, double b) noexcept {
    double const s = a + b;
    return {s, (a - s) + b};
}

// a · b = product + error exactly, for factors below 2^995 and exponents of sum ≥ −969 (the hardware
// fma where there is one, Dekker's product otherwise: the same bits). Every call guarantees it, or
// is where an inexact error does not matter (said at the call).
constexpr double_double two_product(double a, double b) noexcept {
    auto const [p, e] = fpa::detail::dekker_product(a, b);
    return {p, e};
}

// n / d in double-double: q = n_hi / d_hi, then the remainder n − q d (an exact product) divided by d;
// within about 2^−104 relatively, plus the relative errors of n and d.
constexpr double_double divide(double_double n, double_double d) noexcept {
    double const q = n.hi / d.hi;
    auto const [p, p_error] = two_product(q, d.hi);
    double const q_lo = (((n.hi - p) - p_error) + (n.lo - q * d.lo)) / d.hi;
    return fast_two_sum(q, q_lo);
}

// √(v_hi + v_lo) in double-double, v normal: r = √v_hi correctly rounded, then Newton's correction
// (v − r²)/(2r), r² exact and v_hi − r² exact (Sterbenz): within about 2^−104 relatively.
constexpr double_double square_root(double_double v) noexcept {
    double const r = fpa::detail::sqrt(v.hi);
    auto const [p, p_error] = two_product(r, r);
    return fast_two_sum(r, (((v.hi - p) - p_error) + v.lo) / (2 * r));
}

constexpr std::uint64_t bits(double x) noexcept {
    return std::bit_cast<std::uint64_t>(x);
}

constexpr double from_bits(std::uint64_t b) noexcept {
    return std::bit_cast<double>(b);
}

// 2^e exactly, e in [−1074, 1023].
constexpr double power_of_two(int e) noexcept {
    return fpa::detail::two_to<double>(e);
}

constexpr bool is_nan(double x) noexcept {
    return fpa::detail::is_nan(x);
}

constexpr bool is_infinite(double x) noexcept {
    return fpa::detail::magnitude(x) == fpa::detail::infinity_bits<double>;
}

inline constexpr double infinity = std::numeric_limits<double>::infinity();
inline constexpr double quiet_nan = std::numeric_limits<double>::quiet_NaN();

// A NaN argument gives a NaN result (quiet, the argument's payload as the processor keeps it), never
// a number; through the optimizer barrier, so that nothing folds it away.
// In constant evaluation, the argument itself (an operation that produces a NaN is no constant
// expression there).
constexpr double propagate(double x) noexcept {
    if (std::is_constant_evaluated()) {
        return x;
    }
    return fpa::detail::opaque(x + x);
}

// The fast phase of Ziv's method: h + l approximates the value within a relative error ε; when
// h + (l − ε|h|) and h + (l + ε|h|) both round to h, h is the correctly rounded value (rounding is
// monotonic). Otherwise, the accurate phase decides.
constexpr bool rounding_decided(double h, double l, double epsilon) noexcept {
    double const d = (h < 0 ? -h : h) * epsilon;
    return h + (l - d) == h && h + (l + d) == h;
}

// binary32 from the correctly rounded binary64 d of the same value v: rounding d to binary32 gives
// the correct rounding of v unless d is exactly a midpoint of two binary32 numbers (a midpoint has
// 25 significant bits, so it is a binary64: if v is not that midpoint, the rounding of v to binary64
// may have reached it from either side). float_midpoint tells that case, where the caller decides in
// binary32 directly. Bit level, overflow included: the midpoint between the largest float and 2^128
// is the overflow threshold 0x1.ffffffp127.
constexpr bool float_midpoint(double d) noexcept {
    std::uint64_t const b = bits(d) & ~(std::uint64_t{1} << 63);
    if (b >= 0x7ff0'0000'0000'0000u || b == 0) {
        return false;
    }
    int const e = static_cast<int>(b >> 52) - 1023; // d is normal: binary32 values are far above
    if (e > 127 || e < -150) {
        return false;
    }
    if (e >= -126) { // a normal binary32 quantum: the 29 bits below it are exactly 1 0 … 0
        return (b & ((std::uint64_t{1} << 29) - 1)) == std::uint64_t{1} << 28;
    }
    // A subnormal binary32 quantum 2^−149: d = (2k + 1) · 2^−150.
    std::uint64_t const significand = (b & ((std::uint64_t{1} << 52) - 1)) | (std::uint64_t{1} << 52);
    return std::countr_zero(significand) == -(e + 98);
}

// d rounded to binary32, to nearest, ±∞ from the overflow threshold on (the conversion of a value
// beyond the range of float is left undefined by C++).
constexpr float to_float(double d) noexcept {
    if (d != d) {
        // A NaN keeps its sign and the 23 leading bits of its fraction, quiet bit set: the rule of
        // the hardware conversions, written out so that every compiler gives the same bits, in
        // constant evaluation too (MSVC's constant evaluator gave another NaN; charter R3).
        auto const b = std::bit_cast<std::uint64_t>(d);
        auto const sign = static_cast<std::uint32_t>(b >> 63) << 31;
        auto const fraction = static_cast<std::uint32_t>((b >> 29) & 0x7FFFFFu) | 0x400000u;
        return std::bit_cast<float>(sign | 0x7F800000u | fraction);
    }
    if (d >= 0x1.ffffffp127) {
        return std::numeric_limits<float>::infinity();
    }
    if (d <= -0x1.ffffffp127) {
        return -std::numeric_limits<float>::infinity();
    }
    return static_cast<float>(d);
}

// The result in binary32: the correct rounding in binary64, then to binary32, unless that binary64 is
// a midpoint of two binary32 numbers: then accurate(x), the pattern decided in binary32 directly.
template <class Exact, class Accurate>
constexpr float narrowed(double x, Exact exact, Accurate accurate) noexcept {
    double const d = exact(x);
    if (!float_midpoint(d)) {
        return to_float(d);
    }
    return std::bit_cast<float>(accurate(x));
}

} // namespace lever::elementary_functions::detail

LEVER_FPA_PROTECTED_END
