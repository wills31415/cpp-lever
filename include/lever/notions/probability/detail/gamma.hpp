// The means of the gamma family of laws (gamma, χ², beta, Student): the exponent of Loader's
// generalized Poisson mass, the derivative of Stirling's error δ' (for the entropies, without the
// cancellations of their usual forms), and the approximate draw of a gamma variable by Marsaglia and
// Tsang's method. No public guarantee of their own (design/decisions.md S24); the bounds are those the
// laws publish.
#pragma once

#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/probability/detail/arithmetic.hpp>
#include <lever/notions/probability/detail/lazy.hpp>
#include <lever/notions/random/uniform.hpp>
#include <lever/notions/special_functions/detail/gamma_tables.hpp>
#include <lever/notions/special_functions/gamma.hpp>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::detail {
namespace fpa = floating_point_arithmetic;

// −δ(ν) − bd0(ν, t), ν > 0, t > 0 with its exponent apart (beyond the doubles if need be: bd0 is
// homogeneous of degree 1). log p(ν, t), p(ν, t) = t^ν e^(−t)/Γ(ν + 1) = e^(−δ(ν) − bd0(ν, t))/√(2πν).
constexpr double_double poisson_exponent(double nu, scaled t) noexcept {
    int shift = 0;
    if (t.e >= 1000) {
        shift = -100;
    } else if (t.e < -1000) {
        shift = 100;
    }
    double const nu_scaled = xd::scale(nu, shift);
    if (!is_finite(nu_scaled)) { // t tiny, ν huge: bd0 huge
        return {-infinity, 0.0};
    }
    t.e += shift;
    auto const [t_hi, t_lo] = xd::unscaled(t);
    auto [b_hi, b_lo] = xd::deviance(nu_scaled, t_hi, t_lo);
    b_hi = xd::scale(b_hi, -shift);
    b_lo = xd::scale(b_lo, -shift);
    auto const [d_hi, d_lo] = xd::stirling_error(nu);
    auto const [s, s_error] = sd::two_sum(-d_hi, -b_hi);
    if (!is_finite(s)) {
        return {-infinity, 0.0};
    }
    return sd::fast_two_sum(s, s_error - (d_lo + b_lo));
}

// δ'(y) = ψ(y) − log y + 1/(2y), 2^−990 ≤ y < 2^1023, in double-double (accurate in absolute value):
// y ≥ 16, −Σ (2k − 1) c_k y^(−2k) (Stirling's series differentiated); otherwise ψ in double-double and
// the rest exactly.
constexpr double_double stirling_error_derivative(double y) noexcept {
    if (y >= 16.0) {
        if (y > 0x1p500) { // below 2^−1000: no effect
            return {0.0, 0.0};
        }
        double const z = 1.0 / (y * y);
        constexpr int terms = static_cast<int>(sizeof(sd::stirling) / sizeof(sd::stirling[0]));
        double series = static_cast<double>(2 * terms - 1) * sd::stirling[terms - 1];
        for (int k = terms - 1; k >= 1; --k) {
            series = static_cast<double>(2 * k - 1) * sd::stirling[k - 1] + z * series;
        }
        return {-z * series, 0.0};
    }
    double_double result = sd::digamma_positive_double_double(y);
    auto const [l_hi, l_lo] = xd::log_precise(y);
    result = xd::sum(result, {-l_hi, -l_lo});
    double const h = 0.5 / y;
    auto const [p, p_error] = sd::two_product(h, y);
    return xd::sum(result, {h, ((0.5 - p) - p_error) / y});
}

// 1/v in double-double, v = v_hi + v_lo > 0.
constexpr double_double reciprocal_dd(double_double v) noexcept {
    double const q = 1.0 / v.hi;
    auto const [m, m_error] = sd::two_product(q, v.hi);
    return {q, (((1.0 - m) - m_error) - fpa::detail::unfused_mul(q, v.lo)) / v.hi};
}

// v/2 and −v in double-double (exact).
constexpr double_double half(double_double v) noexcept {
    return {fpa::detail::unfused_mul(v.hi, 0.5), fpa::detail::unfused_mul(v.lo, 0.5)};
}

