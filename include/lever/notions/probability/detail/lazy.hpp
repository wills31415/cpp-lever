// Lazy real numbers and the exact draws of the exponential and normal laws (design/decisions.md
// S23; the machinery that decision S16 left to the domain of the laws).
//
// A lazy uniform real U of [0, 1) exists only through the 64-bit words of its binary expansion drawn so
// far: U ∈ [A, A + 1) · 2^(−64 n). New words are drawn only when a comparison or a rounding needs them;
// two independent uniform reals are equal with probability 0, so every comparison is decided after
// finitely many words (almost always one).
//
// Exact exponential (von Neumann, "Various techniques used in connection with random digits", 1951):
// x uniform is accepted when, in the sequence x > U₁ > U₂ > …, the first rise comes at an odd rank,
// which happens with probability e^(−x) exactly; each rejection adds 1 to the integer part, which thus
// follows the geometric law of ratio e^(−1). Result: k + x.
//
// Exact half-normal, by rejection: an exponential E₁ is accepted when another exponential E₂ exceeds
// (E₁ − 1)²/2, with probability e^(−(E₁−1)²/2): the ratio of the half-normal and exponential densities.
// The comparison is decided by exact interval arithmetic (natural numbers of the substrate) on the
// words drawn, refined until it is decided.
//
// Rounding: μ + σ V / Q to nearest (even), V a lazy real, refining V until both ends of its interval
// give the same double: the correct rounding of a value drawn exactly from the law. A fast path in
// double-double decides almost always; the exact path, on natural numbers, settles the close cases;
// both give the same bits and read the same words.
//
// Everything is written on integers, bit patterns and operations whose rounding is fixed (unfused
// products, a protected region): the same values and the same words read on every platform, compiler
// and option set (charter R3).
#pragma once

#include <lever/notions/big_integers/natural.hpp>
#include <lever/notions/big_integers/word.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>
#include <lever/notions/probability/detail/arithmetic.hpp>
#include <lever/notions/random/uniform.hpp>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::detail {
namespace bigint = big_integers;
namespace fpa = floating_point_arithmetic;

using bigint::natural;

// A lazy uniform real: the first word inline (most draws need no other), the whole numerator A as a
// natural number once there are more.
class lazy_uniform_real {
public:
    template <class G>
    constexpr void refine(G& g) {
        std::uint64_t const w = random::random_bits(g);
        if (count_ == 0) {
            first_ = w;
        } else {
            if (count_ == 1) {
                all_ = natural(first_);
            }
            all_ = (all_ << 64) + natural(w);
        }
        ++count_;
    }
    constexpr int size() const noexcept { return count_; }
    constexpr std::size_t bits() const noexcept { return 64 * static_cast<std::size_t>(count_); }
    constexpr std::uint64_t first_word() const noexcept { return first_; }
    // The word of rank i (0 the first).
    constexpr std::uint64_t word(int i) const {
        if (count_ == 1) {
            return first_;
        }
        natural const shifted = all_ >> static_cast<std::size_t>(64 * (count_ - 1 - i));
        return shifted.is_zero() ? 0 : shifted.words()[0];
    }
    // A, the words as one natural number.
    constexpr natural numerator() const {
        if (count_ <= 1) {
            return natural(first_);
        }
        return all_;
    }

private:
    std::uint64_t first_ = 0;
    natural all_{};
    int count_ = 0;
};

// a < b, drawing the words needed (equality: probability 0).
template <class G>
constexpr bool less(lazy_uniform_real& a, lazy_uniform_real& b, G& g) {
    for (int i = 0;; ++i) {
        if (i == a.size()) {
            a.refine(g);
        }
        if (i == b.size()) {
            b.refine(g);
        }
        std::uint64_t const x = a.word(i);
        std::uint64_t const y = b.word(i);
        if (x != y) {
            return x < y;
        }
    }
}

// k + u, k an integer, u a lazy uniform real.
struct lazy_real {
    std::uint64_t integer = 0;
    lazy_uniform_real fraction;
};

template <class G>
constexpr lazy_real exact_exponential(G& g) {
    for (std::uint64_t k = 0;; ++k) {
        lazy_uniform_real x;
        lazy_uniform_real previous;
        if (!less(previous, x, g)) { // U₁ > x: the first rise at rank 1
            return {k, static_cast<lazy_uniform_real&&>(x)};
        }
        int n = 2;
        for (;; ++n) {
            lazy_uniform_real next;
            if (!less(next, previous, g)) { // a rise at rank n
                break;
            }
            previous = static_cast<lazy_uniform_real&&>(next);
        }
        if (n % 2 == 1) {
            return {k, static_cast<lazy_uniform_real&&>(x)};
        }
    }
}

