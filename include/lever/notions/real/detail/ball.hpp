// The engine of lever::real (design/decisions.md S17): ball arithmetic in arbitrary precision, in
// the manner of Arb (Johansson, "Arb: efficient arbitrary-precision midpoint-radius interval
// arithmetic", IEEE Transactions on Computers, 2017). A ball [c ± r] has an exact dyadic center
// c = ±m · 2^e (m a lever::big_integers::natural) and a radius r given by an upper bound with a 64-bit
// mantissa, rounded up, or +∞. Every operation returns a ball that contains the exact result for
// every point of its operands' balls: centers are rounded to p bits and the error of that rounding
// is added to the radius. Internal: its form may change without notice.
#pragma once

#include <lever/notions/big_integers/natural.hpp>
#include <lever/notions/big_integers/word.hpp>

#include <bit>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

namespace lever::detail::reals {
namespace bigint = big_integers;

using natural = bigint::natural;
using word = natural::word;

// Precision levels of a reading: 64 · 2^k bits for k < levels (ceiling: 16 384 bits, about 4 900
// decimal digits; beyond it the transcendental functions become too costly). Constants may be
// evaluated at more levels for the reduction of large arguments (cached_levels).
inline constexpr int levels = 9;
inline constexpr int cached_levels = 11;

constexpr std::int64_t precision_of(int level) noexcept { return std::int64_t{64} << level; }

// --- Upper bounds: m · 2^e, m < 2^64, rounded up; or +∞ ------------------------------------------

struct bound {
    word m = 0;
    std::int64_t e = 0;
    bool infinite = false;

    static constexpr bound zero() noexcept { return {}; }
    static constexpr bound unbounded() noexcept { return {0, 0, true}; }
    static constexpr bound power_of_two(std::int64_t k) noexcept { return {1, k, false}; }

    constexpr bool is_zero() const noexcept { return !infinite && m == 0; }

    // The least k with value ≤ 2^k (+∞: the largest int64; 0: the least).
    constexpr std::int64_t log2_ceiling() const noexcept {
        if (infinite) {
            return std::numeric_limits<std::int64_t>::max();
        }
        if (m == 0) {
            return std::numeric_limits<std::int64_t>::min();
        }
        return e + static_cast<std::int64_t>(std::bit_width(m - 1)); // m ≤ 2^bit_width(m − 1)
    }
};

// An upper bound of v · 2^e, v on two words.
constexpr bound bound_up(bigint::detail::double_word v, std::int64_t e) noexcept {
    if (v.high == 0) {
        return {v.low, e, false};
    }
    auto const shift = static_cast<unsigned>(std::bit_width(v.high)); // 1 to 64 bits too many
    word m = 0;
    bool dropped = false;
    if (shift == 64) {
        m = v.high;
        dropped = v.low != 0;
    } else {
        m = (v.low >> shift) | (v.high << (64 - shift));
        dropped = (v.low & ((word{1} << shift) - 1)) != 0;
    }
    std::int64_t exponent = e + static_cast<std::int64_t>(shift);
    if (dropped) {
        ++m;
        if (m == 0) { // 2^64
            m = word{1} << 63;
            ++exponent;
        }
    }
    return {m, exponent, false};
}

constexpr bound add_up(bound const& a, bound const& b) noexcept {
    if (a.infinite || b.infinite) {
        return bound::unbounded();
    }
    if (a.m == 0) {
        return b;
    }
    if (b.m == 0) {
        return a;
    }
    bound const& wide = a.e >= b.e ? a : b;
    bound const& narrow_one = a.e >= b.e ? b : a;
    std::int64_t const gap = wide.e - narrow_one.e;
    if (gap < 64) {
        // Aligned on the lesser exponent: wide.m · 2^gap + narrow_one.m < 2^128.
        auto const d = static_cast<unsigned>(gap);
        word const high = d == 0 ? 0 : wide.m >> (64 - d);
        word const low = wide.m << d;
        word carry = 0;
        word const total = bigint::detail::add_carry(low, narrow_one.m, carry);
        return bound_up({total, high + carry}, narrow_one.e);
    }
    // the narrow one < 2^(64 + its e) ≤ 2^(wide.e): one unit of the wide one.
    word carry = 0;
    word const total = bigint::detail::add_carry(wide.m, 1, carry);
    return bound_up({total, carry}, wide.e);
}

constexpr bound mul_up(bound const& a, bound const& b) noexcept {
    if (a.is_zero() || b.is_zero()) {
        return bound::zero();
    }
    if (a.infinite || b.infinite) {
        return bound::unbounded();
    }
    return bound_up(bigint::detail::multiply(a.m, b.m), a.e + b.e);
}

// An upper bound of a / b, for b a lower bound of a positive divisor.
constexpr bound div_up(bound const& a, bound const& b) {
    if (a.is_zero()) {
        return bound::zero();
    }
    if (a.infinite || b.infinite || b.m == 0) {
        return bound::unbounded();
    }
    // a.m · 2^63 / (b.m · 2^s), b.m · 2^s ≥ 2^63 > a.m / 2: the quotient fits in one word.
    auto const s = static_cast<unsigned>(std::countl_zero(b.m));
    word const divisor = b.m << s;
    auto const [quotient, remainder] = bigint::detail::divide({a.m << 63, a.m >> 1}, divisor);
    word carry = 0;
    word const q = bigint::detail::add_carry(quotient, remainder != 0 ? 1 : 0, carry);
    return bound_up({q, carry}, a.e - 63 - b.e + static_cast<std::int64_t>(s));
}

// --- Exact dyadic numbers: ±m · 2^e ------------------------------------------------------------

struct dyadic {
    bool negative = false; // never true for zero
    natural m;
    std::int64_t e = 0;

