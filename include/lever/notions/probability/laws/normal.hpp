// The normal (Gaussian) law of mean μ and standard deviation σ > 0: density e^(−z²/2) / (σ √(2π)),
// z = (x − μ)/σ.
//
//   namespace laws = lever::probability::laws;
//   laws::normal const n({.mean = 0, .stddev = 1});
//   n.cdf(-3.0, lever::approximate); n.quantile(0.975, lever::approximate); n.pdf(1.0, lever::approximate);
//
// Over double only for now (over an exact field its distribution function is a real number:
// design/decisions.md S23, what remains). Guarantees (charter §2.1, forward bounds measured against
// mpmath on the reference vectors):
//   mean, median, mode μ; skewness 0; excess_kurtosis 0    exact
//   variance σ²                                             correctly rounded
//   pdf, cdf Φ(z) = erfc(−z/√2)/2, ccdf, quantile,          |y − v| < 0.51 ulp(v): z in double-double,
//   cquantile                                               erfc and its first-order expansion for the
//                                                           double-double argument, one final
//                                                           rounding; quantiles by erfc⁻¹ then a
//                                                           Newton step in double-double
//   log_pdf, entropy                                        |y − v| < 1 ulp(v)
// Draws: exact. |Z| drawn exactly (an exponential rejection decided in exact interval arithmetic on lazy
// reals), a uniform sign, then the correct rounding of μ + σZ: the value drawn follows the exact law
// rounded to the nearest double, the same bits on every platform (charter R3). Consumption: 12.3
// words per draw on average (measured). Cost: about 220 ns (Apple Clang 21, -O2).
//
// Contracts: μ finite, σ > 0 finite; quantile(p), cquantile(q) for p, q in [0, 1] (narrow, LEVER_PRE,
// never noexcept). A NaN argument gives a NaN. Costs: O(1).
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/probability/detail/arithmetic.hpp>
#include <lever/notions/probability/detail/exact.hpp>
#include <lever/notions/probability/detail/gaussian.hpp>
#include <lever/notions/probability/detail/lazy.hpp>
#include <lever/notions/probability/law.hpp>
#include <lever/notions/random/uniform.hpp>
#include <lever/notions/sets/infinity.hpp>
#include <lever/notions/sets/interval.hpp>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::laws {

template <law_real P = double>
class normal;

template <floating_real P>
class normal<P> {
public:
    using real_type = P;
    using value_type = P;

    struct parameters {
        double mean = 0;
        double stddev = 1;
    };

    constexpr explicit normal(parameters q) : mean_(q.mean), sigma_(q.stddev) {
        floating_point_arithmetic::detail::require_subnormals(); // first: a precondition on a subnormal parameter would read it as 0
        LEVER_PRE(probability::detail::is_finite(q.mean) && q.stddev > 0 && probability::detail::is_finite(q.stddev));
    }

    constexpr double stddev() const noexcept { return sigma_; }
    constexpr sets::interval<double> support() const { return sets::interval<double>::entire(); }

    constexpr double mean() const noexcept { return mean_; }
    constexpr double median() const noexcept { return mean_; }
    constexpr double mode() const noexcept { return mean_; }
    constexpr double variance() const {
        using probability::detail::exact_value;
        return (exact_value::of(sigma_) * exact_value::of(sigma_)).rounded();
    }
    constexpr double skewness() const noexcept { return 0; }
    constexpr double excess_kurtosis() const noexcept { return 0; }
    // log σ + (1 + log 2π)/2.
    constexpr double entropy(approximate_t) const noexcept {
        namespace sd = probability::detail::sd;
        auto const [hi, lo] = probability::detail::xd::log_precise(sigma_);
        auto const [s, s_error] = sd::two_sum(hi, probability::detail::normal_entropy_hi);
        return s + (s_error + (lo + probability::detail::normal_entropy_lo));
    }