// E₂ > (E₁ − 1)²/2? Exact bounds on each side from the words drawn; the less precise one is refined
// until they separate.
template <class G>
constexpr bool exceeds_shifted_half_square(lazy_real& e2, lazy_real& e1, G& g) {
    namespace fp = fpa::detail;
    if (e1.fraction.size() == 0) {
        e1.fraction.refine(g);
    }
    if (e2.fraction.size() == 0) {
        e2.fraction.refine(g);
    }
    // Shortcut: with one word each, bounds in double within 2^−50 relatively at most; a separation
    // beyond 2^−40 (relatively, plus 2^−60 absolutely) decides surely. Otherwise, the exact path.
    if (e1.fraction.size() == 1 && e2.fraction.size() == 1 && e1.integer < (1u << 20) && e2.integer < (1u << 20)) {
        // Unfused products: the decision, hence the number of words drawn, depends on them.
        double const u1 = fp::unfused_mul(static_cast<double>(e1.fraction.first_word() >> 11), 0x1p-53);
        double const u2 = fp::unfused_mul(static_cast<double>(e2.fraction.first_word() >> 11), 0x1p-53);
        double const t_low = static_cast<double>(e1.integer) - 1.0 + u1; // u₁ from below, within 2^−53
        double const t_high = t_low + 0x1p-52;
        double const square_low = e1.integer >= 1 ? fp::unfused_mul(t_low, t_low) : fp::unfused_mul(t_high, t_high);
        double const square_high = e1.integer >= 1 ? fp::unfused_mul(t_high, t_high) : fp::unfused_mul(t_low, t_low);
        double const g_low = fp::unfused_mul(0.5, square_low);
        double const g_high = fp::unfused_mul(0.5, square_high);
        double const e_low = static_cast<double>(e2.integer) + u2;
        double const e_high = e_low + 0x1p-52;
        double const margin = 0x1p-40;
        if (e_low > fp::unfused_mul(g_high, 1 + margin) + 0x1p-60) {
            return true;
        }
        if (fp::unfused_mul(e_high, 1 + margin) + 0x1p-60 < g_low) {
            return false;
        }
    }
    for (;;) {
        std::size_t const b1 = e1.fraction.bits();
        std::size_t const b2 = e2.fraction.bits();
        natural const a1 = e1.fraction.numerator();
        natural const a2 = e2.fraction.numerator();
        // t = E₁ − 1 in [t_low, t_high] · 2^−b1; (t²/2) in units of 2^−(2 b1 + 1).
        natural square_low;
        natural square_high;
        if (e1.integer >= 1) {
            natural const t_low = (natural(e1.integer - 1) << b1) + a1;
            natural const t_high = t_low + natural(1);
            square_low = t_low * t_low;
            square_high = t_high * t_high;
        } else { // t = u₁ − 1 in [−1, 0]: |t| decreases
            natural const one = natural(1) << b1;
            natural const abs_high = one - a1; // |t| ≤ (2^b1 − A₁) · 2^−b1
            natural const abs_low = abs_high - natural(1);
            square_low = abs_low * abs_low;
            square_high = abs_high * abs_high;
        }
        natural const e2_low = (natural(e2.integer) << b2) + a2;
        natural const e2_high = e2_low + natural(1);
        // E₂ > t²/2  ⇔  e2 · 2^(2 b1 + 1) > square · 2^b2
        if ((e2_low << (2 * b1 + 1)) > (square_high << b2)) {
            return true;
        }
        if ((e2_high << (2 * b1 + 1)) < (square_low << b2)) {
            return false;
        }
        if (b1 <= b2) {
            e1.fraction.refine(g);
        } else {
            e2.fraction.refine(g);
        }
    }
}

// |Z| drawn exactly, Z a standard normal variable.
template <class G>
constexpr lazy_real exact_half_normal(G& g) {
    for (;;) {
        lazy_real e1 = exact_exponential(g);
        lazy_real e2 = exact_exponential(g);
        if (exceeds_shifted_half_square(e2, e1, g)) {
            return e1;
        }
    }
}

// ---- Rounding to nearest (even) of a dyadic or rational value, in double ------------------------

struct decomposed {
    bool negative;
    std::uint64_t mantissa; // x = ± mantissa · 2^exponent, the mantissa odd (or 0)
    int exponent;
};