    constexpr bool is_zero() const noexcept { return m.is_zero(); }

    // 2^top ≤ |x| < 2^(top + 1); x ≠ 0.
    constexpr std::int64_t top() const noexcept { return e + static_cast<std::int64_t>(m.bit_length()) - 1; }

    friend constexpr dyadic operator-(dyadic x) noexcept {
        x.negative = !x.negative && !x.is_zero();
        return x;
    }
};

constexpr dyadic make_dyadic(bool negative, natural m, std::int64_t e) {
    bool const zero = m.is_zero();
    return {negative && !zero, std::move(m), zero ? 0 : e};
}

constexpr dyadic of_word(bool negative, word m) { return make_dyadic(negative, natural(m), 0); }

// The exact value of a finite binary32 or binary64 number.
template <class F>
constexpr dyadic of_binary(F x) {
    using bits_t = std::conditional_t<sizeof(F) == 8, std::uint64_t, std::uint32_t>;
    constexpr int fraction = std::numeric_limits<F>::digits - 1;            // 52, 23
    constexpr int bias = std::numeric_limits<F>::max_exponent - 1 + fraction; // 1075, 150
    auto const pattern = std::bit_cast<bits_t>(x);
    bool const negative = (pattern >> (8 * sizeof(F) - 1)) != 0;
    auto const biased = static_cast<int>((pattern >> fraction) & ((bits_t{1} << (8 * sizeof(F) - 1 - fraction)) - 1));
    word m = static_cast<word>(pattern & ((bits_t{1} << fraction) - 1));
    std::int64_t e = 1 - bias; // subnormal
    if (biased != 0) {
        m |= word{1} << fraction;
        e = biased - bias;
    }
    return make_dyadic(negative, natural(m), e);
}

// The 64 leading bits of a nonzero m, and whether a nonzero bit lies below them.
constexpr word head_of(natural const& m, std::size_t length) {
    return length <= 64 ? m.words()[0] : (m >> (length - 64)).words()[0];
}

// Upper and lower bounds of |x|.
constexpr bound magnitude_up(dyadic const& x) {
    if (x.is_zero()) {
        return {};
    }
    std::size_t const length = x.m.bit_length();
    if (length <= 64) {
        return {x.m.words()[0], x.e, false};
    }
    std::size_t const dropped = length - 64;
    word const head = head_of(x.m, length);
    bool const rest = x.m.trailing_zeros() < dropped;
    word carry = 0;
    word const m = bigint::detail::add_carry(head, rest ? 1 : 0, carry);
    return bound_up({m, carry}, x.e + static_cast<std::int64_t>(dropped));
}

constexpr bound magnitude_down(dyadic const& x) {
    if (x.is_zero()) {
        return {};
    }
    std::size_t const length = x.m.bit_length();
    std::int64_t const dropped = length <= 64 ? 0 : static_cast<std::int64_t>(length - 64);
    return {head_of(x.m, length), x.e + dropped, false};
}

constexpr dyadic to_dyadic(bound const& r) { return make_dyadic(false, natural(r.m), r.e); }

// a + b, exactly.
constexpr dyadic add(dyadic const& a, dyadic const& b) {
    if (a.is_zero()) {
        return b;
    }
    if (b.is_zero()) {
        return a;
    }
    std::int64_t const e = a.e < b.e ? a.e : b.e;
    natural const am = a.m << static_cast<std::size_t>(a.e - e);
    natural const bm = b.m << static_cast<std::size_t>(b.e - e);
    if (a.negative == b.negative) {
        return make_dyadic(a.negative, am + bm, e);
    }
    if (am >= bm) {
        return make_dyadic(a.negative, am - bm, e);
    }
    return make_dyadic(b.negative, bm - am, e);
}

constexpr dyadic mul(dyadic const& a, dyadic const& b) {
    if (a.is_zero() || b.is_zero()) {
        return {};
    }
    return make_dyadic(a.negative != b.negative, a.m * b.m, a.e + b.e);
}

constexpr std::strong_ordering compare(dyadic const& a, dyadic const& b) {
    dyadic const d = add(a, -b);
    if (d.is_zero()) {
        return std::strong_ordering::equal;
    }
    return d.negative ? std::strong_ordering::less : std::strong_ordering::greater;
}

// x rounded to nearest on p bits (ties away from zero), and an upper bound of the error (zero when
// the rounding is exact).
struct rounded {
    dyadic value;
    bound error;
};

constexpr rounded round(dyadic const& x, std::int64_t p) {
    std::size_t const length = x.m.bit_length();
    auto const precision = static_cast<std::size_t>(p);
    if (length <= precision) {
        return {x, {}};
    }
    std::size_t const drop = length - precision;
    if (x.m.trailing_zeros() >= drop) { // the dropped bits are zero: exact
        return {make_dyadic(x.negative, x.m >> drop, x.e + static_cast<std::int64_t>(drop)), {}};
    }
    natural kept = x.m >> drop;
    if (x.m.bit(drop - 1)) {
        kept += natural(1);
    }
    std::int64_t const e = x.e + static_cast<std::int64_t>(drop);
    return {make_dyadic(x.negative, std::move(kept), e), bound::power_of_two(e - 1)}; // half a unit
}

// n / d on p bits (d ≠ 0), and an upper bound of the error.
constexpr rounded divide(dyadic const& n, dyadic const& d, std::int64_t p) {
    if (n.is_zero()) {
        return {};
    }
    std::int64_t const shift = p + 2 + static_cast<std::int64_t>(d.m.bit_length()) -
                               static_cast<std::int64_t>(n.m.bit_length());
    natural const numerator = shift > 0 ? n.m << static_cast<std::size_t>(shift) : n.m;
    auto const [q, r] = bigint::divide(numerator, d.m);
    std::int64_t const e = n.e - d.e - (shift > 0 ? shift : 0);
    rounded result = round(make_dyadic(n.negative != d.negative, q, e), p);
    if (!r.is_zero()) {
        result.error = add_up(result.error, bound::power_of_two(e)); // the truncated quotient
    }
    return result;
}

// ⌊√n⌋, by Newton's iteration on integers from an upper bound: x ← ⌊(x + ⌊n / x⌋) / 2⌋ decreases
// to ⌊√n⌋ (Brent and Zimmermann, Modern Computer Arithmetic, 2010, algorithm 1.13).
constexpr natural isqrt(natural const& n) {
    if (n.is_zero()) {
        return n;
    }
    natural x = natural(1) << ((n.bit_length() + 1) / 2 + 1);
    for (;;) {
        natural y = (x + n / x) >> 1;
        if (y >= x) {
            return x;
        }
        x = std::move(y);
    }
}

// √x on p bits (x ≥ 0), and an upper bound of the error.
constexpr rounded sqrt(dyadic const& x, std::int64_t p) {
    if (x.is_zero()) {
        return {};
    }
    // m · 2^e = (m · 2^s) · 2^(e − s), e − s even, m · 2^s of at least 2p + 4 bits.
    std::int64_t shift = 2 * (p + 2) - static_cast<std::int64_t>(x.m.bit_length());
    if (shift < 0) {
        shift = 0;
    }
    if ((x.e - shift) % 2 != 0) {
        ++shift;
    }
    natural const radicand = x.m << static_cast<std::size_t>(shift);
    natural const root = isqrt(radicand);
    std::int64_t const e = (x.e - shift) / 2;
    rounded result = round(make_dyadic(false, root, e), p);
    if (root * root != radicand) {
        result.error = add_up(result.error, bound::power_of_two(e)); // the truncated root
    }
    return result;
}

// --- Balls ---------------------------------------------------------------------------------------

struct ball {
    dyadic center;
    bound radius;