// The entropy of the beta law of shapes a and b, in double-double: log B(a, b) − (a − 1) ψ(a) − (b − 1)
// ψ(b) + (n − 2) ψ(n), n = a + b, written with Stirling's error δ, ψ(y) = log y − 1/(2y) + δ'(y):
//     ½ log(ab/n³) + ½ log 2π + ½ (1 − 1/a − 1/b + 2/n) + δ(a) + δ(b) − δ(n)
//     − (a − 1) δ'(a) − (b − 1) δ'(b) + (n − 2) δ'(n),
// without the cancellations of the usual form.
constexpr double_double beta_entropy(double a, double b) noexcept {
    auto const [n_hi, n_lo] = sd::two_sum(a, b);
    double_double const n{n_hi, n_lo};
    auto const ln = xd::log(xd::normalized(n_hi, n_lo));
    double_double h = half(xd::log_precise(a));
    h = xd::sum(h, half(xd::log_precise(b)));
    h = xd::sum(h, xd::mul(ln, {-1.5, 0.0})); // −(3/2) log n
    h = xd::sum(h, {sd::half_log_two_pi_hi, sd::half_log_two_pi_lo});
    double_double c{1.0, 0.0}; // 1 − 1/a − 1/b + 2/n
    c = xd::sum(c, xd::negated(reciprocal_dd({a, 0.0})));
    c = xd::sum(c, xd::negated(reciprocal_dd({b, 0.0})));
    double_double const inverse_n = reciprocal_dd(n);
    c = xd::sum(c, {fpa::detail::unfused_mul(inverse_n.hi, 2.0), fpa::detail::unfused_mul(inverse_n.lo, 2.0)});
    h = xd::sum(h, half(c));
    h = xd::sum(h, xd::stirling_error(a));
    h = xd::sum(h, xd::stirling_error(b));
    h = xd::sum(h, xd::negated(xd::stirling_error(n_hi, n_lo)));
    auto const [am_hi, am_lo] = sd::two_sum(a, -1.0);
    auto const [bm_hi, bm_lo] = sd::two_sum(b, -1.0);
    h = xd::sum(h, xd::negated(xd::mul({am_hi, am_lo}, stirling_error_derivative(a))));
    h = xd::sum(h, xd::negated(xd::mul({bm_hi, bm_lo}, stirling_error_derivative(b))));
    return xd::sum(h, xd::mul(xd::sum(n, {-2.0, 0.0}), stirling_error_derivative(n_hi)));
}

// ---- Draws ---------------------------------------------------------------------------------------

// A standard normal value: the correct rounding of an exact draw (<lever/notions/probability/detail/lazy.hpp>).
template <class G>
constexpr double standard_normal(G& g) {
    lazy_real v = exact_half_normal(g);
    bool const negative = (random::random_bits(g) >> 63) != 0;
    return round_lazy(0.0, 1.0, 1.0, negative, v, g);
}

// A uniform double of (0, 1): U rounded down, drawn again while it is 0 (probability 2^−64 per word).
template <class G>
constexpr double uniform_positive(G& g) {
    for (;;) {
        double const u = random::uniform_real<double>(g);
        if (u != 0) {
            return u;
        }
    }
}

// The draw of Γ(a, 1), approximate (Marsaglia and Tsang, "A simple method for generating gamma
// variables", 2000): for a ≥ 1, d = a − 1/3, c = 1/√(9d), V = (1 + cZ)³ for a normal Z, accepted with
// U < 1 − 0.0331 Z⁴ (the squeeze) or log U < Z²/2 + d (1 − V + log V); dV is then the value. For
// a < 1, Γ(a + 1) U^(1/a). The decisions are taken on rounded values: R1, not R3.
class gamma_variate {
public:
    constexpr gamma_variate() = default;

    constexpr explicit gamma_variate(double shape) noexcept : shape_(shape) {
        double const a = shape >= 1 ? shape : shape + 1;
        d_ = a - 1.0 / 3;
        c_ = 1 / sd::sqrt_of(fpa::detail::unfused_mul(9.0, d_));
    }

    // A value of Γ(a, 1).
    template <class G>
    constexpr double draw(G& g) const {
        double const y = marsaglia_tsang(g);
        if (shape_ >= 1) {
            return y;
        }
        return fpa::detail::unfused_mul(y, sd::exp_of(sd::log_of(uniform_positive(g)) / shape_));
    }

    // log of a value of Γ(a, 1): for a < 1, log Γ(a + 1) + (log U)/a, without the underflow of U^(1/a).
    template <class G>
    constexpr double draw_log(G& g) const {
        double const l = sd::log_of(marsaglia_tsang(g));
        if (shape_ >= 1) {
            return l;
        }
        return l + sd::log_of(uniform_positive(g)) / shape_;
    }

private:
    template <class G>
    constexpr double marsaglia_tsang(G& g) const {
        namespace fp = fpa::detail;
        for (;;) {
            double z = 0;
            double v = 0;
            do {
                z = standard_normal(g);
                v = 1.0 + fp::unfused_mul(c_, z);
            } while (v <= 0);
            v = fp::unfused_mul(fp::unfused_mul(v, v), v);
            double const u = random::uniform_real<double>(g);
            double const z2 = fp::unfused_mul(z, z);
            if (u < 1.0 - fp::unfused_mul(0.0331, fp::unfused_mul(z2, z2))) {
                return fp::unfused_mul(d_, v);
            }
            if (u == 0 || sd::log_of(u) <fp::unfused_mul(0.5, z2) + fp::unfused_mul(d_, (1.0 - v) + sd::log_of(v))) {
                return fp::unfused_mul(d_, v);
            }
        }
    }

    double shape_ = 1;
    double d_ = 0;
    double c_ = 0;
};

} // namespace lever::probability::detail

LEVER_FPA_PROTECTED_END