// The trailing zeros removed: a power of two has mantissa 1, so that no division by it is needed.
constexpr decomposed decompose(double x) noexcept {
    std::uint64_t const b = std::bit_cast<std::uint64_t>(x);
    auto const biased = static_cast<int>((b >> 52) & 0x7ff);
    std::uint64_t m = b & 0x000fffffffffffffull;
    int e = -1074;
    if (biased != 0) {
        m |= 0x0010000000000000ull;
        e = biased - 1075;
    }
    if (m != 0) {
        int const zeros = std::countr_zero(m);
        m >>= zeros;
        e += zeros;
    }
    return {(b >> 63) != 0, m, e};
}

// ± (q + sticky·ε) · 2^g to nearest (even) in double; sticky: the value exceeds q · 2^g strictly. When q
// fits without rounding, the caller guarantees sticky false (enough guard bits).
constexpr double round_to(bool negative, natural const& q, bool sticky, int g) {
    constexpr int digits = 53;
    constexpr int min_exponent = -1022;
    constexpr int max_exponent = 1024;
    constexpr int denorm_exponent = min_exponent - digits + 1; // −1074
    if (q.is_zero()) {
        return negative ? -0.0 : 0.0;
    }
    auto const length = static_cast<int>(q.bit_length());
    int const top = length - 1 + g; // the exponent of the leading bit
    if (top >= max_exponent) {
        return negative ? -infinity : infinity;
    }
    int const drop = top >= min_exponent ? length - digits : denorm_exponent - g;
    std::uint64_t mantissa = 0;
    int scale = g;
    if (drop <= 0) {
        mantissa = q.words()[0];
    } else {
        if (drop > length + 1) { // below half the least subnormal
            return negative ? -0.0 : 0.0;
        }
        natural const kept = q >> static_cast<std::size_t>(drop);
        mantissa = kept.is_zero() ? 0 : kept.words()[0];
        bool const round_bit = q.bit(static_cast<std::size_t>(drop - 1));
        bool const rest = sticky || (drop >= 2 && q.trailing_zeros() < static_cast<std::size_t>(drop - 1));
        if (round_bit && (rest || (mantissa & 1) != 0)) {
            ++mantissa;
        }
        scale = g + drop;
    }
    // mantissa · 2^scale is a double (or overflows to ±∞): exact.
    double const magnitude_value = xd::scale(static_cast<double>(mantissa), scale);
    return negative ? -magnitude_value : magnitude_value;
}

// The rounding of μ + σ · s · W / (2^b · Q), s = ±1, W an integer: one end of the interval of the lazy
// real. σ > 0, Q > 0 finite.
constexpr double round_affine(double mu, double sigma, double divisor, bool v_negative, natural const& w, std::size_t b) {
    decomposed const m = decompose(mu);
    decomposed const s = decompose(sigma);
    decomposed const d = decompose(divisor);
    // y = [mμ mQ 2^(eμ + b + eQ) ± mσ W 2^eσ] / (mQ 2^(b + eQ)).
    int const e1 = m.exponent + static_cast<int>(b) + d.exponent;
    int const e2 = s.exponent;
    int const base = m.mantissa == 0 ? e2 : (e1 < e2 ? e1 : e2);
    natural const t1 = (natural(m.mantissa) * natural(d.mantissa)) << static_cast<std::size_t>(m.mantissa == 0 ? 0 : e1 - base);
    natural const t2 = (natural(s.mantissa) * w) << static_cast<std::size_t>(e2 - base);
    // n = (−1)^m.negative t1 + (−1)^v_negative t2.
    natural n;
    bool negative = false;
    if (m.negative == v_negative) {
        n = t1 + t2;
        negative = m.negative;
    } else if (t1 >= t2) {
        n = t1 - t2;
        negative = m.negative;
    } else {
        n = t2 - t1;
        negative = v_negative;
    }
    int const g = base - static_cast<int>(b) - d.exponent; // y = (n / mQ) · 2^g
    if (d.mantissa == 1) {
        return round_to(negative, n, false, g);
    }
    // The quotient by mQ with at least 56 leading bits, the remainder as sticky.
    int const length = static_cast<int>(n.bit_length());
    int const extra = 56 + 64 - length > 0 ? 56 + 64 - length : 0;
    auto const [q, r] = bigint::divide(n << static_cast<std::size_t>(extra), d.mantissa);
    return round_to(negative, q, r != 0, g - extra);
}