    static constexpr ball exact(dyadic c) { return {std::move(c), {}}; }
    static constexpr ball unbounded() { return {{}, bound::unbounded()}; }

    constexpr bool is_exact() const noexcept { return radius.is_zero(); }
};

constexpr ball operator-(ball b) {
    b.center = -b.center;
    return b;
}

// The exact bounds c − r and c + r of a bounded ball.
struct ends {
    dyadic low;
    dyadic high;
};

constexpr ends ends_of(ball const& b) {
    dyadic const r = to_dyadic(b.radius);
    return {add(b.center, -r), add(b.center, r)};
}

// An upper bound of |x| over the ball.
constexpr bound upper_abs(ball const& b) { return add_up(magnitude_up(b.center), b.radius); }

// The sign of every point of the ball: 1 (all > 0), −1 (all < 0), 0 (the exact point 0), 2 (not
// decided: the ball contains 0 and another point, or is unbounded).
constexpr int sign_of(ball const& b) {
    if (b.radius.infinite) {
        return 2;
    }
    if (b.radius.is_zero()) {
        return b.center.is_zero() ? 0 : b.center.negative ? -1 : 1;
    }
    auto const [low, high] = ends_of(b);
    if (!low.negative && !low.is_zero()) {
        return 1;
    }
    if (high.negative) {
        return -1;
    }
    return 2;
}

// The scale of the balls: exponents stay within ±2^60, so that no sum of two overflows. A product or
// a quotient beyond it (a value near 2^(±2^60)) is unbounded: its read is undecidable, never wrong.
inline constexpr std::int64_t largest_exponent = std::int64_t{1} << 60;

constexpr bool beyond_scale(ball const& b) noexcept {
    auto const outside = [](std::int64_t e) { return e > largest_exponent || e < -largest_exponent; };
    return outside(b.center.e) || (!b.center.is_zero() && outside(b.center.top())) ||
           (!b.radius.infinite && b.radius.m != 0 && outside(b.radius.e));
}

// a + b with the center on p bits. When one center lies far below the other's last bit, it joins
// the radius instead of being added exactly (no shift by a huge exponent gap).
constexpr ball add(ball const& a, ball const& b, std::int64_t p) {
    if (a.radius.infinite || b.radius.infinite || beyond_scale(a) || beyond_scale(b)) {
        return ball::unbounded();
    }
    bound const radii = add_up(a.radius, b.radius);
    if (!a.center.is_zero() && !b.center.is_zero()) {
        std::int64_t const gap = a.center.top() - b.center.top();
        if (gap > p + 2 || -gap > p + 2) {
            ball const& large = gap > 0 ? a : b;
            ball const& small = gap > 0 ? b : a;
            auto [c, error] = round(large.center, p);
            return {std::move(c), add_up(add_up(radii, error), magnitude_up(small.center))};
        }
    }
    auto [c, error] = round(add(a.center, b.center), p);
    return {std::move(c), add_up(radii, error)};
}

// |xy − cₐc_b| ≤ |cₐ| r_b + |c_b| rₐ + rₐ r_b.
constexpr ball mul(ball const& a, ball const& b, std::int64_t p) {
    if (a.radius.infinite || b.radius.infinite || beyond_scale(a) || beyond_scale(b)) {
        return ball::unbounded();
    }
    auto [c, error] = round(mul(a.center, b.center), p);
    bound r = add_up(mul_up(magnitude_up(a.center), b.radius), mul_up(magnitude_up(b.center), a.radius));
    r = add_up(add_up(r, mul_up(a.radius, b.radius)), error);
    return {std::move(c), r};
}

// a / b; unbounded when b may contain 0 at this precision.
constexpr ball div(ball const& a, ball const& b, std::int64_t p) {
    if (a.radius.infinite || b.radius.infinite || b.center.is_zero() || beyond_scale(a) || beyond_scale(b)) {
        return ball::unbounded();
    }
    dyadic const modulus = make_dyadic(false, b.center.m, b.center.e);  // |c_b|
    dyadic const gap = add(modulus, -to_dyadic(b.radius));              // |c_b| − r_b, exact
    if (gap.negative || gap.is_zero()) {
        return ball::unbounded();
    }
    auto [c, error] = divide(a.center, b.center, p);
    // |x/y − cₐ/c_b| ≤ (|cₐ| r_b + |c_b| rₐ) / (|c_b| (|c_b| − r_b)): two divisions by lower bounds.
    bound const numerator =
        add_up(mul_up(magnitude_up(a.center), b.radius), mul_up(magnitude_up(b.center), a.radius));
    bound const r = numerator.is_zero()
                        ? bound::zero()
                        : div_up(div_up(numerator, magnitude_down(b.center)), magnitude_down(gap));
    return {std::move(c), add_up(r, error)};
}

// √a for a ball whose points are all ≥ 0 (otherwise unbounded: the caller decides the domain). A
// ball [0, h] gives the ball [0, √h], centered at its middle.
constexpr ball sqrt(ball const& a, std::int64_t p) {
    if (a.radius.infinite) {
        return ball::unbounded();
    }
    if (a.radius.is_zero()) {
        if (a.center.negative) {
            return ball::unbounded();
        }
        auto [s, error] = sqrt(a.center, p);
        return {std::move(s), error};
    }
    auto const [low, high] = ends_of(a);
    if (low.negative) {
        return ball::unbounded();
    }
    if (low.is_zero()) {
        auto const [s, error] = sqrt(high, p);
        bound const upper = add_up(magnitude_up(s), error);
        bound const half{upper.m, upper.e - 1, false};
        return {to_dyadic(half), half};
    }
    auto [s, error] = sqrt(a.center, p);
    // |√x − √c| ≤ r / (√(c − r) + √c) ≤ r / √(c − r), √(c − r) bounded below on 64 bits.
    auto const [root, root_error] = sqrt(low, 64);
    dyadic const root_low = add(root, -to_dyadic(root_error));
    if (root_low.negative || root_low.is_zero()) {
        return ball::unbounded();
    }
    return {std::move(s), add_up(div_up(a.radius, magnitude_down(root_low)), error)};
}

// b · 2^k, exactly.
constexpr ball scaled(ball b, std::int64_t k) {
    if (!b.center.is_zero()) {
        b.center.e += k;
    }
    if (!b.radius.infinite && b.radius.m != 0) {
        b.radius.e += k;
    }
    return b;
}

constexpr ball integer_ball(std::int64_t n) {
    word const magnitude = n < 0 ? word{0} - static_cast<word>(n) : static_cast<word>(n);
    return ball::exact(of_word(n < 0, magnitude));
}

constexpr ball widened(ball b, bound const& error) {
    b.radius = add_up(b.radius, error);
    return b;
}

} // namespace lever::detail::reals
