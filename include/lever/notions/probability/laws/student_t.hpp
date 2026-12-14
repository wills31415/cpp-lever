// Student's t law of ν > 0 degrees of freedom: density Γ((ν + 1)/2) / (√(νπ) Γ(ν/2)) · (1 + t²/ν)^(−(ν+1)/2)
// on ℝ (the law of Z/√(V/ν), Z standard normal and V of the χ² law of ν degrees of freedom,
// independent).
//
//   namespace laws = lever::probability::laws;
//   laws::student_t const s({.degrees_of_freedom = 5});
//   s.cdf(2.0, lever::approximate); s.quantile(0.975, lever::approximate); s.pdf(0.0, lever::approximate);
//
// Over double only. Guarantees (charter §2.1; forward bounds measured against mpmath on the reference
// vectors, for ν from 2^−20 to 2^30, the quantiles up to 2^13; the entropy, where it vanishes, within
// 2^−70 absolutely):
//   mean 0 (ν > 1), median, mode 0, skewness 0  exact; NaN where the moment does not exist (the mean
//   (ν > 3)                                     for ν ≤ 1, the skewness for ν ≤ 3)
//   variance ν/(ν − 2) (ν > 2),                 correctly rounded (exactly, then rounded once); +∞ for
//   excess_kurtosis 6/(ν − 4) (ν > 4)           1 < ν ≤ 2 and 2 < ν ≤ 4 respectively, NaN below
//   pdf                                         |y − v| < 0.51 ulp(v): Γ((ν + 1)/2)/Γ(ν/2) without
//                                               cancellation, (1 + t²/ν)^(−(ν+1)/2) by log1p in
//                                               double-double, one rounding
//   cdf, ccdf                                   |y − v| < 0.51 ulp(v): P(T > |t|) = I_x(ν/2, ½)/2,
//                                               x = ν/(ν + t²) and 1 − x = t²/(ν + t²) in double-double,
//                                               the incomplete beta function at the smaller of them,
//                                               corrected to the first order
//   quantile, cquantile                         |y − v| < 0.51 ulp(v): the inverse of the incomplete
//                                               beta function, x and 1 − x in double-double, then
//                                               t² = ν (1 − x)/x, a square root, one rounding
//   log_pdf, entropy                            |y − v| < 1 ulp(v); the entropy (ν + 1)/2 (ψ((ν + 1)/2)
//                                               − ψ(ν/2)) + ½ log ν + log B(ν/2, ½) written with
//                                               Stirling's error, without cancellation
// Draws: approximate (R1): Z/√(W/h), h = ν/2, Z an exactly drawn normal value and W of the gamma law of
// shape h (Marsaglia and Tsang's method).
// Cost (Apple Clang 21, -O2): a draw 0.5 µs; cdf 7 µs, quantile 37 µs (ν = 5).
//
// Contracts: ν ≥ 2^−1021 finite (so that ν/2 is exact: below, ν would be a subnormal number);
// quantile(p), cquantile(q) for p, q in [0, 1] (narrow, LEVER_PRE, never
// noexcept). A NaN argument gives a NaN. Costs: pdf O(1); cdf, ccdf those of the incomplete beta
// function; quantiles those of its inverse.
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/probability/detail/arithmetic.hpp>
#include <lever/notions/probability/detail/beta.hpp>
#include <lever/notions/probability/detail/exact.hpp>
#include <lever/notions/probability/detail/gamma.hpp>
#include <lever/notions/probability/law.hpp>
#include <lever/notions/sets/interval.hpp>
#include <lever/notions/special_functions/beta.hpp>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::laws {

template <law_real P = double>
class student_t;

template <floating_real P>
class student_t<P> {
public:
    using real_type = P;
    using value_type = P;

    struct parameters {
        double degrees_of_freedom = 1;
    };

    constexpr explicit student_t(parameters q) : nu_(q.degrees_of_freedom), variate_() {
        floating_point_arithmetic::detail::require_subnormals(); // first: a precondition on a subnormal parameter would read it as 0
        LEVER_PRE(q.degrees_of_freedom >= 0x1p-1021 && probability::detail::is_finite(q.degrees_of_freedom));
        variate_ = probability::detail::gamma_variate(half_nu());
    }

    constexpr double degrees_of_freedom() const noexcept { return nu_; }
    constexpr sets::interval<double> support() const { return sets::interval<double>::entire(); }

    constexpr double mean() const noexcept { return nu_ > 1 ? 0.0 : probability::detail::quiet_nan; }
    constexpr double median() const noexcept { return 0; }
    constexpr double mode() const noexcept { return 0; }
    // ν/(ν − 2) (ν > 2), +∞ (1 < ν ≤ 2).
    constexpr double variance() const {
        using probability::detail::exact_value;
        if (nu_ <= 1) {
            return probability::detail::quiet_nan;
        }
        if (nu_ <= 2) {
            return probability::detail::infinity;
        }
        return (exact_value::of(nu_) / (exact_value::of(nu_) - exact_value::of(2))).rounded();
    }
    constexpr double skewness() const noexcept { return nu_ > 3 ? 0.0 : probability::detail::quiet_nan; }
    // 6/(ν − 4) (ν > 4), +∞ (2 < ν ≤ 4).
    constexpr double excess_kurtosis() const {
        using probability::detail::exact_value;
        if (nu_ <= 2) {
            return probability::detail::quiet_nan;
        }
        if (nu_ <= 4) {
            return probability::detail::infinity;
        }
        return (exact_value::of(6) / (exact_value::of(nu_) - exact_value::of(4))).rounded();
    }