    constexpr double pdf(double x, approximate_t) const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        namespace fp = floating_point_arithmetic::detail;
        auto const [z_hi, z_lo] = probability::detail::standardize(x, mean_, sigma_);
        double const a = probability::detail::magnitude(z_hi);
        if (!(a < 54.6)) { // e^(−z²/2)/(σ√2π) < 2^−1075; NaN
            return probability::detail::is_nan(a) ? x : 0.0;
        }
        xd::scaled e{1.0, 0.0, 0};
        if (a >= 0x1p-480) { // otherwise e^(−z²/2) rounds to 1
            auto const [s, s_error] = sd::two_product(z_hi, z_hi);
            double const s_lo = s_error + fp::unfused_mul(2.0, fp::unfused_mul(z_hi, z_lo));
            e = xd::exp_scaled(fp::unfused_mul(s, -0.5), fp::unfused_mul(s_lo, -0.5));
        }
        xd::scaled const c = xd::normalized(probability::detail::inv_sqrt_2pi_hi, probability::detail::inv_sqrt_2pi_lo);
        return xd::rounded(e * c / sigma_);
    }

    // −z²/2 − log σ − log(2π)/2.
    constexpr double log_pdf(double x, approximate_t) const noexcept {
        namespace sd = probability::detail::sd;
        namespace fp = floating_point_arithmetic::detail;
        auto const [z_hi, z_lo] = probability::detail::standardize(x, mean_, sigma_);
        double const a = probability::detail::magnitude(z_hi);
        if (!(a < 0x1p500)) { // z²/2 dominates (−∞ included); NaN
            return probability::detail::is_nan(a) ? x : -fp::unfused_mul(fp::unfused_mul(z_hi, z_hi), 0.5);
        }
        double y_hi = 0;
        double y_lo = 0;
        if (a >= 0x1p-480) {
            auto const [s, s_error] = sd::two_product(z_hi, z_hi);
            y_hi = fp::unfused_mul(s, 0.5);
            y_lo = fp::unfused_mul(s_error + fp::unfused_mul(2.0, fp::unfused_mul(z_hi, z_lo)), 0.5);
        }
        auto const [l_hi, l_lo] = probability::detail::xd::log_precise(sigma_);
        auto const [s1, e1] = sd::two_sum(-y_hi, -l_hi);
        auto const [s2, e2] = sd::two_sum(s1, -probability::detail::half_log_2pi_hi);
        return s2 + ((e1 + e2) - ((y_lo + l_lo) + probability::detail::half_log_2pi_lo));
    }

    // Φ(z) = erfc(−z/√2)/2.
    constexpr double cdf(double x, approximate_t) const noexcept {
        auto const [w_hi, w_lo] = scaled_argument(x);
        return probability::detail::half_erfc(-w_hi, -w_lo);
    }
    // 1 − Φ(z) = erfc(z/√2)/2, without cancellation.
    constexpr double ccdf(double x, approximate_t) const noexcept {
        auto const [w_hi, w_lo] = scaled_argument(x);
        return probability::detail::half_erfc(w_hi, w_lo);
    }

    // μ + σ Φ⁻¹(p).
    constexpr double quantile(double p, approximate_t) const {
        LEVER_PRE(p >= 0 && p <= 1);
        if (p == 0) {
            return -probability::detail::infinity;
        }
        if (p == 1) {
            return probability::detail::infinity;
        }
        auto const [x_hi, x_lo] = probability::detail::standard_quantile(p);
        if (x_hi == 0) {
            return mean_;
        }
        return probability::detail::affine(mean_, sigma_, x_hi, x_lo);
    }
    // The x with P(X > x) = q: μ − σ Φ⁻¹(q), without forming 1 − q.
    constexpr double cquantile(double q, approximate_t) const {
        LEVER_PRE(q >= 0 && q <= 1);
        if (q >= 0.5) {
            return quantile(1.0 - q, approximate); // 1 − q exact
        }
        if (q == 0) {
            return probability::detail::infinity;
        }
        auto const [x_hi, x_lo] = probability::detail::standard_quantile(q);
        return probability::detail::affine(mean_, sigma_, -x_hi, -x_lo);
    }

    friend constexpr bool operator==(normal const&, normal const&) = default;


    // Without lever::approximate the reference is asked for (design/decisions.md S27): refused, by a
    // deleted overload whose parameter names the rule.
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
    constexpr double median(approximate_t) const { return median(); }
    constexpr double mode(approximate_t) const { return mode(); }
    constexpr double variance(approximate_t) const { return variance(); }
    constexpr double skewness(approximate_t) const { return skewness(); }
    constexpr double excess_kurtosis(approximate_t) const { return excess_kurtosis(); }

private:
    friend struct probability::detail::law_access;

    // |Z| exactly, a sign from the leading bit of the next word, μ ± σ|Z| correctly rounded.
    template <class G>
    constexpr double sample(G& g) const {
        probability::detail::lazy_real v = probability::detail::exact_half_normal(g);
        bool const negative = (random::random_bits(g) >> 63) != 0;
        return probability::detail::round_lazy(mean_, sigma_, 1.0, negative, v, g);
    }

    // z/√2 in double-double.
    constexpr probability::detail::double_double scaled_argument(double x) const noexcept {
        namespace sd = probability::detail::sd;
        namespace fp = floating_point_arithmetic::detail;
        auto const [z_hi, z_lo] = probability::detail::standardize(x, mean_, sigma_);
        if (z_hi == 0 || !probability::detail::is_finite(z_hi)) {
            return {z_hi, 0.0};
        }
        auto const [m, m_error] = sd::two_product(z_hi, probability::detail::inv_sqrt2_hi);
        return sd::fast_two_sum(m, m_error + (fp::unfused_mul(z_hi, probability::detail::inv_sqrt2_lo) +
                                              fp::unfused_mul(z_lo, probability::detail::inv_sqrt2_hi)));
    }

    double mean_;
    double sigma_;
};

// The law over double by default: laws::normal({…}).
normal(normal<>::parameters) -> normal<>;

} // namespace lever::probability::laws

LEVER_FPA_PROTECTED_END
