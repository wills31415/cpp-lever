// lever::complex<K>: the complex numbers over K, K[i] = K[X]/(X² + 1), a construction of rings
// (design/decisions.md S36, S45). The guarantee is K's.
//
//     lever::complex<lever::rational> const z{1, 2};        // ℚ(i), exact
//     z * conj(z) == 5 && 1 / z == lever::complex<lever::rational>{lever::rational(1, 5), lever::rational(-2, 5)};
//     lever::complex<lever::integer> g{3, 4};              // the Gaussian integers ℤ[i], a ring
//     lever::complex<lever::modular<7>> f{2, 3};           // 𝔽₄₉ (7 ≡ 3 mod 4): a field
//     lever::complex<double> w{0.1, 0.2};
//     w * w;                                               // each part correctly rounded
//     lever::complex<lever::certified<double>> c;          // a pair of enclosures
//
// Structure (S2, declared accordingly): over a ring K, a ring, commutative when K is; a field when K
// is a field in which −1 is not a square (lever::minus_one_not_square: ℚ, 𝔽ₚ for p ≡ 3 mod 4);
// over a field where −1 is a square (𝔽₅: (2 + i)(2 − i) = 5 = 0), a commutative ring with zero
// divisors. Over floating-point, certified or computable numbers, no structure (they are not rings,
// S2, S14, S17), the operations those types give.
//
// Operations: +, −, unary −, ·, ==, conj, norm (|z|² = a² + b², in K), z.real(), z.imag() (members
// only: lever::real is a type); / when the
// complex numbers form a field, and over floating-point, certified and computable numbers (division
// by zero: K's rule — lever::outside_domain over ℚ and 𝔽ₚ). Every value convertible to K converts to
// the real complex number (K ⊂ K[i]).
//
// Over float and double, the reference (S27): each part of z · w, of z / w and norm(z) is the exact
// value correctly rounded (to nearest, ties to even), subnormals and overflow included; an exactly
// zero part has the sign IEEE arithmetic gives the textbook formula (+0 where it gives NaN). Over
// double, a fast path with the same bits: double-double arithmetic, a bound on its error and a test
// of the rounding (Ziv's strategy; about 55 ns for z · w, 115 ns for z / w). Otherwise, and over
// float: exact products (two_product) and a correctly rounded sum (floating_point_arithmetic::sum) when no product
// underflows, exact rational arithmetic otherwise and for the division (about 20 µs). With an infinite or NaN part: the
// textbook formula in IEEE arithmetic, and for the division the recovery of infinities of C's
// Annex G (a nonzero number over zero is infinite, a finite number over an infinite one is zero).
//
// Costs: O(1) operations of K for +, −, ·; / and norm a few more. Every contract is K's.
#pragma once

#include <lever/notions/algebra/structures.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/error_free.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>
#include <lever/notions/floating_point_arithmetic/sum.hpp>
#include <lever/notions/rational/rational.hpp>

#include <bit>
#include <concepts>
#include <cstdint>
#include <type_traits>

// The floating-point code keeps its precise semantics under any compiler option (charter §4.1; the
// protected region of floating_point_arithmetic, <lever/notions/floating_point_arithmetic/environment.hpp>).
LEVER_FPA_PROTECTED_BEGIN

