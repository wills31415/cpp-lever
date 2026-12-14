// lever::modular<n>: the integers modulo n, ℤ/nℤ, for a modulus 1 ≤ n < 2^64 known at compile time; a
// field, 𝔽ₙ, when n is prime (decided at compile time by lever::is_prime), a commutative ring
// otherwise. Exact; regular; constexpr (design/decisions.md S43).
//
//     lever::modular<7> const a = 3, b = 5;
//     a * b == 1 && 1 / a == 5 && pow(a, 6) == 1;          // 𝔽₇, Fermat
//     lever::modular<12> const c = -1;                     // 11: the residue of −1
//     is_unit(c) && !is_unit(lever::modular<12>(4));        // 4 shares the factor 2 with 12
//     lever::modular<1'000'000'007> d = lever::integer(10) * lever::integer(10'000'000'000); // reduced
//
// A residue is held by its representative in [0, n) (value()): == is the equality of ℤ/nℤ; there is
// no order (ℤ/nℤ is not an ordered ring). The canonical map ℤ → ℤ/nℤ is a conversion: every machine
// integer (a negative value has its residue: −1 is n − 1) and every lever::integer convert
// implicitly, and mix in every operation. Floating-point values never do (refused at compile time).
//
// Division: `/` in a field (b = 0 throws lever::outside_domain, as rational's 1/0); in a ring,
// inverse(a) exists for the units, is_unit(a) ⇔ gcd(a, n) = 1, and inverse throws
// lever::outside_domain otherwise (charter §4.4, case 3: the result is absent from the type).
// pow(a, k) for every machine integer k, negative k through the inverse (0^0 = 1).
//
// Costs: +, −, == O(1); · O(1) (a product of words reduced by a division of a double word; one word
// when n ≤ 2^32); inverse O(log n) products (extended Euclid); pow O(log |k|) products; conversion
// of a lever::integer of m words O(m). Every contract is wide.
#pragma once

#include <lever/notions/algebra/structures.hpp>
#include <lever/notions/core/outside_domain.hpp>
#include <lever/notions/integer/integer.hpp>
#include <lever/notions/modular/prime.hpp>

#include <concepts>
#include <cstdint>
#include <type_traits>

namespace lever {

template <std::uint64_t n>
    requires(n >= 1)
class modular {
public:
    // ℤ/nℤ is a field exactly when n is prime; ℤ/1ℤ is the zero ring (0 = 1).
    using lever_structure = std::conditional_t<is_prime(n), structures::field, structures::commutative_ring>;

    static constexpr std::uint64_t modulus = n;

    // Zero.
    constexpr modular() noexcept = default;

    // The residue of a machine integer.
    template <detail::machine_integer I>
        requires(sizeof(I) <= sizeof(std::uint64_t))
    constexpr modular(I value) noexcept : value_(reduce(value)) {} // implicit: ℤ → ℤ/nℤ

    // The residue of an integer, word by word (Horner in base 2^64).
    constexpr modular(integer const& value) : value_(0) { // implicit: ℤ → ℤ/nℤ
        auto const& words = value.magnitude().words();
        for (std::size_t i = words.size(); i-- > 0;) {
            value_ = n == 1 ? 0 : big_integers::detail::divide({words[i], value_}, n).remainder;
        }
        if (sign(value) < 0 && value_ != 0) {
            value_ = n - value_;
        }
    }

    // A floating-point value never converts to a residue (0.5 has none, and a double carries no
    // guarantee): convert an integral one with lever::integer(x) first. The name of the parameter is
    // the reason, so that every compiler prints it.
    template <std::floating_point floating_point_values_do_not_mix_with_residues>
    modular(floating_point_values_do_not_mix_with_residues) = delete;
#define LEVER_MODULAR_REFUSE_FLOATING(op)                                                                    \
    template <std::floating_point floating_point_values_do_not_mix_with_residues>                          \
    friend modular operator op(modular const&, floating_point_values_do_not_mix_with_residues) = delete;   \
    template <std::floating_point floating_point_values_do_not_mix_with_residues>                          \
    friend modular operator op(floating_point_values_do_not_mix_with_residues, modular const&) = delete;   \
    template <std::floating_point floating_point_values_do_not_mix_with_residues>                          \
    modular& operator op##=(floating_point_values_do_not_mix_with_residues) = delete;
    LEVER_MODULAR_REFUSE_FLOATING(+)
    LEVER_MODULAR_REFUSE_FLOATING(-)
    LEVER_MODULAR_REFUSE_FLOATING(*)
    LEVER_MODULAR_REFUSE_FLOATING(/)
#undef LEVER_MODULAR_REFUSE_FLOATING
    template <std::floating_point floating_point_values_do_not_mix_with_residues>
    friend bool operator==(modular const&, floating_point_values_do_not_mix_with_residues) = delete;

