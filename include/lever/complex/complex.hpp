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
// zero part has the sign IEEE arithmetic gives the textbook formula (+0 where it gives NaN). Exact products (two_product)
// and a correctly rounded sum (fpa::sum) when no product underflows; exact rational arithmetic
// otherwise and for the division (slower: about a microsecond). With an infinite or NaN part: the
// textbook formula in IEEE arithmetic, and for the division the recovery of infinities of C's
// Annex G (a nonzero number over zero is infinite, a finite number over an infinite one is zero).
//
// Costs: O(1) operations of K for +, −, ·; / and norm a few more. Every contract is K's.
#pragma once

#include <lever/algebra/structures.hpp>
#include <lever/fpa/error_free.hpp>
#include <lever/fpa/representation.hpp>
#include <lever/fpa/sum.hpp>
#include <lever/rational/rational.hpp>

#include <bit>
#include <concepts>
#include <type_traits>

// The floating-point code keeps its precise semantics under any compiler option (charter §4.1; the
// protected region of fpa, <lever/fpa/environment.hpp>).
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

// x · y + s · u · v correctly rounded, s = ±1, all finite.
template <floating T>
constexpr T dot(T x, T y, T u, T v, bool subtract, T zero) {
    if (fpa::detail::two_product_applies(x, y) && fpa::detail::two_product_applies(u, v)) {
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

// (a + bi) / (c + di): ((ac + bd) + (bc − ad)i) / (c² + d²), exactly, each part rounded once.
template <floating T>
constexpr parts<T> divide(T a, T b, T c, T d) {
    T const infinity = std::bit_cast<T>(fpa::detail::infinity_bits<T>);
    bool const denominator_zero = fpa::detail::is_zero(c) && fpa::detail::is_zero(d);
    if (finite(a, b, c, d) && !denominator_zero) {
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

} // namespace lever

LEVER_FPA_PROTECTED_END
