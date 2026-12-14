// The gamma law of shape a > 0 and rate λ > 0: density λ^a x^(a−1) e^(−λx) / Γ(a) on [0, +∞). Its
// value is the sum of a independent exponential values of rate λ when a is an integer (Erlang's law),
// and the χ² law of k degrees of freedom is gamma(k/2, 1/2).
//
//   namespace laws = lever::probability::laws;
//   laws::gamma const g({.shape = 2.5, .rate = 2});
//   g.pdf(1.0, lever::approximate); g.cdf(1.0, lever::approximate); g.quantile(0.95, lever::approximate); g.mean();
//
// Over double only (its distribution function is a real number: design/decisions.md S24, what
// remains). Guarantees (charter §2.1; forward bounds measured against mpmath on the reference vectors,
// for shapes from 10^−300 to 10^6 and rates from 10^−200 to 10^100, the quantiles for shapes from 2^−30
// to 2^12, the range of the inverses of the incomplete gamma function, S18; the entropy, where it
// vanishes, within 2^−70 absolutely):
//   mean a/λ, variance a/λ², mode (a − 1)/λ    correctly rounded (exactly, then rounded once; the
//   (0 for a ≤ 1), excess_kurtosis 6/a         mode 0 for a ≤ 1)
//   skewness 2/√a                              |y − v| < 0.51 ulp(v)
//   pdf                                        |y − v| < 0.51 ulp(v): Loader's decomposition of the
//                                              generalized Poisson mass, λ p(a − 1, λx) for a ≥ 1,
//                                              (a/x) p(a, λx) below, p(ν, t) = t^ν e^(−t)/Γ(ν + 1) =
//                                              e^(−δ(ν) − bd0(ν, t))/√(2πν), λx exact in double-double,
//                                              one rounding
//   cdf P(a, λx), ccdf Q(a, λx)                |y − v| < 0.51 ulp(v): the incomplete gamma function at
//                                              the rounded λx, corrected to the first order by the
//                                              density times the error of the product; below λx =
//                                              2^−1000, P = (λx)^a/Γ(1 + a), Q = −expm1 of its log
//   quantile, cquantile                        |y − v| < 0.51 ulp(v): the inverse of the incomplete
//                                              gamma function in double-double, divided by λ, one
//                                              rounding; in the subnormals, log x from P ≈ (λx)^a/Γ(1 + a)
//   log_pdf, entropy                           |y − v| < 1 ulp(v); the entropy a − log λ + log Γ(a) +
//                                              (1 − a) ψ(a) written with Stirling's error δ, ½ log a +
//                                              ½ log 2π + ½ − 1/(2a) + δ(a) + (1 − a) δ'(a) − log λ, without
//                                              the cancellations of the usual form
// Draws: approximate (R1: the same bits for the same build; elsewhere a decision of rejection may
// differ by a rounding): Marsaglia and Tsang's method ("A simple method for generating gamma
// variables", 2000) on exactly drawn normal values, then Γ(a + 1) U^(1/a) for a < 1, divided by λ.
// Cost: about one normal draw, a uniform one and a logarithm per value (Apple Clang 21, -O2: 0.25 µs
// for a ≥ 1, 0.33 µs below); pdf 0.7 µs, cdf 3 µs, quantile 13 µs (a = 2.5).
//
// Contracts: a > 0 and λ > 0 finite; quantile(p), cquantile(q) for p, q in [0, 1] (narrow, LEVER_PRE,
// never noexcept). A NaN argument gives a NaN. Costs: pdf O(1); cdf, ccdf those of the incomplete
// gamma function; quantiles those of its inverse.
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/probability/detail/arithmetic.hpp>
#include <lever/notions/probability/detail/exact.hpp>
#include <lever/notions/probability/detail/gamma.hpp>
#include <lever/notions/probability/law.hpp>
#include <lever/notions/sets/infinity.hpp>
#include <lever/notions/sets/interval.hpp>
#include <lever/notions/special_functions/incomplete_gamma.hpp>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::laws {

template <law_real P = double>
class gamma;

template <floating_real P>
class gamma<P> {
public:
    using real_type = P;
    using value_type = P;

    struct parameters {
        double shape = 1;
        double rate = 1;
    };

