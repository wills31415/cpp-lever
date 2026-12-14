// Fisher's F law (Snedecor's) of d₁ > 0 and d₂ > 0 degrees of freedom: the law of (U₁/d₁)/(U₂/d₂), U₁
// and U₂ of the χ² laws of d₁ and d₂ degrees of freedom, independent; density
// (d₁/d₂)^a x^(a−1) (1 + d₁x/d₂)^(−(a+b)) / B(a, b) on [0, +∞), a = d₁/2, b = d₂/2.
//
//   namespace laws = lever::probability::laws;
//   laws::fisher_f const f({.d1 = 5, .d2 = 10});
//   f.cdf(3.3, lever::approximate); f.quantile(0.95, lever::approximate); f.mean();
//
// Over double only. Through the beta law of shapes a and b: u = d₁x/(d₁x + d₂) and 1 − u = d₂/(d₁x +
// d₂) in double-double. Guarantees (charter §2.1; forward bounds measured against mpmath on the
// reference vectors, for d₁ and d₂ from 2^−20 to 2^30, the quantiles up to 2^13):
//   mean d₂/(d₂ − 2) (d₂ > 2), variance          correctly rounded (exactly, then rounded once); the
//   2d₂²(d₁ + d₂ − 2)/(d₁(d₂ − 2)²(d₂ − 4))       mean +∞ for d₂ ≤ 2 (a positive variable); the variance
//   (d₂ > 4), mode (d₁ − 2)/d₁ · d₂/(d₂ + 2)     +∞ for 2 < d₂ ≤ 4, NaN for d₂ ≤ 2; the excess kurtosis
//   (0 for d₁ ≤ 2), excess_kurtosis 12 (d₁(5d₂  +∞ for 4 < d₂ ≤ 8, NaN for d₂ ≤ 4
//   − 22)(d₁ + d₂ − 2) + (d₂ − 4)(d₂ − 2)²) /
//   (d₁(d₂ − 6)(d₂ − 8)(d₁ + d₂ − 2)) (d₂ > 8)
//   skewness (2d₁ + d₂ − 2) √(8(d₂ − 4)) /       |y − v| < 0.51 ulp(v); +∞ for 4 < d₂ ≤ 6, NaN for
//   ((d₂ − 6) √(d₁(d₁ + d₂ − 2))) (d₂ > 6)       d₂ ≤ 4
//   pdf                                          |y − v| < 0.51 ulp(v): the prefix u^a (1 − u)^b /
//                                                B(a, b) over x in logarithm (Loader's decomposition when
//                                                a, b > 2), (1 + 2x/d₂)^(−(b+1)) for d₁ = 2, one rounding
//   cdf I_u(a, b), ccdf 1 − I_u(a, b)            |y − v| < 0.51 ulp(v): the incomplete beta function at
//                                                the smaller of u and 1 − u, corrected to the first order
//   quantile, cquantile                          |y − v| < 0.51 ulp(v): u and 1 − u by the inverse of the
//                                                incomplete beta function, x = d₂u/(d₁(1 − u)) rounded
//                                                once; for a tiny u (or 1 − u), log u from I_u(a, b) ≈
//                                                u^a/(a B(a, b))
//   log_pdf, entropy                             |y − v| < 1 ulp(v), or within 2^−70 where it vanishes
//                                                (the entropy: the beta law's + log(b/a) + 2(ψ(a + b) −
//                                                ψ(b)), with Stirling's error, without cancellation)
// Draws: approximate (R1): (G₁/a)/(G₂/b), G₁ and G₂ of the gamma laws of shapes a and b (Marsaglia and
// Tsang's method), in logarithms when a < 1 or b < 1.
// Cost (Apple Clang 21, -O2): a draw 0.5 µs; cdf 7 µs, quantile 44 µs (d₁ = 5, d₂ = 10).
//
// Contracts: d₁, d₂ ≥ 2^−1021 finite (so that their halves are exact); quantile(p), cquantile(q) for
// p, q in [0, 1] (narrow, LEVER_PRE, never noexcept). A NaN argument gives a NaN. Costs: pdf O(1);
// cdf, ccdf those of the incomplete beta function; quantiles those of its inverse.
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/probability/detail/arithmetic.hpp>
#include <lever/notions/probability/detail/beta.hpp>
#include <lever/notions/probability/detail/exact.hpp>
#include <lever/notions/probability/detail/gamma.hpp>
#include <lever/notions/probability/law.hpp>
#include <lever/notions/sets/infinity.hpp>
#include <lever/notions/sets/interval.hpp>
#include <lever/notions/special_functions/beta.hpp>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::laws {