namespace lever {

// What complex<K> needs of K: a copyable number type with +, −, unary − and ·, and the identities from
// int. A vector (no product of two vectors) or a quantity (m · m leaves the type) is refused (S36), and
// so are the machine integers, which overflow: lever::complex<lever::integer> is ℤ[i].
template <class K>
concept complex_component = !std::integral<K> && std::copyable<K> && std::constructible_from<K, int> && requires(K const a, K const b) {
    { a + b } -> std::convertible_to<K>;
    { a - b } -> std::convertible_to<K>;
    { -a } -> std::convertible_to<K>;
    { a * b } -> std::convertible_to<K>;
};

namespace detail::complex_numbers {
namespace fpa = floating_point_arithmetic;

// The structure complex<K> declares (void: none).
template <class K>
consteval auto structure() {
    if constexpr (minus_one_not_square<K>) {
        return structures::field{};
    } else if constexpr (commutative_ring<K>) {
        return structures::commutative_ring{};
    } else if constexpr (ring<K>) {
        return structures::ring{};
    } else {
        return;
    }
}

// Division is offered when complex<K> is a field, and over the number types that are not rings
// (floating-point, certified, computable numbers: K's own division, with its own rule for zero).
template <class K>
concept divisible = minus_one_not_square<K> || (!ring<K> && requires(K const a, K const b) {
    { a / b } -> std::convertible_to<K>;
});

template <class T>
concept floating = std::same_as<T, float> || std::same_as<T, double>;

template <floating T>
constexpr T copysign(T magnitude, T sign) noexcept {
    return fpa::detail::sign_bit(magnitude) == fpa::detail::sign_bit(sign) ? magnitude : -magnitude;
}

// The zero an exactly zero part takes: the sign of the textbook formula's value, +0 when that value is
// NaN (two products overflowed: ∞ − ∞; the sign of a NaN differs between processors).
template <floating T>
constexpr T zero_like(T textbook) noexcept {
    return fpa::detail::is_nan(textbook) ? T(0) : copysign(T(0), textbook);
}

// x correctly rounded to T, or, when x is exactly zero, `zero` (the zero of the textbook formula).
template <floating T>
constexpr T rounded(rational const& x, T zero) {
    return x == 0 ? zero : static_cast<T>(x);
}

// The two parts of the textbook formula's result: re = a·c − b·d and im = a·d + b·c in IEEE
// arithmetic, each product rounded alone (never fused into an fma).
template <floating T>
struct parts {
    T re, im;
};

template <floating T>
constexpr parts<T> textbook_product(T a, T b, T c, T d) noexcept {
    return {fpa::detail::unfused_mul(a, c) - fpa::detail::unfused_mul(b, d), fpa::detail::unfused_mul(a, d) + fpa::detail::unfused_mul(b, c)};
}

// --- The fast path over double (issue #105): the same bits, most of the time without rationals ---
//
// Each part is computed in double-double arithmetic with a bound δ on its error, then rounded: when
// every real within δ of the approximation rounds to the same double, that double is the correctly
// rounded exact value (Ziv's strategy); otherwise — within about 2⁻⁹⁶ of a midpoint, an exact zero
// that cannot be told from a tiny value, results near the subnormals, factors 2¹⁰⁰⁰ apart — the
// exact computation decides. The bounds are those of the analysis with a margin of 2⁵ or more.

namespace fast {

constexpr double absolute(double x) noexcept { return fpa::detail::sign_bit(x) ? -x : x; }

// Whether every real in [q + ρ − δ, q + ρ + δ] rounds to nearest (ties to even) to q, for q normal
// and δ ≥ 0: the interval lies strictly between the midpoints around q (a power of two has its lower
// midpoint at a quarter of its upper gap).
constexpr bool rounds_to(double q, double rho, double delta) noexcept {
    std::uint64_t const bits = fpa::detail::bits(q);
    double const r = fpa::detail::sign_bit(q) ? -rho : rho; // the residual as if q > 0
    // Half the gap above |q|, 2^(e − 53): the exponent field of q alone, times 2⁻⁵³ (exact, q normal).
    double const up = std::bit_cast<double>(bits & 0x7ff0'0000'0000'0000) * 0x1p-53;
    bool const power_of_two = (bits & 0x000f'ffff'ffff'ffff) == 0;
    double const down = power_of_two ? up * 0.5 : up;
    // The sums are rounded: a computed sum below h(1 − 2⁻⁵²) has its exact value below h.
    constexpr double shrink = 1.0 - 0x1p-52;
    return r + delta < up * shrink && delta - r < down * shrink;
}

// x · 2ⁿ, exactly when the result is normal or zero (two steps when 2ⁿ is not a double).
constexpr double scale(double x, int n) noexcept {
    if (n > 1000) {
        return fpa::detail::unfused_mul(fpa::detail::unfused_mul(x, 0x1p1000), fpa::detail::two_to<double>(n - 1000));
    }
    if (n < -1000) {
        return fpa::detail::unfused_mul(fpa::detail::unfused_mul(x, 0x1p-1000), fpa::detail::two_to<double>(n + 1000));
    }
    return fpa::detail::unfused_mul(x, fpa::detail::two_to<double>(n));
}

// The biased exponent field of x: 0 for zeros and subnormals, 2047 for infinities and NaN.
constexpr int field(double x) noexcept { return static_cast<int>((fpa::detail::bits(x) >> 52) & 0x7ff); }

// x · 2⁻ᵏ (k the unbiased exponent of the larger part) stays normal, or x is zero: the scaling is
// exact. A subnormal part is left to the exact path.
constexpr bool scales_exactly(double x, int k) noexcept {
    int const f = field(x);
    return f == 0 ? fpa::detail::is_zero(x) : f - 1023 - k >= -1022;
}

// The least magnitude a fast result may have: far from the subnormals, so that every rounding of the
// computation is relative.
inline constexpr double least = 0x1p-900;

// Both products have a double as their error (two_product applies), the factors finite.
constexpr bool exact_products(double x1, double y1, double x2, double y2) noexcept {
    auto const applies = [](double x, double y) {
        return fpa::detail::is_zero(x) || fpa::detail::is_zero(y) ||
               fpa::detail::exponent_of(x) + fpa::detail::exponent_of(y) >= fpa::detail::least_product_exponent<double>;
    };
    return applies(x1, y1) && applies(x2, y2);
}

// Zero, or a magnitude in [2⁻⁴⁸⁰, 2⁵⁰⁰): two such factors have an exact product error (exponents of
// sum ≥ −960, two_product applies) and Dekker's product applies as is. Two comparisons, no exponent.
constexpr bool ordinary(double x) noexcept {
    double const a = absolute(x);
    return (a >= 0x1p-480 && a < 0x1p500) || a == 0.0;
}

// A double-double x₁y₁ + x₂y₂ (high + low) and the bound of its error; the four terms p₁, e₁, p₂, e₂
// (exact when `exact`: the products' errors are doubles); exact_zero when the sum is exactly zero.
struct sum_of_products {
    double high, low, bound;
    bool exact_zero;
    double terms[4];
};

// small: every factor below 2⁵⁰⁰ in magnitude, so Dekker's product applies as is (no scaling for
// factors beyond 2⁹⁹⁵ or products near the overflow, which exact_product checks for).
constexpr sum_of_products dot(double x1, double y1, double x2, double y2, bool exact, bool small) noexcept {
    auto const product = [small](double x, double y) {
        return small ? fpa::detail::dekker_product(x, y) : fpa::detail::exact_product(x, y);
    };
    auto const first = product(x1, y1);
    auto const second = product(x2, y2);
    auto const [s, t] = fpa::detail::exact_sum(first.rounded, second.rounded);
    // The two errors and t are below 2⁻⁵² (|p₁| + |p₂|): two roundings of at most 2⁻⁵³ of that each,
    // 3.1 · 2⁻¹⁰⁶ (|p₁| + |p₂|) in all; 2⁻¹⁰⁰ here. The absolute term covers the products whose error
    // is not a double (below the subnormals): at most 2⁻¹⁰⁷² each.
    double const r = t + (first.error + second.error);
    auto const [high, low] = fpa::detail::exact_sum(s, r);
    double const bound = (absolute(first.rounded) + absolute(second.rounded)) * 0x1p-100 + 0x1p-1060;
    bool const zero = exact && s == 0.0 && t == 0.0 && first.error == -second.error;
    return {high, low, bound, zero, {first.rounded, first.error, second.rounded, second.error}};
}

// x · y ± u · v for ordinary factors (exact products): settled with its correctly
// rounded value, or exactly zero, or undecided with the four exact terms for the exact sum.
struct product_part {
    bool settled;
    bool zero;
    double value;
    double terms[4];
};

constexpr product_part product(double x, double y, double u, double v, bool subtract) noexcept {
    sum_of_products const n = dot(x, y, subtract ? -u : u, v, true, true); // ordinary factors
    if (n.exact_zero) {
        return {false, true, 0.0, {}};
    }
    bool const settled = absolute(n.high) >= least && fpa::detail::is_finite(n.high) && rounds_to(n.high, n.low, n.bound);
    return {settled, false, n.high, {n.terms[0], n.terms[1], n.terms[2], n.terms[3]}};
}

// One part of a quotient, (x₁y₁ + x₂y₂) / (D_high + D_low), all scaled: |D| ∈ [1, 8), the parts of
// the numerator below 2. zero: the part is exactly zero (its sign is the caller's).
struct quotient_part {
    bool settled;
    bool zero;
    double value;
};

constexpr quotient_part divided(sum_of_products const& n, double d_high, double d_low) noexcept {
    if (n.exact_zero) {
        return {true, true, 0.0};
    }
    double const q1 = n.high / d_high;
    if (!(absolute(q1) >= least)) {
        return {false, false, 0.0};
    }
    // The remainder N − q₁D: N_high − p is exact (Sterbenz), the other terms are below 2⁻⁵⁰ |N|, each
    // rounded once (four roundings of 2⁻⁵³ of at most 4 · 2⁻⁵³ |N|: 2⁻¹⁰² |N|); q₂ = rem / D_high adds
    // 2⁻⁵³ |q₂| and |rem| 2⁻⁵³ / D (D_low ignored in the division): about 1.5 · 2⁻¹⁰² |q| with the
    // error of D (2⁻¹⁰⁰ relative), and the numerator's own bound over D ≥ 1. Here 2⁻⁹⁶ |q₁|.
    auto const [p, e] = fpa::detail::exact_product(q1, d_high);
    double const remainder = (((n.high - p) - e) + n.low) - fpa::detail::unfused_mul(q1, d_low);
    double const q2 = remainder / d_high;
    auto const [q, rho] = fpa::detail::exact_sum(q1, q2);
    double const bound = absolute(q1) * 0x1p-96 + n.bound;
    return {rounds_to(q, rho, bound), false, q};
}

} // namespace fast

// x · y + s · u · v correctly rounded, s = ±1, all finite.
template <floating T>
constexpr T dot(T x, T y, T u, T v, bool subtract, T zero) {
    if constexpr (std::same_as<T, double>) {
        if (fast::ordinary(x) && fast::ordinary(y) && fast::ordinary(u) && fast::ordinary(v)) {
            fpa::detail::require_subnormals();
            fast::product_part const f = fast::product(x, y, u, v, subtract);
            if (f.zero) {
                return zero;
            }
            if (f.settled) {
                return f.value;
            }
            return fpa::sum(f.terms); // within 2⁻⁹⁶ of a midpoint, or near the subnormals
        }
    } else if (fpa::detail::two_product_applies(x, y) && fpa::detail::two_product_applies(u, v)) {
        auto const first = fpa::two_product(x, y);
        auto const second = fpa::two_product(u, v);
        T const s = subtract ? T(-1) : T(1);
        bool const exact_zero = first.rounded == -s * second.rounded && first.error == -s * second.error;
        if (exact_zero) {
            return zero;
        }
        T const terms[] = {first.rounded, first.error, s * second.rounded, s * second.error};
        return fpa::sum(terms);
    }
    rational const left = rational(x) * rational(y), right = rational(u) * rational(v);
    return rounded(subtract ? left - right : left + right, zero);
}

template <floating T>
constexpr bool finite(T a, T b, T c, T d) noexcept {
    return fpa::detail::is_finite(a) && fpa::detail::is_finite(b) && fpa::detail::is_finite(c) && fpa::detail::is_finite(d);
}

template <floating T>
constexpr parts<T> multiply(T a, T b, T c, T d) {
    parts<T> const textbook = textbook_product(a, b, c, d);
    if (!finite(a, b, c, d)) {
        return textbook;
    }
    return {dot(a, c, b, d, true, zero_like(textbook.re)), dot(a, d, b, c, false, zero_like(textbook.im))};
}

template <floating T>
constexpr T norm(T a, T b) {
    if (!fpa::detail::is_finite(a) || !fpa::detail::is_finite(b)) {
        bool const infinite = (!fpa::detail::is_finite(a) && !fpa::detail::is_nan(a)) || (!fpa::detail::is_finite(b) && !fpa::detail::is_nan(b));
        return infinite ? std::bit_cast<T>(fpa::detail::infinity_bits<T>) : a + b; // an infinite part wins, else NaN
    }
    return dot(a, a, b, b, false, T(0));
}

// The fast path of the quotient over double: scaled so that the larger part of each operand is in
// [1, 2) (exact: both parts stay normal), the denominator c² + d² ∈ [1, 8) a double-double (no
// cancellation: its bound is relative), each part of the numerator a double-double with its bound,
// then one double-double division per part; scaled back when the result is normal. zero_re and
// zero_im: the zeros of the textbook formula, for exactly zero parts.
struct quotient {
    bool settled;
    parts<double> value;
};

constexpr quotient fast_divide(double a, double b, double c, double d, double zero_re, double zero_im) noexcept {
    using fast::absolute;
    double const larger_a = absolute(a) > absolute(b) ? absolute(a) : absolute(b);
    double const larger_c = absolute(c) > absolute(d) ? absolute(c) : absolute(d);
    if (fpa::detail::is_zero(larger_a)) {
        return {true, {zero_like(zero_re), zero_like(zero_im)}}; // 0 / w: exact zeros
    }
    int const j = fast::field(larger_a) - 1023, k = fast::field(larger_c) - 1023;
    // Both larger parts normal, below 2¹⁰²³ (so 2⁻ʲ and 2⁻ᵏ are normal doubles), the others exact.
    if (j == -1023 || k == -1023 || j == 1023 || k == 1023 || !fast::scales_exactly(a, j) || !fast::scales_exactly(b, j) ||
        !fast::scales_exactly(c, k) || !fast::scales_exactly(d, k)) {
        return {false, {}};
    }
    double const down_a = std::bit_cast<double>(static_cast<std::uint64_t>(1023 - j) << 52); // 2⁻ʲ
    double const down_c = std::bit_cast<double>(static_cast<std::uint64_t>(1023 - k) << 52); // 2⁻ᵏ
    double const as = fpa::detail::unfused_mul(a, down_a), bs = fpa::detail::unfused_mul(b, down_a);
    double const cs = fpa::detail::unfused_mul(c, down_c), ds = fpa::detail::unfused_mul(d, down_c);
    // c² + d², both squares nonnegative: (|c|² + |d|²)(1 ± 2⁻¹⁰⁰), the high part in [1, 8).
    fpa::detail::require_subnormals();
    fast::sum_of_products const n = fast::dot(cs, cs, ds, ds, false, true); // scaled: below 2
    auto const [d_high, d_low] = fpa::detail::exact_sum(n.high, n.low);
    fast::quotient_part const re = fast::divided(fast::dot(as, cs, bs, ds, fast::exact_products(as, cs, bs, ds), true), d_high, d_low);
    fast::quotient_part const im = fast::divided(fast::dot(bs, cs, -as, ds, fast::exact_products(bs, cs, as, ds), true), d_high, d_low);
    if (!re.settled || !im.settled) {
        return {false, {}};
    }
    // Back to scale: exact when the result is normal (a subnormal one rounds again: undecided here).
    auto const back = [&](fast::quotient_part const& part, double zero, double& out) {
        if (part.zero) {
            out = zero_like(zero);
            return true;
        }
        int const e = fast::field(part.value) - 1023 + j - k; // part.value ≥ 2⁻⁹⁰⁰: normal
        if (e < -1022 || e > 1023) {
            return false;
        }
        out = fast::scale(part.value, j - k);
        return true;
    };
    parts<double> result{};
    if (!back(re, zero_re, result.re) || !back(im, zero_im, result.im)) {
        return {false, {}};
    }
    return {true, result};
}

// (a + bi) / (c + di): ((ac + bd) + (bc − ad)i) / (c² + d²), exactly, each part rounded once.
template <floating T>
constexpr parts<T> divide(T a, T b, T c, T d) {
    T const infinity = std::bit_cast<T>(fpa::detail::infinity_bits<T>);
    bool const denominator_zero = fpa::detail::is_zero(c) && fpa::detail::is_zero(d);
    if (finite(a, b, c, d) && !denominator_zero) {
        if constexpr (std::same_as<T, double>) {
            double const zero_re = fpa::detail::unfused_mul(a, c) + fpa::detail::unfused_mul(b, d);
            double const zero_im = fpa::detail::unfused_mul(b, c) - fpa::detail::unfused_mul(a, d);
            if (auto const [settled, value] = fast_divide(a, b, c, d, zero_re, zero_im); settled) {
                return value;
            }
        }
        rational const ra(a), rb(b), rc(c), rd(d);
        rational const denominator = rc * rc + rd * rd;
        // The zeros of the textbook formula: the sign of the numerator, the denominator is positive.
        T const zero_re = fpa::detail::unfused_mul(a, c) + fpa::detail::unfused_mul(b, d);
        T const zero_im = fpa::detail::unfused_mul(b, c) - fpa::detail::unfused_mul(a, d);
        return {rounded((ra * rc + rb * rd) / denominator, zero_like(zero_re)),
                rounded((rb * rc - ra * rd) / denominator, zero_like(zero_im))};
    }
    // C's Annex G (G.5.2, the example _Cdivd): recover the infinities and zeros the textbook formula
    // turns into NaN.
    bool const numerator_nan = fpa::detail::is_nan(a) || fpa::detail::is_nan(b);
    if (denominator_zero && !numerator_nan && !(fpa::detail::is_zero(a) && fpa::detail::is_zero(b))) {
        T const s = copysign(infinity, c);
        return {s * a, s * b};
    }
    bool const numerator_infinite = !numerator_nan && (!fpa::detail::is_finite(a) || !fpa::detail::is_finite(b));
    bool const denominator_finite = fpa::detail::is_finite(c) && fpa::detail::is_finite(d);
    if (numerator_infinite && denominator_finite) {
        T const x = copysign(fpa::detail::is_finite(a) ? T(0) : T(1), a);
        T const y = copysign(fpa::detail::is_finite(b) ? T(0) : T(1), b);
        return {infinity * (x * c + y * d), infinity * (y * c - x * d)};
    }
    bool const denominator_infinite = !fpa::detail::is_nan(c) && !fpa::detail::is_nan(d) && !denominator_finite;
    if (denominator_infinite && fpa::detail::is_finite(a) && fpa::detail::is_finite(b)) {
        T const x = copysign(fpa::detail::is_finite(c) ? T(0) : T(1), c);
        T const y = copysign(fpa::detail::is_finite(d) ? T(0) : T(1), d);
        return {T(0) * (a * x + b * y), T(0) * (b * x - a * y)};
    }
    // The textbook formula (NaN where IEEE arithmetic gives it).
    T const denominator = fpa::detail::unfused_mul(c, c) + fpa::detail::unfused_mul(d, d);
    return {(fpa::detail::unfused_mul(a, c) + fpa::detail::unfused_mul(b, d)) / denominator,
            (fpa::detail::unfused_mul(b, c) - fpa::detail::unfused_mul(a, d)) / denominator};
}

} // namespace detail::complex_numbers

template <complex_component K>
class complex {
public:
    using lever_structure = decltype(detail::complex_numbers::structure<K>());
    using value_type = K;
    // The protocol of complex numbers (<lever/notions/core/complex_number.hpp>, design/decisions.md S53): the
    // functions of lever/elementary_functions apply to it, by the type of its parts.
    using lever_complex_parts = K;