    constexpr explicit gamma(parameters q) : shape_(q.shape), rate_(q.rate), variate_() {
        floating_point_arithmetic::detail::require_subnormals(); // first: a precondition on a subnormal parameter would read it as 0
        LEVER_PRE(q.shape > 0 && probability::detail::is_finite(q.shape) && q.rate > 0 && probability::detail::is_finite(q.rate));
        variate_ = probability::detail::gamma_variate(shape_);
    }

    constexpr double shape() const noexcept { return shape_; }
    constexpr double rate() const noexcept { return rate_; }
    constexpr sets::interval<double> support() const { return sets::interval<double>(0.0, sets::infinity); }

    constexpr double mean() const noexcept { return shape_ / rate_; }
    constexpr double variance() const {
        using probability::detail::exact_value;
        return (exact_value::of(shape_) / (exact_value::of(rate_) * exact_value::of(rate_))).rounded();
    }
    constexpr double mode() const {
        using probability::detail::exact_value;
        if (shape_ <= 1) {
            return 0;
        }
        return ((exact_value::of(shape_) - exact_value::of(1)) / exact_value::of(rate_)).rounded();
    }
    // 2/√a.
    constexpr double skewness(approximate_t) const noexcept {
        namespace xd = probability::detail::xd;
        return xd::rounded(xd::normalized(2.0, 0.0) / xd::sqrt(xd::normalized(shape_, 0.0)));
    }
    constexpr double excess_kurtosis() const noexcept { return 6 / shape_; }