template <law_real P = double>
class fisher_f;

template <floating_real P>
class fisher_f<P> {
public:
    using real_type = P;
    using value_type = P;

    struct parameters {
        double d1 = 1;
        double d2 = 1;
    };

    // Every member built in the initializer list, the checks first (as the beta law's, S24).
    constexpr explicit fisher_f(parameters q)
        : d1_(checked(q).d1), d2_(q.d2), first_(half_of(q.d1)), second_(half_of(q.d2)) {}

    constexpr double d1() const noexcept { return d1_; }
    constexpr double d2() const noexcept { return d2_; }
    constexpr sets::interval<double> support() const { return sets::interval<double>(0.0, sets::infinity); }

    // d₂/(d₂ − 2), d₂ > 2; +∞ otherwise.
    constexpr double mean() const {
        using probability::detail::exact_value;
        if (d2_ <= 2) {
            return probability::detail::infinity;
        }
        return (exact_d2() / (exact_d2() - exact_value::of(2))).rounded();
    }
    constexpr double variance() const {
        using probability::detail::exact_value;
        if (d2_ <= 2) {
            return probability::detail::quiet_nan;
        }
        if (d2_ <= 4) {
            return probability::detail::infinity;
        }
        exact_value const m = exact_d2() - exact_value::of(2);
        return (exact_value::of(2) * exact_d2() * exact_d2() * (exact_d1() + m) / (exact_d1() * m * m * (exact_d2() - exact_value::of(4))))
            .rounded();
    }
    constexpr double mode() const {
        using probability::detail::exact_value;
        if (d1_ <= 2) {
            return 0;
        }
        return ((exact_d1() - exact_value::of(2)) * exact_d2() / (exact_d1() * (exact_d2() + exact_value::of(2)))).rounded();
    }
    constexpr double skewness(approximate_t) const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        if (d2_ <= 4) {
            return probability::detail::quiet_nan;
        }
        if (d2_ <= 6) {
            return probability::detail::infinity;
        }
        auto const [t_hi, t_lo] = xd::sum(xd::sum({floating_point_arithmetic::detail::unfused_mul(2.0, d1_), 0.0}, {d2_, 0.0}), {-2.0, 0.0}); // 2d₁ + d₂ − 2
        auto const [f_hi, f_lo] = sd::two_sum(d2_, -4.0);
        auto const [s_hi, s_lo] = sd::two_sum(d2_, -6.0);
        auto const [n_hi, n_lo] = xd::sum(sd::two_sum(d1_, d2_), {-2.0, 0.0}); // d₁ + d₂ − 2
        xd::scaled const eight_f = xd::normalized(f_hi, f_lo) * xd::normalized(8.0, 0.0);
        xd::scaled const numerator = xd::normalized(t_hi, t_lo) * xd::sqrt(eight_f);
        xd::scaled const denominator = xd::normalized(s_hi, s_lo) * xd::sqrt(xd::normalized(d1_, 0.0) * xd::normalized(n_hi, n_lo));
        return xd::rounded(numerator / denominator);
    }
    constexpr double excess_kurtosis() const {
        using probability::detail::exact_value;
        if (d2_ <= 4) {
            return probability::detail::quiet_nan;
        }
        if (d2_ <= 8) {
            return probability::detail::infinity;
        }
        exact_value const n = exact_d1() + exact_d2() - exact_value::of(2);
        exact_value const m = exact_d2() - exact_value::of(2);
        exact_value const numerator =
            exact_d1() * (exact_value::of(5) * exact_d2() - exact_value::of(22)) * n + (exact_d2() - exact_value::of(4)) * m * m;
        exact_value const denominator = exact_d1() * (exact_d2() - exact_value::of(6)) * (exact_d2() - exact_value::of(8)) * n;
        return (exact_value::of(12) * numerator / denominator).rounded();
    }
    // The beta law's entropy + log(b/a) + 2 (ψ(a + b) − ψ(b)), ψ(n) − ψ(b) = log1p(a/b) − 1/(2n) +
    // 1/(2b) + δ'(n) − δ'(b).
    constexpr double entropy(approximate_t) const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        double const a = half_of(d1_);
        double const b = half_of(d2_);
        auto h = probability::detail::beta_entropy(a, b);
        h = xd::sum(h, xd::log_precise(b));
        h = xd::sum(h, xd::negated(xd::log_precise(a)));
        auto const [n_hi, n_lo] = sd::two_sum(a, b);
        probability::detail::double_double const r = xd::divide({a, 0.0}, {b, 0.0});
        probability::detail::double_double d = xd::log1p_positive(r.hi, r.lo);
        d = xd::sum(d, xd::negated(xd::divide({0.5, 0.0}, {n_hi, n_lo})));
        d = xd::sum(d, xd::divide({0.5, 0.0}, {b, 0.0}));
        d = xd::sum(d, probability::detail::stirling_error_derivative(n_hi));
        d = xd::sum(d, xd::negated(probability::detail::stirling_error_derivative(b)));
        h = xd::sum(h, {floating_point_arithmetic::detail::unfused_mul(d.hi, 2.0), floating_point_arithmetic::detail::unfused_mul(d.lo, 2.0)});
        return h.hi + h.lo;
    }

    constexpr double pdf(double x, approximate_t) const noexcept {
        namespace xd = probability::detail::xd;
        if (probability::detail::is_nan(x)) {
            return x;
        }
        if (!(x > 0) || x == probability::detail::infinity) {
            return at_zero(x, false);
        }
        auto const [l_hi, l_lo] = log_density(x);
        if (l_hi < -1500) {
            return 0;
        }
        if (l_hi > 1400) {
            return probability::detail::infinity;
        }
        return xd::rounded(xd::exp_scaled(l_hi, l_lo));
    }
    constexpr double log_pdf(double x, approximate_t) const noexcept {
        if (probability::detail::is_nan(x)) {
            return x;
        }
        if (!(x > 0) || x == probability::detail::infinity) {
            return at_zero(x, true);
        }
        auto const [l_hi, l_lo] = log_density(x);
        return l_hi + l_lo;
    }

    constexpr double cdf(double x, approximate_t) const noexcept { return distribution(x, false); }
    constexpr double ccdf(double x, approximate_t) const noexcept { return distribution(x, true); }

    // x = d₂u/(d₁(1 − u)), I_u(a, b) = p.
    constexpr double quantile(double p, approximate_t) const {
        LEVER_PRE(p >= 0 && p <= 1);
        if (p == 0) {
            return 0;
        }
        if (p == 1) {
            return probability::detail::infinity;
        }
        return inverse(p, false);
    }
    // The x with P(X > x) = q, without forming 1 − q.
    constexpr double cquantile(double q, approximate_t) const {
        LEVER_PRE(q >= 0 && q <= 1);
        if (q >= 0.5) {
            return quantile(1.0 - q, approximate); // 1 − q exact
        }
        if (q == 0) {
            return probability::detail::infinity;
        }
        return inverse(q, true);
    }

    friend constexpr bool operator==(fisher_f const& u, fisher_f const& v) noexcept { return u.d1_ == v.d1_ && u.d2_ == v.d2_; }


    // Without lever::approximate the reference is asked for (design/decisions.md S27): refused, by a
    // deleted overload whose parameter names the rule.
    template <class... T, class skewness_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void skewness(T...) const = delete;
    template <class... T, class pdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void pdf(T...) const = delete;
    template <class... T, class cdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void cdf(T...) const = delete;
    template <class... T, class ccdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void ccdf(T...) const = delete;
    template <class... T, class quantile_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void quantile(T...) const = delete;
    template <class... T, class cquantile_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void cquantile(T...) const = delete;
    template <class... T, class log_pdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void log_pdf(T...) const = delete;
    template <class... T, class entropy_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void entropy(T...) const = delete;
    // Asked with lever::approximate, a function that has its reference answers with it: the
    // guarantee only grows (S27).
    constexpr double mean(approximate_t) const { return mean(); }
    constexpr double variance(approximate_t) const { return variance(); }
    constexpr double mode(approximate_t) const { return mode(); }
    constexpr double excess_kurtosis(approximate_t) const { return excess_kurtosis(); }