    // (h + ½)(ψ(h + ½) − ψ(h)) + ½ log ν + ½ log π + lgamma(h) − lgamma(h + ½), h = ν/2, with
    // ψ(h + ½) − ψ(h) = log1p(1/(2h)) − 1/(2(h + ½)) + 1/(2h) + δ'(h + ½) − δ'(h).
    constexpr double entropy(approximate_t) const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        double const h = half_nu();
        auto const [hp_hi, hp_lo] = sd::two_sum(h, 0.5); // h + ½
        double const r = 0.5 / h;
        auto const [m, m_error] = sd::two_product(r, h);
        probability::detail::double_double const inverse_2h{r, ((0.5 - m) - m_error) / h}; // 1/(2h)
        probability::detail::double_double difference = xd::log1p_positive(inverse_2h.hi, inverse_2h.lo);
        probability::detail::double_double const inverse_2hp = xd::divide({0.5, 0.0}, {hp_hi, hp_lo});
        difference = xd::sum(difference, xd::negated(inverse_2hp));
        difference = xd::sum(difference, inverse_2h);
        difference = xd::sum(difference, probability::detail::stirling_error_derivative(hp_hi));
        difference = xd::sum(difference, xd::negated(probability::detail::stirling_error_derivative(h)));
        probability::detail::double_double e = xd::mul({hp_hi, hp_lo}, difference);
        e = xd::sum(e, probability::detail::half(xd::log_precise(nu_)));
        e = xd::sum(e, probability::detail::half({sd::log_pi_hi, sd::log_pi_lo}));
        e = xd::sum(e, sd::log_gamma_ratio(0.5, h)); // lgamma(h) − lgamma(h + ½)
        return e.hi + e.lo;
    }

    constexpr double pdf(double t, approximate_t) const noexcept {
        namespace xd = probability::detail::xd;
        if (probability::detail::is_nan(t)) {
            return t;
        }
        auto const [e_hi, e_lo] = log_density(t);
        if (e_hi < -1500) {
            return 0;
        }
        return xd::rounded(xd::exp_scaled(e_hi, e_lo));
    }
    constexpr double log_pdf(double t, approximate_t) const noexcept {
        if (probability::detail::is_nan(t)) {
            return t;
        }
        auto const [e_hi, e_lo] = log_density(t);
        return e_hi + e_lo;
    }

    constexpr double cdf(double t, approximate_t) const noexcept { return distribution(t, false); }
    constexpr double ccdf(double t, approximate_t) const noexcept { return distribution(t, true); }

    constexpr double quantile(double p, approximate_t) const {
        namespace xd = probability::detail::xd;
        LEVER_PRE(p >= 0 && p <= 1);
        if (p == 0) {
            return -probability::detail::infinity;
        }
        if (p == 1) {
            return probability::detail::infinity;
        }
        if (p == 0.5) {
            return 0;
        }
        double const tail = p < 0.5 ? p : 1.0 - p; // exact
        double const h = half_nu();
        auto const [x, y] = probability::detail::beta_inverse_xy(h, 0.5, 2.0 * tail, false); // I_x(ν/2, ½) = 2 tail
        double magnitude_t = 0;
        if (x.hi < 0x1p-900) {
            // x lost below the subnormals while t is still a double: I_x(h, ½) = x^h/(h B(h, ½)) within
            // 2^−900, whence log x, then log t = (log ν − log x)/2.
            auto const l = xd::sum(xd::log_precise(2.0 * tail), probability::detail::log_shape_beta(h, 0.5));
            probability::detail::double_double const lx = xd::divide(l, {h, 0.0});
            auto const d = xd::sum(xd::log_precise(nu_), xd::negated(lx));
            auto const [lt_hi, lt_lo] = probability::detail::half(d);
            magnitude_t = lt_hi > 1400 ? probability::detail::infinity : xd::rounded(xd::exp_scaled(lt_hi, lt_lo));
        } else { // t² = ν y / x
            xd::scaled const t2 = xd::normalized(nu_, 0.0) * xd::normalized(y.hi, y.lo) / xd::normalized(x.hi, x.lo);
            magnitude_t = xd::rounded(xd::sqrt(t2));
        }
        return p < 0.5 ? -magnitude_t : magnitude_t;
    }

    // The t with P(T > t) = q, without forming 1 − q: −quantile(q) (the law is symmetric).
    constexpr double cquantile(double q, approximate_t) const {
        LEVER_PRE(q >= 0 && q <= 1);
        if (q >= 0.5) {
            return quantile(1.0 - q, approximate); // 1 − q exact
        }
        return -quantile(q, approximate);
    }

    friend constexpr bool operator==(student_t const& u, student_t const& v) noexcept { return u.nu_ == v.nu_; }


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

    constexpr double half_nu() const noexcept { return floating_point_arithmetic::detail::unfused_mul(nu_, 0.5); }

    // Z/√(W/h), W of Γ(h, 1): V/ν = 2W/(2h).
    template <class G>
    constexpr double sample(G& g, approximate_t) const {
        double const z = probability::detail::standard_normal(g);
        double const w = variate_.draw(g);
        return z / special_functions::detail::sqrt_of(w / half_nu());
    }

    // log f(t) = lgamma(h + ½) − lgamma(h) − ½ log(νπ) − (h + ½) log1p(t²/ν), h = ν/2.
    constexpr probability::detail::double_double log_density(double t) const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        double const h = half_nu();
        probability::detail::double_double e = xd::negated(sd::log_gamma_ratio(0.5, h)); // lgamma(h + ½) − lgamma(h)
        e = xd::sum(e, xd::negated(probability::detail::half(xd::log_precise(nu_))));
        e = xd::sum(e, xd::negated(probability::detail::half({sd::log_pi_hi, sd::log_pi_lo})));
        double const a = probability::detail::magnitude(t);
        if (a == 0) {
            return e;
        }
        if (a == probability::detail::infinity) {
            return {-probability::detail::infinity, 0.0};
        }
        // w = t²/ν, with its exponent apart; log1p(w) = log w + log1p(1/w) for a huge w.
        xd::scaled const w = xd::normalized(a, 0.0) * xd::normalized(a, 0.0) / nu_;
        probability::detail::double_double l{};
        if (w.e > 60) {
            l = xd::log(w);
            auto const [iw_hi, iw_lo] = xd::unscaled(xd::normalized(1.0, 0.0) / w);
            l = xd::sum(l, {iw_hi, iw_lo});
        } else {
            auto const [w_hi, w_lo] = xd::unscaled(w);
            l = xd::log1p_positive(w_hi, w_lo);
        }
        auto const [hp_hi, hp_lo] = sd::two_sum(h, 0.5);
        return xd::sum(e, xd::negated(xd::mul({hp_hi, hp_lo}, l)));
    }

    // P(T ≤ t) (or P(T > t)), from the tail P(T > |t|) = I_x(ν/2, ½)/2.
    constexpr double distribution(double t, bool upper) const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        if (probability::detail::is_nan(t)) {
            return t;
        }
        if (t == 0) {
            return 0.5;
        }
        double const a = probability::detail::magnitude(t);
        bool const tail_side = (t < 0) != upper; // the value asked for is the tail
        if (a == probability::detail::infinity) {
            return tail_side ? 0.0 : 1.0;
        }
        // x = ν/(ν + t²), y = t²/(ν + t²), with their exponents apart, then in double-double.
        xd::scaled const t2 = xd::normalized(a, 0.0) * xd::normalized(a, 0.0);
        xd::scaled const nus = xd::normalized(nu_, 0.0);
        xd::scaled x{};
        xd::scaled y{};
        if (t2.e > nus.e + 1100) { // t² huge: x = ν/t²
            x = nus / t2;
            y = xd::normalized(1.0, 0.0);
        } else if (nus.e > t2.e + 1100) { // t² tiny beside ν
            x = xd::normalized(1.0, 0.0);
            y = t2 / nus;
        } else {
            auto const [th, tl] = xd::unscaled(t2);
            auto const [s_hi, s_lo] = xd::sum({nu_, 0.0}, {th, tl});
            xd::scaled const s = xd::normalized(s_hi, s_lo);
            x = nus / s;
            y = t2 / s;
        }
        auto const xv = xd::unscaled(x);
        auto const yv = xd::unscaled(y);
        if (xv.hi == 0) { // the tail below 2^−1075
            return tail_side ? 0.0 : 1.0;
        }
        if (yv.hi == 0) {
            return 0.5;
        }
        auto [value, complement] = probability::detail::incomplete_beta_dd(half_nu(), 0.5, xv, yv);
        // tail = I_x/2: value = I_x when !complement (accurate), otherwise value = 1 − I_x.
        value.e -= 1; // ½ ·
        if (!complement) {
            return tail_side ? xd::rounded(value) : sd::one_minus(value);
        }
        // tail = ½ − value/2 (near ½)
        auto const [v_hi, v_lo] = xd::unscaled(value);
        auto const [q, q_error] = sd::two_sum(0.5, -v_hi);
        double const tail = q + (q_error - v_lo);
        if (tail_side) {
            return tail;
        }
        auto const [r, r_error] = sd::two_sum(0.5, v_hi);
        return r + (r_error + v_lo);
    }

    double nu_;
    probability::detail::gamma_variate variate_;
};

// The law over double by default: laws::student_t({…}).
student_t(student_t<>::parameters) -> student_t<>;

} // namespace lever::probability::laws

LEVER_FPA_PROTECTED_END