    // The representative in [0, n).
    constexpr std::uint64_t value() const noexcept { return value_; }

    constexpr modular operator+() const noexcept { return *this; }
    constexpr modular operator-() const noexcept { return from(value_ == 0 ? 0 : n - value_); }

    constexpr modular& operator+=(modular const& b) noexcept {
        value_ = detail::add_mod(value_, b.value_, n);
        return *this;
    }
    constexpr modular& operator-=(modular const& b) noexcept {
        value_ = detail::subtract_mod(value_, b.value_, n);
        return *this;
    }
    constexpr modular& operator*=(modular const& b) {
        value_ = detail::multiply_mod(value_, b.value_, n);
        return *this;
    }
    // b = 0: lever::outside_domain.
    constexpr modular& operator/=(modular const& b)
        requires(is_prime(n))
    {
        return *this *= inverse(b);
    }

    friend constexpr modular operator+(modular a, modular const& b) noexcept { return a += b; }
    friend constexpr modular operator-(modular a, modular const& b) noexcept { return a -= b; }
    friend constexpr modular operator*(modular a, modular const& b) { return a *= b; }
    friend constexpr modular operator/(modular a, modular const& b)
        requires(is_prime(n))
    {
        return a /= b;
    }

    friend constexpr bool operator==(modular const&, modular const&) = default;

    // Whether a is a unit: gcd(a, n) = 1 (in a field, a ≠ 0; in the zero ring, 0 = 1 is one).
    friend constexpr bool is_unit(modular const& a) { return euclid(a.value_).gcd == 1; }

    // The inverse of a unit a; lever::outside_domain otherwise.
    friend constexpr modular inverse(modular const& a) {
        auto const [divisor, coefficient] = euclid(a.value_);
        if (divisor != 1) {
            throw lever::outside_domain("lever::modular: the residue is not a unit, it has no inverse");
        }
        return from(coefficient);
    }

    // a^k; for k < 0, (a^−1)^|k|, a unit required (lever::outside_domain otherwise). 0^0 = 1.
    template <detail::machine_integer K>
        requires(sizeof(K) <= sizeof(std::uint64_t))
    friend constexpr modular pow(modular const& a, K k) {
        using U = std::make_unsigned_t<K>;
        auto e = static_cast<U>(k);
        modular base = a;
        if constexpr (std::is_signed_v<K>) {
            if (k < 0) {
                base = inverse(a);
                e = static_cast<U>(U(0) - e); // |k|, also for the most negative value
            }
        }
        return from(detail::power_mod(base.value_, static_cast<std::uint64_t>(e), n));
    }

private:
    static constexpr modular from(std::uint64_t representative) noexcept {
        modular r;
        r.value_ = representative;
        return r;
    }

    template <class I>
    static constexpr std::uint64_t reduce(I value) noexcept {
        using U = std::make_unsigned_t<I>;
        if constexpr (std::is_signed_v<I>) {
            if (value < 0) {
                auto const m = static_cast<std::uint64_t>(static_cast<U>(U(0) - static_cast<U>(value)));
                std::uint64_t const r = m % n;
                return r == 0 ? 0 : n - r;
            }
        }
        return static_cast<std::uint64_t>(value) % n;
    }

    struct bezout {
        std::uint64_t gcd;         // gcd(a, n)
        std::uint64_t coefficient; // c with c · a ≡ gcd (mod n), in [0, n)
    };

    // The extended Euclidean algorithm on (n, a), its coefficients of a kept modulo n (they would
    // overflow a signed word when n > 2^63).
    static constexpr bezout euclid(std::uint64_t a) {
        std::uint64_t r0 = n, r1 = a, t0 = 0, t1 = 1 % n;
        while (r1 != 0) {
            std::uint64_t const q = r0 / r1;
            std::uint64_t const r2 = r0 - q * r1;
            // q ≤ n, and q = n only when r1 = 1, r0 = n: then t0 − q · t1 ≡ t0 (mod n).
            std::uint64_t const t2 = detail::subtract_mod(t0, detail::multiply_mod(q % n, t1, n), n);
            r0 = r1;
            r1 = r2;
            t0 = t1;
            t1 = t2;
        }
        return {r0, t0};
    }

    std::uint64_t value_ = 0;
};

// In 𝔽ₚ, −1 is a square exactly when p = 2 (−1 = 1) or p ≡ 1 (mod 4) (Euler's criterion): 𝔽ₚ[i] is
// the field 𝔽ₚ² when p ≡ 3 (mod 4), a ring with zero divisors otherwise (design/decisions.md S45).
template <std::uint64_t p>
    requires(is_prime(p))
struct minus_one_is_square<modular<p>> {
    static constexpr bool value = p == 2 || p % 4 == 1;
};

} // namespace lever