private:
    friend struct probability::detail::law_access;

    static constexpr double half_of(double d) noexcept { return floating_point_arithmetic::detail::unfused_mul(d, 0.5); }
    constexpr probability::detail::exact_value exact_d1() const { return probability::detail::exact_value::of(d1_); }
    constexpr probability::detail::exact_value exact_d2() const { return probability::detail::exact_value::of(d2_); }

    // (G₁/a)/(G₂/b); in logarithms when a shape is below 1.
    template <class G>
    constexpr double sample(G& g, approximate_t) const {
        double const a = half_of(d1_);
        double const b = half_of(d2_);
        if (a >= 1 && b >= 1) {
            double const first = first_.draw(g);
            double const second = second_.draw(g);
            return (first / a) / (second / b);
        }
        double const first = first_.draw_log(g);
        double const second = second_.draw_log(g);
        return special_functions::detail::exp_of((first - second) + (special_functions::detail::log_of(b) - special_functions::detail::log_of(a)));
    }

    // The x with I_u(a, b) = t (1 − I_u(a, b) = t when complement), t in (0, 1).
    constexpr double inverse(double t, bool complement) const noexcept {
        namespace xd = probability::detail::xd;
        double const a = half_of(d1_);
        double const b = half_of(d2_);
        auto const [u, w] = probability::detail::beta_inverse_xy(a, b, t, complement);
        // u (or 1 − u) below 2^−960 has lost bits: I_u(a, b) = u^a/(a B(a, b)) (1 + O(b u)), whence
        // log u = (log p + log(a B(a, b)))/a, and x = (d₂/d₁) u/(1 − u) rounded once.
        bool const tiny_u = u.hi < 0x1p-960 && floating_point_arithmetic::detail::unfused_mul(u.hi, b) < 0x1p-900;
        bool const tiny_w = !tiny_u && w.hi < 0x1p-960 && floating_point_arithmetic::detail::unfused_mul(w.hi, a) < 0x1p-900;
        if (tiny_u || tiny_w) {
            double const s = tiny_u ? a : b;
            probability::detail::double_double const tail = tiny_u == complement ? xd::log1p_negative(-t) : xd::log_precise(t);
            // log of the tail of u (or of 1 − u) + log(s B(a, b)), accurate relatively to s
            auto l = xd::sum(tail, probability::detail::log_shape_beta(s, tiny_u ? b : a));
            l = xd::divide(l, {s, 0.0}); // log u (or log(1 − u))
            if (!tiny_u) {
                l = xd::negated(l);
            }
            l = xd::sum(l, xd::log_precise(d2_));
            l = xd::sum(l, xd::negated(xd::log_precise(d1_)));
            if (l.hi < -1500) {
                return 0;
            }
            if (l.hi > 1400) {
                return probability::detail::infinity;
            }
            return xd::rounded(xd::exp_scaled(l.hi, l.lo));
        }
        if (u.hi == 0) {
            return 0;
        }
        if (w.hi == 0) {
            return probability::detail::infinity;
        }
        return xd::rounded(xd::normalized(d2_, 0.0) * xd::normalized(u.hi, u.lo) / (xd::normalized(d1_, 0.0) * xd::normalized(w.hi, w.lo)));
    }

    // u = d₁x/(d₁x + d₂), 1 − u = d₂/(d₁x + d₂), in double-double.
    struct arguments_of {
        probability::detail::double_double u, w;
    };
    constexpr arguments_of arguments(double x) const noexcept {
        namespace xd = probability::detail::xd;
        xd::scaled const p = xd::normalized(d1_, 0.0) * xd::normalized(x, 0.0); // d₁x
        xd::scaled const q = xd::normalized(d2_, 0.0);
        if (p.e > q.e + 1100) {
            return {{1.0, 0.0}, xd::unscaled(q / p)};
        }
        if (q.e > p.e + 1100) {
            return {xd::unscaled(p / q), {1.0, 0.0}};
        }
        auto const [p_hi, p_lo] = xd::unscaled(p);
        auto const [s_hi, s_lo] = xd::sum({p_hi, p_lo}, {d2_, 0.0});
        xd::scaled const s = xd::normalized(s_hi, s_lo);
        return {xd::unscaled(p / s), xd::unscaled(q / s)};
    }

    // log f(x) = log(u^a (1 − u)^b / B(a, b)) − log x.
    constexpr probability::detail::double_double log_density(double x) const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        double const a = half_of(d1_);
        double const b = half_of(d2_);
        if (a == 1) { // d₁ = 2: f = (1 + r)^(−(b+1)), r = 2x/d₂ (log f near 0 near 0: without cancellation)
            xd::scaled const r = xd::normalized(d1_, 0.0) * xd::normalized(x, 0.0) / d2_;
            auto const [b1_hi, b1_lo] = sd::two_sum(b, 1.0);
            probability::detail::double_double l{};
            if (r.e < -1000) { // log1p(r) = r
                l = {xd::rounded(xd::normalized(b1_hi, b1_lo) * r), 0.0};
            } else if (r.e > 1000) {
                l = xd::mul({b1_hi, b1_lo}, xd::log(r));
            } else {
                auto const [r_hi, r_lo] = xd::unscaled(r);
                l = xd::mul({b1_hi, b1_lo}, xd::log1p_positive(r_hi, r_lo));
            }
            return xd::negated(l);
        }
        auto const [u, w] = arguments(x);
        if (u.hi == 0 || w.hi == 0) {
            return {-probability::detail::infinity, 0.0};
        }
        return xd::sum(probability::detail::beta_log_prefix(a, b, u, w), xd::negated(xd::log_precise(x)));
    }

    // The density (or its logarithm) at x ≤ 0 or x = +∞.
    constexpr double at_zero(double x, bool logarithm) const noexcept {
        if (x == 0 && d1_ < 2) {
            return probability::detail::infinity;
        }
        if (x == 0 && d1_ == 2) { // f(0) = 1
            return logarithm ? 0.0 : 1.0;
        }
        return logarithm ? -probability::detail::infinity : 0.0;
    }

    constexpr double distribution(double x, bool upper) const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        if (probability::detail::is_nan(x)) {
            return x;
        }
        if (!(x > 0)) {
            return upper ? 1.0 : 0.0;
        }
        if (x == probability::detail::infinity) {
            return upper ? 0.0 : 1.0;
        }
        auto const [u, w] = arguments(x);
        if (u.hi == 0) {
            return upper ? 1.0 : 0.0;
        }
        if (w.hi == 0) {
            return upper ? 0.0 : 1.0;
        }
        auto const [value, complement] = probability::detail::incomplete_beta_dd(half_of(d1_), half_of(d2_), u, w);
        return complement == upper ? xd::rounded(value) : sd::one_minus(value);
    }

    static constexpr parameters const& checked(parameters const& q) {
        floating_point_arithmetic::detail::require_subnormals(); // first: a precondition on a subnormal parameter would read it as 0
        LEVER_PRE(q.d1 >= 0x1p-1021 && probability::detail::is_finite(q.d1) && q.d2 >= 0x1p-1021 && probability::detail::is_finite(q.d2));
        return q;
    }

    double d1_;
    double d2_;
    probability::detail::gamma_variate first_;
    probability::detail::gamma_variate second_;
};

// The law over double by default: laws::fisher_f({…}).
fisher_f(fisher_f<>::parameters) -> fisher_f<>;

} // namespace lever::probability::laws

LEVER_FPA_PROTECTED_END