    // Zero.
    constexpr complex() : re_(0), im_(0) {}

    // The real number x (K ⊂ K[i]), from anything that converts to K.
    template <class C>
        requires(!std::same_as<std::remove_cvref_t<C>, complex> && std::convertible_to<C const&, K>)
    constexpr complex(C const& x) : re_(static_cast<K>(x)), im_(0) {} // implicit: the canonical inclusion

    // re + im · i.
    template <std::convertible_to<K> R, std::convertible_to<K> I>
    constexpr complex(R const& re, I const& im) : re_(static_cast<K>(re)), im_(static_cast<K>(im)) {}

    // From any complex type with real() and imag() (std::complex among them), explicitly.
    template <class C>
        requires(!std::same_as<std::remove_cvref_t<C>, complex> && !std::convertible_to<C const&, K> &&
                 requires(C const& c) {
                     { c.real() } -> std::convertible_to<K>;
                     { c.imag() } -> std::convertible_to<K>;
                 })
    constexpr explicit complex(C const& c) : re_(static_cast<K>(c.real())), im_(static_cast<K>(c.imag())) {}

    // To any type built from two parts (std::complex<double> among them), explicitly.
    template <class C>
        requires(!std::same_as<C, complex> && !std::same_as<C, K> && std::constructible_from<C, K const&, K const&>)
    constexpr explicit operator C() const {
        return C(re_, im_);
    }

