// lever::crt: the Chinese remainder theorem, over lever::integer (design/decisions.md S43). A system of
// congruences x ≡ rᵢ (mod nᵢ) has either no solution, or one class of solutions modulo lcm(nᵢ): the
// moduli need not be coprime, nor fit in a word.
//
//     auto const x = lever::crt({{2, 3}, {3, 5}, {2, 7}});   // x->residue == 23, x->modulus == 105
//     lever::crt({{1, 4}, {2, 6}});                           // std::nullopt: x odd and x even
//     lever::crt({{3, 4}, {5, 6}});                           // 11 mod 12 (gcd(4, 6) = 2 divides 5 − 3)
//
// Narrow contract: every modulus nᵢ ≥ 1 (LEVER_PRE). The residues rᵢ are any integers. The empty
// system has the solutions ℤ: 0 mod 1. Cost: for k congruences, k extended gcds of integers of the
// size of the moduli, O(k · (m + w)²) for an lcm of m words and moduli of w words.
#pragma once

#include <lever/notions/core/contract.hpp>
#include <lever/notions/integer/integer.hpp>

#include <initializer_list>
#include <optional>
#include <utility>

namespace lever {

// x ≡ residue (mod modulus). The solution of crt has 0 ≤ residue < modulus.
struct congruence {
    integer residue;
    integer modulus;

    friend constexpr bool operator==(congruence const&, congruence const&) = default;
};

namespace detail {

struct bezout_integer {
    integer gcd;         // gcd(a, b) ≥ 0
    integer coefficient; // s with s · a ≡ gcd (mod b)
};

// The extended Euclidean algorithm, for a, b ≥ 0.
constexpr bezout_integer extended_gcd(integer a, integer b) {
    integer s0 = 1, s1 = 0;
    while (!b.is_zero()) {
        integer q = div_euclid(a, b);
        integer r = a - q * b;
        integer s = s0 - q * s1;
        a = std::move(b);
        b = std::move(r);
        s0 = std::move(s1);
        s1 = std::move(s);
    }
    return {std::move(a), std::move(s0)};
}

} // namespace detail

// The solutions of the system: one congruence, or std::nullopt when there is none.
template <class Congruences>
    requires requires(Congruences const& system) {
        { *system.begin() } -> std::convertible_to<congruence const&>;
        system.end();
    }
constexpr std::optional<congruence> crt(Congruences const& system) {
    integer x = 0, m = 1; // the solutions so far: x mod m
    for (congruence const& c : system) {
        LEVER_PRE(sign(c.modulus) > 0);
        integer const r = rem_euclid(c.residue, c.modulus);
        // x + m · t ≡ r (mod nᵢ) ⇔ m · t ≡ r − x: solvable iff g = gcd(m, nᵢ) divides r − x; then
        // t ≡ ((r − x) / g) · s (mod nᵢ / g), with s · m ≡ g (mod nᵢ).
        auto [g, s] = detail::extended_gcd(m, c.modulus);
        integer const difference = r - x;
        if (!rem_euclid(difference, g).is_zero()) {
            return std::nullopt;
        }
        integer const step = div_euclid(c.modulus, g);
        integer const t = rem_euclid(div_euclid(difference, g) * s, step);
        x = x + m * t;
        m = m * step; // lcm(m, nᵢ)
        x = rem_euclid(x, m);
    }
    return congruence{std::move(x), std::move(m)};
}

constexpr std::optional<congruence> crt(std::initializer_list<congruence> system) {
    return crt<std::initializer_list<congruence>>(system);
}

} // namespace lever