    // ½ log a + ½ log 2π + ½ − 1/(2a) + δ(a) + (1 − a) δ'(a) − log λ.
    constexpr double entropy(approximate_t) const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        double const a = shape_;
        probability::detail::double_double h = probability::detail::half(xd::log_precise(a));
        h = xd::sum(h, {sd::half_log_two_pi_hi, sd::half_log_two_pi_lo});
        h = xd::sum(h, {0.5, 0.0});
        double const r = 0.5 / a;
        auto const [m, m_error] = sd::two_product(r, a);
        h = xd::sum(h, {-r, -(((0.5 - m) - m_error) / a)}); // −1/(2a)
        h = xd::sum(h, xd::stirling_error(a));
        auto const [c_hi, c_lo] = sd::two_sum(1.0, -a);
        h = xd::sum(h, xd::mul({c_hi, c_lo}, probability::detail::stirling_error_derivative(a)));
        h = xd::sum(h, xd::negated(xd::log_precise(rate_)));
        return h.hi + h.lo;
    }

    constexpr double pdf(double x, approximate_t) const noexcept {
        namespace xd = probability::detail::xd;
        double const a = shape_;
        if (!(x >= 0)) {
            return probability::detail::is_nan(x) ? x : 0.0;
        }
        if (x == 0) {
            return a < 1 ? probability::detail::infinity : a == 1 ? rate_ : 0.0;
        }
        if (x == probability::detail::infinity) {
            return 0;
        }
        xd::scaled const t = argument(x);
        xd::scaled const c = xd::normalized(probability::detail::inv_sqrt_2pi_hi, probability::detail::inv_sqrt_2pi_lo);
        if (a < 1) { // e^E c √a / x
            auto const [e_hi, e_lo] = probability::detail::poisson_exponent(a, t);
            if (e_hi < -1500) {
                return 0;
            }
            return xd::rounded(xd::exp_scaled(e_hi, e_lo) * c * xd::sqrt(xd::normalized(a, 0.0)) / x);
        }
        double const nu = a - 1; // exact below 2^53
        if (nu == 0) {           // λ e^(−λx)
            if (t.e > 11) {
                return 0;
            }
            auto const [t_hi, t_lo] = xd::unscaled(t);
            return xd::rounded(xd::exp_scaled(-t_hi, -t_lo) * xd::normalized(rate_, 0.0));
        }
        auto const [e_hi, e_lo] = probability::detail::poisson_exponent(nu, t); // λ e^E c / √ν
        if (e_hi < -1500) {
            return 0;
        }
        return xd::rounded(xd::exp_scaled(e_hi, e_lo) * c / xd::sqrt(xd::normalized(nu, 0.0)) * xd::normalized(rate_, 0.0));
    }

    constexpr double log_pdf(double x, approximate_t) const noexcept {
        namespace xd = probability::detail::xd;
        double const a = shape_;
        if (!(x >= 0)) {
            return probability::detail::is_nan(x) ? x : -probability::detail::infinity;
        }
        if (x == 0) {
            if (a < 1) {
                return probability::detail::infinity;
            }
            if (a == 1) {
                auto const [hi, lo] = xd::log_precise(rate_);
                return hi + lo;
            }
            return -probability::detail::infinity;
        }
        if (x == probability::detail::infinity) {
            return -probability::detail::infinity;
        }
        xd::scaled const t = argument(x);
        probability::detail::double_double const minus_half_log_2pi{-probability::detail::half_log_2pi_hi,
                                                                    -probability::detail::half_log_2pi_lo};
        if (a < 1) { // E − log(2π)/2 + (log a)/2 − log x
            auto e = probability::detail::poisson_exponent(a, t);
            if (!probability::detail::is_finite(e.hi)) {
                return e.hi;
            }
            e = xd::sum(e, minus_half_log_2pi);
            e = xd::sum(e, probability::detail::half(xd::log_precise(a)));
            e = xd::sum(e, xd::negated(xd::log_precise(x)));
            return e.hi + e.lo;
        }
        double const nu = a - 1;
        if (nu == 0) { // log λ − λx
            auto const [t_hi, t_lo] = xd::unscaled(t);
            if (!probability::detail::is_finite(t_hi)) {
                return -probability::detail::infinity;
            }
            auto const e = xd::sum(xd::log_precise(rate_), {-t_hi, -t_lo});
            return e.hi + e.lo;
        }
        auto e = probability::detail::poisson_exponent(nu, t); // E − log(2π)/2 − (log ν)/2 + log λ
        if (!probability::detail::is_finite(e.hi)) {
            return e.hi;
        }
        e = xd::sum(e, minus_half_log_2pi);
        e = xd::sum(e, xd::negated(probability::detail::half(xd::log_precise(nu))));
        e = xd::sum(e, xd::log_precise(rate_));
        return e.hi + e.lo;
    }

    // P(a, λx).
    constexpr double cdf(double x, approximate_t) const noexcept { return tail(x, false); }
    // Q(a, λx), without cancellation.
    constexpr double ccdf(double x, approximate_t) const noexcept { return tail(x, true); }

    // P⁻¹(a, p)/λ.
    constexpr double quantile(double p, approximate_t) const {
        LEVER_PRE(p >= 0 && p <= 1);
        if (p == 0) {
            return 0;
        }
        if (p == 1) {
            return probability::detail::infinity;
        }
        if (p <= 0.5) {
            return inverse(p, false);
        }
        return inverse(1.0 - p, true); // 1 − p exact
    }

    // The x with P(X > x) = q: Q⁻¹(a, q)/λ, without forming 1 − q.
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

    friend constexpr bool operator==(gamma const& a, gamma const& b) noexcept { return a.shape_ == b.shape_ && a.rate_ == b.rate_; }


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

    template <class G>
    constexpr double sample(G& g, approximate_t) const {
        return variate_.draw(g) / rate_;
    }

    // λx, with its exponent apart.
    constexpr probability::detail::scaled argument(double x) const noexcept {
        namespace xd = probability::detail::xd;
        return xd::normalized(x, 0.0) * xd::normalized(rate_, 0.0);
    }

    // P(X ≤ x) (or P(X > x)): P(a, t) at t = t_hi, corrected by f(t_hi) t_lo (f the density of the
    // standard gamma law), t = λx in double-double. Below 2^−1000, P(a, t) = t^a/Γ(a + 1) within
    // 2^−1000 relatively: e^L, L = a log t − log Γ(1 + a), and Q = −expm1(L).
    constexpr double tail(double x, bool upper) const noexcept {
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
        xd::scaled const t = argument(x);
        if (t.e < -1000) {
            return small_tail(t, upper);
        }
        double t_hi = probability::detail::infinity;
        double t_lo = 0;
        if (t.e <= 1023) {
            auto const [h, l] = xd::unscaled(t);
            t_hi = h;
            t_lo = l;
        }
        double special_value = 0;
        if (sd::incomplete_gamma_special(shape_, t_hi, upper, special_value)) {
            return special_value;
        }
        auto [value, value_upper] = sd::incomplete_gamma(shape_, t_hi);
        if (t_lo != 0 && value.hi != 0) {
            xd::scaled const density = xd::normalized(shape_, 0.0) * sd::gamma_prefix(shape_, t_hi) / t_hi;
            double const r = xd::rounded(density * xd::normalized(probability::detail::magnitude(t_lo), 0.0) / value);
            double const signed_r = (t_lo > 0) != value_upper ? r : -r; // dP/dt = f, dQ/dt = −f
            auto const [c_hi, c_lo] = sd::two_sum(1.0, signed_r);
            value = value * xd::normalized(c_hi, c_lo);
        }
        return value_upper == upper ? xd::rounded(value) : sd::one_minus(value);
    }

    // log Γ(1 + a) in double-double.
    constexpr probability::detail::double_double log_gamma_one_plus_shape() const noexcept {
        namespace sd = probability::detail::sd;
        if (shape_ <= 0.25) {
            return sd::lgamma1p_small(shape_);
        }
        auto const [g_hi, g_lo] = sd::two_sum(1.0, shape_);
        return probability::detail::xd::log_gamma(g_hi, g_lo);
    }

    // P(a, t) or Q(a, t) for t < 2^−1000.
    constexpr double small_tail(probability::detail::scaled const& t, bool upper) const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        if (shape_ < 0x1p-800) {
            // L = a (log t + γ) within 2^−780 relatively (log Γ(1 + a) = −γ a + O(a²)), |L| < 2^−780: Q =
            // −L, P = 1 + L. The products are taken on a 2^400, so that they stay exact.
            double const a_scaled = shape_ * 0x1p400;
            auto const l = xd::sum(xd::mul({a_scaled, 0.0}, xd::log(t)),
                                   xd::negated(xd::mul({sd::lgamma1p_series[0][0], sd::lgamma1p_series[0][1]}, {a_scaled, 0.0})));
            xd::scaled const q = xd::normalized(-l.hi, -l.lo, -400);
            return upper ? xd::rounded(q) : sd::one_minus(q);
        }
        auto const l = xd::sum(xd::mul({shape_, 0.0}, xd::log(t)), xd::negated(log_gamma_one_plus_shape()));
        if (upper && l.hi > -40) {
            auto const [m_hi, m_lo] = xd::expm1_double_double(l.hi, l.lo);
            return -m_hi - m_lo;
        }
        xd::scaled const p = l.hi < -1500 ? xd::scaled_zero : xd::exp_scaled(l.hi, l.lo);
        return upper ? sd::one_minus(p) : xd::rounded(p);
    }

    // The x with P(a, λx) = t (Q(a, λx) = t when upper), t in (0, 1/2].
    constexpr double inverse(double t, bool upper) const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        auto const [s_hi, s_lo] = sd::gamma_inverse_double_double(shape_, t, upper);
        if (!probability::detail::is_finite(s_hi)) {
            return probability::detail::infinity;
        }
        if (s_hi < 0x1p-900) {
            // λx lost at the scale of 2^−1074; P(a, s) = s^a/Γ(a + 1) within 2^−900, whence
            // log s = (log P + log Γ(1 + a))/a, P = t or 1 − t.
            double const a = shape_;
            probability::detail::double_double lp{};
            if (!upper) {
                lp = xd::log_precise(t);
            } else {
                lp = xd::log1p_negative(-t); // log(1 − t), t the side of Q
            }
            probability::detail::double_double l = xd::divide(xd::sum(lp, log_gamma_one_plus_shape()), {a, 0.0});
            l = xd::sum(l, xd::negated(xd::log_precise(rate_))); // x = s/λ
            if (l.hi < -1500) {
                return 0;
            }
            return xd::rounded(xd::exp_scaled(l.hi, l.lo));
        }
        return xd::rounded(xd::normalized(s_hi, s_lo) / rate_);
    }

    double shape_;
    double rate_;
    probability::detail::gamma_variate variate_;
};

// The law over double by default: laws::gamma({…}).
gamma(gamma<>::parameters) -> gamma<>;

} // namespace lever::probability::laws

LEVER_FPA_PROTECTED_END