    constexpr K const& real() const noexcept { return re_; }
    constexpr K const& imag() const noexcept { return im_; }

    // a − bi.
    friend constexpr complex conj(complex const& z) { return complex(z.re_, static_cast<K>(-z.im_)); }

    // |z|² = a² + b², in K.
    friend constexpr K norm(complex const& z) {
        if constexpr (detail::complex_numbers::floating<K>) {
            return detail::complex_numbers::norm(z.re_, z.im_);
        } else {
            return static_cast<K>(static_cast<K>(z.re_ * z.re_) + static_cast<K>(z.im_ * z.im_));
        }
    }

    constexpr complex operator+() const { return *this; }
    constexpr complex operator-() const { return complex(static_cast<K>(-re_), static_cast<K>(-im_)); }

    friend constexpr complex operator+(complex const& z, complex const& w) {
        return complex(static_cast<K>(z.re_ + w.re_), static_cast<K>(z.im_ + w.im_));
    }
    friend constexpr complex operator-(complex const& z, complex const& w) {
        return complex(static_cast<K>(z.re_ - w.re_), static_cast<K>(z.im_ - w.im_));
    }

    // (a + bi)(c + di) = (ac − bd) + (ad + bc)i; K need not commute (a, b on the left).
    friend constexpr complex operator*(complex const& z, complex const& w) {
        if constexpr (detail::complex_numbers::floating<K>) {
            auto const [re, im] = detail::complex_numbers::multiply(z.re_, z.im_, w.re_, w.im_);
            return complex(re, im);
        } else {
            K const ac = z.re_ * w.re_, bd = z.im_ * w.im_, ad = z.re_ * w.im_, bc = z.im_ * w.re_;
            return complex(static_cast<K>(ac - bd), static_cast<K>(ad + bc));
        }
    }

