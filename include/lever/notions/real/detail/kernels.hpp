// Elementary functions and constants in arbitrary precision, on the balls of lever::real (in the domain real
// since design/decisions.md S53: they need nothing of lever/elementary_functions)
// (design/decisions.md S17): each result contains the exact value for every point of the argument's
// ball; the remainders of the truncated series are bounded separately and added to the radius. The
// number of terms and every reduction are chosen with integer arithmetic only, so that the balls are
// the same on every platform (charter R1, R3).
//
//   π      Machin: 16 atan(1/5) − 4 atan(1/239), in fixed point (one division by a word per term)
//   ln 2   2 atanh(1/3), in fixed point
//   e      Σ 1/n!, in fixed point
//   exp    x = k ln 2 + t, t / 2^s, Taylor, s squarings, · 2^k
//   log    x = m 2^e, m^(1/2^j) by square roots, 2^(j+1) atanh((m − 1)/(m + 1)) + e ln 2
//   sin, cos   x = k π/2 + t, the Taylor series of sin t or cos t by quadrant
//   atan   j reductions y ← y / (1 + √(1 + y²)), then the series
//   atan2  by quadrant: atan(y/x), ± π, ± π/2 − atan(x/y)
//   pow    exp(y log x)
//
// The reductions take π and ln 2 with as many more bits as the argument has before the point: every
// finite double is reduced (sin(10^300) is correctly rounded). Beyond 2^1100 for sin and cos, and
// 2^60 for exp, a ball without bound.
#pragma once

#include <lever/notions/big_integers/natural.hpp>
#include <lever/notions/core/outside_domain.hpp>
#include <lever/notions/real/detail/ball.hpp>
#include <lever/notions/real/real.hpp>

#include <cstdint>

