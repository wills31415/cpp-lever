// Support of the certified tests: enclosures from computed bounds (the library's access, never a
// user's), the tightest outward rounding of an exact rational computed independently of
// lever::certified (from the correctly rounded conversion of lever::rational and exact comparisons),
// and samples drawn from counter-based streams (charter R1).
#pragma once

#include <lever/certified>
#include <lever/notions/core/mix.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>
#include <lever/rational>

#include <bit>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace lever::test {

template <class F>
constexpr certified<F> enclosure(F low, F high) {
    return lever::detail::certified_access::from_bounds(low, high);
}

template <class F>
constexpr bool same_bounds(certified<F> const& x, F low, F high) {
    return x.lower() == low && x.upper() == high;
}

template <class F>
constexpr bool same_bounds(certified<F> const& x, certified<F> const& y) {
    return same_bounds(x, y.lower(), y.upper());
}

// No bound is −0 (the bounds are cleaned to +0).
template <class F>
constexpr bool clean(certified<F> const& x) {
    using lever::floating_point_arithmetic::detail::is_zero;
    using lever::floating_point_arithmetic::detail::sign_bit;
    return !(is_zero(x.lower()) && sign_bit(x.lower())) && !(is_zero(x.upper()) && sign_bit(x.upper()));
}

// The greatest F ≤ q and the least F ≥ q (±∞ beyond the range on the open side).
template <class F>
F round_down(rational const& q) {
    F const r = static_cast<F>(q);
    if (r == std::numeric_limits<F>::infinity()) {
        return std::numeric_limits<F>::max();
    }
    if (r == -std::numeric_limits<F>::infinity()) {
        return r;
    }
    return rational(r) <= q ? r : lever::floating_point_arithmetic::predecessor(r);
}

template <class F>
F round_up(rational const& q) {
    return -round_down<F>(-q);
}

// The tightest enclosure of the exact set [low, high].
template <class F>
bool tightest(certified<F> const& x, rational const& low, rational const& high) {
    F const a = round_down<F>(low);
    F const b = round_up<F>(high);
    return x.lower() == a && x.upper() == b;
}

// A floating-point number of F drawn from u: every binade, subnormals and zeros included, both signs.
template <class F>
F drawn(std::uint64_t u) {
    using bits = std::conditional_t<std::is_same_v<F, double>, std::uint64_t, std::uint32_t>;
    constexpr int width = static_cast<int>(8 * sizeof(F));
    constexpr int fraction = std::numeric_limits<F>::digits - 1;
    constexpr std::uint64_t exponents = std::uint64_t{1} << (width - 1 - fraction); // 2^11, 2^8
    std::uint64_t const kind = lever::mix(u, 1) % 16;
    std::uint64_t const significand = lever::mix(u, 2) & ((std::uint64_t{1} << fraction) - 1);
    std::uint64_t exponent = 0;
    if (kind == 0) {
        return F(0);
    }
    if (kind == 1) {
        exponent = 0; // subnormal
    } else if (kind == 2) {
        exponent = exponents - 2 - lever::mix(u, 3) % 4; // near the overflow threshold
    } else if (kind < 8) {
        exponent = exponents / 2 - 30 + lever::mix(u, 3) % 60; // moderate magnitudes
    } else {
        exponent = 1 + lever::mix(u, 3) % (exponents - 2); // any finite binade
    }
    auto const pattern = static_cast<bits>((exponent << fraction) | significand);
    F const x = std::bit_cast<F>(pattern);
    return (lever::mix(u, 4) & 1) != 0 ? -x : x;
}

// A finite enclosure drawn from u: a point (one case in four), two neighbours, or two drawn bounds.
template <class F>
certified<F> drawn_enclosure(std::uint64_t u) {
    F a = drawn<F>(lever::mix(u, 10));
    switch (lever::mix(u, 11) % 4) {
    case 0: return enclosure(a, a);
    case 1: return a == std::numeric_limits<F>::max() ? enclosure(a, a) : enclosure(a, lever::floating_point_arithmetic::successor(a));
    default: break;
    }
    F b = drawn<F>(lever::mix(u, 12));
    if (lever::mix(u, 13) % 3 == 0) { // nearby bounds: same magnitude
        b = a + a * F(0.25);
        if (!(b == b) || b == std::numeric_limits<F>::infinity() || b == -std::numeric_limits<F>::infinity()) {
            b = a;
        }
    }
    if (b < a) {
        F const t = a;
        a = b;
        b = t;
    }
    return enclosure(a == 0 ? F(0) : a, b == 0 ? F(0) : b);
}

} // namespace lever::test