    // z / w = z · conj(w) / |w|².
    friend constexpr complex operator/(complex const& z, complex const& w)
        requires detail::complex_numbers::divisible<K>
    {
        if constexpr (detail::complex_numbers::floating<K>) {
            auto const [re, im] = detail::complex_numbers::divide(z.re_, z.im_, w.re_, w.im_);
            return complex(re, im);
        } else {
            K const n = norm(w);
            K const re = static_cast<K>(z.re_ * w.re_) + static_cast<K>(z.im_ * w.im_);
            K const im = static_cast<K>(z.im_ * w.re_) - static_cast<K>(z.re_ * w.im_);
            return complex(static_cast<K>(re / n), static_cast<K>(im / n));
        }
    }

    constexpr complex& operator+=(complex const& w) { return *this = *this + w; }
    constexpr complex& operator-=(complex const& w) { return *this = *this - w; }
    constexpr complex& operator*=(complex const& w) { return *this = *this * w; }
    constexpr complex& operator/=(complex const& w)
        requires detail::complex_numbers::divisible<K>
    {
        return *this = *this / w;
    }

    // Both parts equal: a bool over K whose == is a bool, a three-valued verdict over certified and
    // computable numbers (lever::tribool).
    friend constexpr auto operator==(complex const& z, complex const& w) { return z.re_ == w.re_ && z.im_ == w.im_; }
    friend constexpr auto operator!=(complex const& z, complex const& w) { return !(z == w); }

private:
    K re_;
    K im_;
};

template <class K>
complex(K, K) -> complex<K>;

// z^n by binary exponentiation, with the operations of complex<K> (design/decisions.md S55): exact over
// exact parts (ℤ[i], ℚ(i), 𝔽ₚ[i]…), enclosed over certified parts, exact over computable ones. z^0 = 1
// (0^0 included). n < 0 when complex<K> divides (a field, or a number type that is not a ring):
// 1/z^|n|, the division of K deciding z = 0 (lever::outside_domain over ℚ); over a ring that is not a
// field, a narrow contract: n ≥ 0. Over float and double: lever::pow of <lever/elementary_functions>, each
// part correctly rounded.
template <class K, std::integral N>
    requires(!std::same_as<std::remove_cv_t<N>, bool> && !detail::complex_numbers::floating<K>)
constexpr complex<K> pow(complex<K> const& z, N n) {
    bool negative = false;
    if constexpr (std::is_signed_v<N>) {
        negative = n < 0;
    }
    if constexpr (!detail::complex_numbers::divisible<K>) {
        LEVER_PRE(!negative);
    }
    using U = std::make_unsigned_t<N>;
    auto e = static_cast<std::uint64_t>(negative ? static_cast<U>(U(0) - static_cast<U>(n)) : static_cast<U>(n));
    complex<K> result(K(1), K(0)), base(z);
    for (; e != 0; e >>= 1) {
        if ((e & 1) != 0) {
            result *= base;
        }
        if (e > 1) {
            base *= base;
        }
    }
    if constexpr (detail::complex_numbers::divisible<K>) {
        if (negative) {
            return complex<K>(K(1), K(0)) / result;
        }
    }
    return result;
}

} // namespace lever

LEVER_FPA_PROTECTED_END