namespace lever::detail::reals::kernels {
namespace bigint = big_integers;

using ::lever::detail::reals::add;
using ::lever::detail::reals::ball;
using ::lever::detail::reals::bound;
using ::lever::detail::reals::bound_up;
using ::lever::detail::reals::constant_node;
using ::lever::detail::reals::div;
using ::lever::detail::reals::dyadic;
using ::lever::detail::reals::ends_of;
using ::lever::detail::reals::integer_ball;
using ::lever::detail::reals::make_dyadic;
using ::lever::detail::reals::mul;
using ::lever::detail::reals::natural;
using ::lever::detail::reals::scaled;
using ::lever::detail::reals::sign_of;
using ::lever::detail::reals::sqrt;
using ::lever::detail::reals::upper_abs;
using ::lever::detail::reals::widened;
using ::lever::detail::reals::word;

// ⌊√n⌋ of a small n ≥ 0 (a precision).
constexpr std::int64_t small_root(std::int64_t n) noexcept {
    std::int64_t r = 0;
    while ((r + 1) * (r + 1) <= n) {
        ++r;
    }
    return r;
}

// ⌈log2 |x|⌉ over the ball, at least `floor_value` (a larger upper bound is still one).
constexpr std::int64_t log2_upper(ball const& b, std::int64_t floor_value) {
    std::int64_t const l = upper_abs(b).log2_ceiling();
    return l < floor_value ? floor_value : l;
}

// A lower bound of log2(n!): Σ ⌊log2 i⌋.
constexpr std::int64_t log2_factorial_down(std::int64_t n) noexcept {
    std::int64_t total = 0;
    for (std::int64_t i = 2; i <= n; ++i) {
        total += static_cast<std::int64_t>(std::bit_width(static_cast<std::uint64_t>(i))) - 1;
    }
    return total;
}

// 2^k, or 0 when the series' argument is exactly 0 (every omitted term is then 0).
constexpr bound remainder(bool exact_zero, std::int64_t k) noexcept {
    return exact_zero ? bound::zero() : bound::power_of_two(k);
}

constexpr bool is_exact_zero(ball const& b) noexcept { return b.radius.is_zero() && b.center.is_zero(); }

// The integer nearest to a dyadic x, |x| < 2^62.
constexpr std::int64_t nearest_integer(dyadic const& x) {
    if (x.is_zero()) {
        return 0;
    }
    word magnitude = 0;
    if (x.e >= 0) {
        magnitude = (x.m << static_cast<std::size_t>(x.e)).words()[0];
    } else {
        auto const shift = static_cast<std::size_t>(-x.e);
        natural const kept = x.m >> shift;
        magnitude = (kept.is_zero() ? word{0} : kept.words()[0]) + (x.m.bit(shift - 1) ? word{1} : word{0});
    }
    auto const k = static_cast<std::int64_t>(magnitude);
    return x.negative ? -k : k;
}

// --- Constants, in fixed point: a sum S of terms truncated at 2^−W, and the number of units of
// 2^−W that bound its error ---------------------------------------------------------------------

struct fixed_sum {
    natural value;
    word error;
};

// atan(1/k) (or atanh(1/k)) · 2^W = Σ (∓1)^n / ((2n + 1) k^(2n + 1)), k ≥ 2: P₀ = ⌊2^W / k⌋,
// P_n = ⌊P_{n−1} / k²⌋ (within 4/3 of the true value), each term ⌊P_n / (2n + 1)⌋ (within 7/3), until
// P_N = 0; the omitted terms are below 3/2 in all. Error < 3N + 6 units.
inline fixed_sum arctangent_of_inverse(word k, std::int64_t w, bool hyperbolic) {
    natural p_n = bigint::divide(natural(1) << static_cast<std::size_t>(w), k).quotient;
    word const k2 = k * k;
    natural positive;
    natural negative;
    word n = 0;
    while (!p_n.is_zero()) {
        natural term = bigint::divide(p_n, 2 * n + 1).quotient;
        if (hyperbolic || n % 2 == 0) {
            positive += term;
        } else {
            negative += term;
        }
        p_n = bigint::divide(p_n, k2).quotient;
        ++n;
    }
    return {positive - negative, 3 * n + 6}; // the partial sums of a decreasing alternating series are ≥ 0
}

inline ball fixed_ball(natural value, word error, std::int64_t w) {
    return {make_dyadic(false, std::move(value), -w), bound_up({error, 0}, -w)};
}

// π at p bits: Machin's formula.
inline ball pi_kernel(std::int64_t p) {
    std::int64_t const w = p + 32;
    auto const a = arctangent_of_inverse(5, w, false);
    auto const b = arctangent_of_inverse(239, w, false);
    return fixed_ball((a.value << 4) - (b.value << 2), 16 * a.error + 4 * b.error, w);
}

// ln 2 = 2 atanh(1/3).
inline ball ln2_kernel(std::int64_t p) {
    std::int64_t const w = p + 32;
    auto const a = arctangent_of_inverse(3, w, true);
    return fixed_ball(a.value << 1, 2 * a.error, w);
}

// e = Σ 1/n!: P₀ = 2^W, P_n = ⌊P_{n−1} / n⌋ (within 2 of the true value), until P_N = 0; the omitted
// terms are below 4 in all. Error < 2N + 4 units.
inline ball e_kernel(std::int64_t p) {
    std::int64_t const w = p + 32;
    natural term = natural(1) << static_cast<std::size_t>(w);
    natural total = term;
    word n = 1;
    while (!term.is_zero()) {
        term = bigint::divide(term, n).quotient;
        total += term;
        ++n;
    }
    return fixed_ball(std::move(total), 2 * n + 4, w);
}

inline constinit constant_node const pi_node{&pi_kernel};
inline constinit constant_node const ln2_node{&ln2_kernel};
inline constinit constant_node const e_node{&e_kernel};

inline ball pi_at(std::int64_t w) { return pi_node.at_least(w); }
inline ball ln2_at(std::int64_t w) { return ln2_node.at_least(w); }

// --- Series on balls ---------------------------------------------------------------------------------

// atan(y) = Σ (−1)^n y^(2n+1) / (2n + 1) for |y| ≤ 1/2; remainder ≤ |y|^(2N+1).
inline ball atan_series(ball const& y, std::int64_t w) {
    std::int64_t const l = log2_upper(y, -w - 8); // ≤ −1
    std::int64_t n_terms = 1;
    while ((2 * n_terms + 1) * l > -w - 4) {
        ++n_terms;
    }
    ball const y2 = mul(y, y, w);
    ball total = ball::exact({});
    for (std::int64_t n = n_terms - 1; n >= 0; --n) { // Horner: Σ (−1)^n y2^n / (2n + 1)
        ball const term = div(integer_ball(n % 2 == 0 ? 1 : -1), integer_ball(2 * n + 1), w);
        total = add(term, mul(y2, total, w), w);
    }
    return widened(mul(y, total, w), remainder(is_exact_zero(y), (2 * n_terms + 1) * l));
}

// atanh(z) = Σ z^(2n+1) / (2n + 1) for |z| ≤ 1/2; remainder ≤ (4/3) |z|^(2N+1) ≤ 2^(l(2N+1) + 1).
inline ball atanh_series(ball const& z, std::int64_t w) {
    std::int64_t const l = log2_upper(z, -w - 8);
    std::int64_t n_terms = 1;
    while ((2 * n_terms + 1) * l + 1 > -w - 4) {
        ++n_terms;
    }
    ball const z2 = mul(z, z, w);
    ball total = ball::exact({});
    for (std::int64_t n = n_terms - 1; n >= 0; --n) {
        total = add(div(integer_ball(1), integer_ball(2 * n + 1), w), mul(z2, total, w), w);
    }
    return widened(mul(z, total, w), remainder(is_exact_zero(z), (2 * n_terms + 1) * l + 1));
}

// --- Functions ---------------------------------------------------------------------------------------

inline ball exp(ball const& x, std::int64_t p) {
    if (x.radius.infinite) {
        return ball::unbounded();
    }
    if (is_exact_zero(x)) {
        return integer_ball(1);
    }
    std::int64_t const size = upper_abs(x).log2_ceiling();
    if (size > 60) {
        return ball::unbounded(); // |x| > 2^60: e^x beyond every scale
    }
    std::int64_t const s = small_root(p) / 2 + 2;
    std::int64_t const w = p + 32 + s;
    std::int64_t const extra = (size > 0 ? size : 0) + 32;
    // k = the integer nearest to c · log2(e), with log2(e) on 64 bits (any k is correct; a near one
    // makes t small).
    constexpr word log2_e = 0xB8AA'3B29'5C17'F0BC; // ⌊2^63 log2 e⌉
    std::int64_t const k = nearest_integer(mul(x.center, make_dyadic(false, natural(log2_e), -63)));
    ball t = x;
    if (k != 0) {
        t = add(x, -mul(integer_ball(k), ln2_at(w + extra), w + extra), w + extra);
    }
    ball const u = scaled(t, -s);
    std::int64_t const l = log2_upper(u, -w - 8);
    if (l > 0) {
        return ball::unbounded(); // a ball too wide to be reduced
    }
    // Taylor: Σ u^n / n!, N terms; remainder ≤ e |u|^N / N! ≤ 2^(lN + 2 − log2 N!).
    std::int64_t n_terms = 1;
    std::int64_t log_factorial = 0;
    while (n_terms * l - log_factorial + 2 > -w - 4) {
        ++n_terms;
        log_factorial += static_cast<std::int64_t>(std::bit_width(static_cast<std::uint64_t>(n_terms))) - 1;
    }
    ball total = integer_ball(1);
    for (std::int64_t n = n_terms - 1; n >= 1; --n) { // 1 + u/1 (1 + u/2 (1 + …))
        total = add(integer_ball(1), mul(div(u, integer_ball(n), w), total, w), w);
    }
    total = widened(total, remainder(is_exact_zero(u), n_terms * l - log_factorial + 2));
    for (std::int64_t i = 0; i < s; ++i) {
        total = mul(total, total, w);
    }
    return scaled(total, k);
}

// log x: x certainly ≤ 0 throws lever::outside_domain; a ball that contains 0 is unbounded.
inline ball log(ball const& x, std::int64_t p) {
    if (x.radius.infinite) {
        return ball::unbounded();
    }
    auto const [low, high] = ends_of(x);
    if (high.negative || high.is_zero()) {
        throw lever::outside_domain("lever::real: the logarithm of a number <= 0");
    }
    if (low.negative || low.is_zero()) {
        return ball::unbounded();
    }
    std::int64_t const j = small_root(p) / 2 + 2;
    std::int64_t const w = p + 32 + j;
    std::int64_t const e = x.center.top();
    ball m = scaled(x, -e); // about [1, 2)
    for (std::int64_t i = 0; i < j; ++i) {
        m = sqrt(m, w);
        if (m.radius.infinite) {
            return ball::unbounded();
        }
    }
    ball const z = div(add(m, integer_ball(-1), w), add(m, integer_ball(1), w), w);
    if (log2_upper(z, -w - 8) > -1) {
        return ball::unbounded();
    }
    ball result = scaled(atanh_series(z, w), j + 1);
    if (e != 0) {
        result = add(result, mul(integer_ball(e), ln2_at(w + 64), w + 64), w);
    }
    return result;
}

// sin x (cosine = false) or cos x.
inline ball sin_cos(ball const& x, std::int64_t p, bool cosine) {
    if (x.radius.infinite) {
        return ball::unbounded();
    }
    if (x.radius.log2_ceiling() >= 0) {
        return {{}, bound::power_of_two(0)}; // |sin|, |cos| ≤ 1
    }
    if (is_exact_zero(x)) {
        return integer_ball(cosine ? 1 : 0);
    }
    std::int64_t const top = x.center.top();
    if (top > 1100) {
        return ball::unbounded();
    }
    std::int64_t const w = p + 32 + (top > 0 ? top : 0);
    // k = the integer nearest to x / (π/2), exactly, from the center of x · (2/π).
    ball const quarter_turn = scaled(pi_at(w + 64), -1);
    ball const quotient = div(x, quarter_turn, w + 64);
    dyadic const& q = quotient.center;
    natural magnitude;
    if (!q.is_zero()) {
        if (q.e >= 0) {
            magnitude = q.m << static_cast<std::size_t>(q.e);
        } else {
            auto const shift = static_cast<std::size_t>(-q.e);
            magnitude = q.m >> shift;
            if (q.m.bit(shift - 1)) {
                magnitude += natural(1);
            }
        }
    }
    ball t = x;
    int quarter = 0; // k mod 4
    if (!magnitude.is_zero()) {
        t = add(x, -mul(ball::exact(make_dyadic(q.negative, magnitude, 0)), quarter_turn, w + 64), w + 64);
        quarter = static_cast<int>(magnitude.words()[0] & 3);
        if (q.negative) {
            quarter = (4 - quarter) % 4;
        }
    }
    int const quadrant = (quarter + (cosine ? 1 : 0)) % 4;
    bool const use_cosine = quadrant % 2 == 1; // sin(t + qπ/2): sin, cos, −sin, −cos
    std::int64_t const l = log2_upper(t, -w - 8);
    std::int64_t const first = use_cosine ? 0 : 1;
    // Terms t^(first + 2n) / (first + 2n)!, N terms; Lagrange's remainder ≤ |t|^m / m!, m = first + 2N.
    auto const log2_remainder = [&](std::int64_t n) {
        return (first + 2 * n) * l - log2_factorial_down(first + 2 * n);
    };
    std::int64_t n_terms = 1;
    while (log2_remainder(n_terms) > -w - 4) {
        ++n_terms;
    }
    ball const t2 = mul(t, t, w);
    ball total = integer_ball(1);
    for (std::int64_t n = n_terms - 1; n >= 1; --n) { // 1 − t²/(a(a + 1)) (1 − …)
        std::int64_t const a = first + 2 * n - 1;
        ball const factor = div(t2, integer_ball(a * (a + 1)), w);
        total = add(integer_ball(1), -mul(factor, total, w), w);
    }
    if (!use_cosine) {
        total = mul(t, total, w);
    }
    total = widened(total, remainder(is_exact_zero(t), log2_remainder(n_terms)));
    return quadrant >= 2 ? -total : total;
}

inline ball sin(ball const& x, std::int64_t p) { return sin_cos(x, p, false); }
inline ball cos(ball const& x, std::int64_t p) { return sin_cos(x, p, true); }

inline ball atan(ball const& x, std::int64_t p) {
    if (x.radius.infinite) {
        return ball::unbounded();
    }
    if (is_exact_zero(x)) {
        return ball::exact({});
    }
    std::int64_t const j = small_root(p) / 2 + 3;
    std::int64_t const w = p + 32 + j;
    ball y = x;
    for (std::int64_t i = 0; i < j; ++i) { // y ← y / (1 + √(1 + y²)): atan(y) / 2
        ball const root = sqrt(add(integer_ball(1), mul(y, y, w), w), w);
        if (root.radius.infinite) {
            return ball::unbounded();
        }
        y = div(y, add(integer_ball(1), root, w), w);
    }
    if (log2_upper(y, -w - 8) > -1) {
        return ball::unbounded();
    }
    return scaled(atan_series(y, w), j);
}

// atan2(y, x): the angle of (x, y), in (−π, π]; atan2(0, 0) throws lever::outside_domain; a ball that
// meets the cut (y may be 0 while x < 0) or the origin is unbounded.
inline ball atan2(ball const& y, ball const& x, std::int64_t p) {
    int const sx = sign_of(x);
    int const sy = sign_of(y);
    std::int64_t const w = p + 16;
    if (sx == 0 && sy == 0) {
        throw lever::outside_domain("lever::real: atan2(0, 0) is not defined");
    }
    if (sx == 1) {
        return atan(div(y, x, w), p);
    }
    if (sx == -1) {
        if (sy == 2) {
            return ball::unbounded(); // the cut (y = 0, x < 0)
        }
        ball const a = atan(div(y, x, w), w);
        ball const half_turn = pi_at(w);
        return sy == -1 ? add(a, -half_turn, p) : add(a, half_turn, p);
    }
    if (sy == 1) {
        return add(scaled(pi_at(w), -1), -atan(div(x, y, w), w), p);
    }
    if (sy == -1) {
        return add(-scaled(pi_at(w), -1), -atan(div(x, y, w), w), p);
    }
    return ball::unbounded();
}

// x^y = exp(y log x) for a real exponent: x ≥ 0, and x > 0 unless y > 0 (charter §5.5). x certainly
// negative, or x = 0 with y ≤ 0, throws lever::outside_domain; undecided signs give an unbounded ball.
inline ball pow(ball const& x, ball const& y, std::int64_t p) {
    int const sx = sign_of(x);
    if (sx == -1) {
        throw lever::outside_domain("lever::real: pow(x, y) with a real exponent needs x >= 0");
    }
    if (sx == 0) {
        int const sy = sign_of(y);
        if (sy == 1) {
            return ball::exact({});
        }
        if (sy == 2) {
            return ball::unbounded();
        }
        throw lever::outside_domain("lever::real: pow(0, y) needs y > 0");
    }
    if (sx == 2 || y.radius.infinite) {
        return ball::unbounded();
    }
    std::int64_t const size = upper_abs(y).log2_ceiling();
    std::int64_t const w = p + 32 + (size > 0 ? size : 0); // the error of log x grows by |y|
    return exp(mul(y, log(x, w), w), p);
}

// --- Constants derived from the kernels --------------------------------------------------------------

inline ball log2e_kernel(std::int64_t p) { return div(integer_ball(1), ln2_at(p + 16), p + 16); }
inline ball ln10_kernel(std::int64_t p) { return log(integer_ball(10), p + 16); }
inline ball log10e_kernel(std::int64_t p) { return div(integer_ball(1), log(integer_ball(10), p + 16), p + 16); }
inline ball inv_pi_kernel(std::int64_t p) { return div(integer_ball(1), pi_at(p + 16), p + 16); }
inline ball inv_sqrtpi_kernel(std::int64_t p) {
    return div(integer_ball(1), sqrt(pi_at(p + 16), p + 16), p + 16);
}
inline ball sqrt2_kernel(std::int64_t p) { return sqrt(integer_ball(2), p + 16); }
inline ball sqrt3_kernel(std::int64_t p) { return sqrt(integer_ball(3), p + 16); }
inline ball inv_sqrt3_kernel(std::int64_t p) { return div(integer_ball(1), sqrt(integer_ball(3), p + 16), p + 16); }
inline ball phi_kernel(std::int64_t p) {
    return scaled(add(integer_ball(1), sqrt(integer_ball(5), p + 16), p + 16), -1);
}

inline constinit constant_node const log2e_node{&log2e_kernel};
inline constinit constant_node const log10e_node{&log10e_kernel};
inline constinit constant_node const inv_pi_node{&inv_pi_kernel};
inline constinit constant_node const inv_sqrtpi_node{&inv_sqrtpi_kernel};
inline constinit constant_node const ln10_node{&ln10_kernel};
inline constinit constant_node const sqrt2_node{&sqrt2_kernel};
inline constinit constant_node const sqrt3_node{&sqrt3_kernel};
inline constinit constant_node const inv_sqrt3_node{&inv_sqrt3_kernel};
inline constinit constant_node const phi_node{&phi_kernel};

} // namespace lever::detail::reals::kernels