// The fast path of the rounding, when the lazy real has one word: the midpoint of its interval in
// double-double, its half-width and the error of the computation bounded; if the whole interval falls
// strictly within the rounding cell of one double, that is the result. Otherwise (rare), nothing: the
// exact path decides, with the same bits. The result and the number of words read are thus those of the
// exact path, whichever path is taken.
constexpr bool round_quickly(double mu, double sigma, double divisor, bool negative, lazy_real const& v, double& result) noexcept {
    namespace fp = fpa::detail;
    if (v.fraction.size() != 1 || v.integer >= (std::uint64_t{1} << 20)) {
        return false;
    }
    auto const in_range = [](double x) { return x >= 0x1p-800 && x <= 0x1p800; };
    if (!in_range(sigma) || !in_range(divisor) || (mu != 0 && !(mu >= -0x1p800 && mu <= 0x1p800))) {
        return false;
    }
    // V = k + c · 2^−65, c = 2A + 1 (the midpoint), c = c₁ 2^12 + c₀: an exact sum, then the rest.
    std::uint64_t const word = v.fraction.first_word();
    double const c1 = fp::unfused_mul(static_cast<double>(word >> 11), 0x1p-53);
    double const c0 = fp::unfused_mul(static_cast<double>(((word << 1) | 1) & 0xfff), 0x1p-65);
    auto const [v_hi, v_error] = sd::two_sum(static_cast<double>(v.integer), c1);
    double const v_lo = v_error + c0;

    // t = σ V / Q in double-double.
    auto const [p, p_error] = sd::two_product(sigma, v_hi);
    auto const [t_hi, t_lo] = sd::fast_two_sum(p, p_error + fp::unfused_mul(sigma, v_lo));
    double q_hi = t_hi;
    double q_lo = t_lo;
    if (divisor != 1.0) {
        q_hi = t_hi / divisor;
        if (!in_range(q_hi < 0 ? -q_hi : q_hi)) {
            return false;
        }
        auto const [m, m_error] = sd::two_product(q_hi, divisor);
        q_lo = (((t_hi - m) - m_error) + t_lo) / divisor;
    }
    if (negative) {
        q_hi = -q_hi;
        q_lo = -q_lo;
    }

    // y = μ + q.
    auto const [s, s_error] = sd::two_sum(mu, q_hi);
    auto const [y_hi, y_lo] = sd::fast_two_sum(s, s_error + q_lo);
    double const magnitude_bound = magnitude(mu) + magnitude(q_hi);
    double const half_width = fp::unfused_mul(fp::unfused_mul(sigma, 0x1p-65) / divisor, 1 + 0x1p-20);
    double const bound = half_width + fp::unfused_mul(magnitude_bound, 0x1p-95);

    // The rounding cell of r = y_hi: [r − below/2, r + above/2], kept away by a margin.
    double const r = y_hi;
    double const a = magnitude(r);
    if (!(a >= 0x1p-1021 && a < 0x1p1022)) {
        return false;
    }
    int const e = xd::exponent_of(a);
    double const up = xd::scale(1.0, e - 52);
    double const down = a == xd::scale(1.0, e) ? up * 0.5 : up;
    double deviation = y_lo; // y − r
    if (r < 0) {
        deviation = -deviation; // the deviation outward
    }
    double const margin = 1 - 0x1p-30;
    if (deviation + bound < fp::unfused_mul(up * 0.5, margin) && bound - deviation < fp::unfused_mul(down * 0.5, margin)) {
        result = r;
        return true;
    }
    return false;
}

// The correct rounding of μ + σ · V / Q, V = ±(k + u) lazy: refines u until both ends of its interval
// round to the same double.
template <class G>
constexpr double round_lazy(double mu, double sigma, double divisor, bool negative, lazy_real& v, G& g) {
    if (v.fraction.size() == 0) { // without any bit, the rounding is almost never decided
        v.fraction.refine(g);
    }
    double quick = 0;
    if (round_quickly(mu, sigma, divisor, negative, v, quick)) {
        return quick;
    }
    for (;;) {
        std::size_t const b = v.fraction.bits();
        natural const low = (natural(v.integer) << b) + v.fraction.numerator();
        double const a = round_affine(mu, sigma, divisor, negative, low, b);
        double const c = round_affine(mu, sigma, divisor, negative, low + natural(1), b);
        if (std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(c)) {
            return a;
        }
        v.fraction.refine(g);
    }
}

} // namespace lever::probability::detail

LEVER_FPA_PROTECTED_END
