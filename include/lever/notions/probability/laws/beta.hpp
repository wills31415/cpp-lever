// The beta law of shapes α > 0 and β > 0: density x^(α−1) (1 − x)^(β−1) / B(α, β) on [0, 1].
//
//   namespace laws = lever::probability::laws;
//   laws::beta const b({.alpha = 2, .beta = 5});
//   b.pdf(0.3, lever::approximate); b.cdf(0.3, lever::approximate); b.quantile(0.5, lever::approximate); b.mean(); b.a(); b.b();
//
// (A member function cannot be named after its class: the shapes are read by a() and b().)
//
// Over double only (its distribution function is a real number: design/decisions.md S24, what
// remains). Guarantees (charter §2.1; forward bounds measured against mpmath on the reference vectors,
// for shapes from 2^−30 to 10^8, the quantiles for shapes up to 2^12; the entropy, where it vanishes —
// beta(1, 1) —, within 2^−70 absolutely):
//   mean α/(α + β), variance αβ/((α + β)²       correctly rounded (exactly, then rounded once)
//   (α + β + 1)), mode (α − 1)/(α + β − 2)
//   (0 or 1 at an end; NaN when it is not
//   unique: α, β ≤ 1), excess_kurtosis
//   6 ((α − β)²(α + β + 1) − αβ(α + β + 2)) /
//   (αβ (α + β + 2)(α + β + 3))
//   skewness 2 (β − α) √(α + β + 1) /           |y − v| < 0.51 ulp(v)
//   ((α + β + 2) √(αβ))
//   pdf                                         |y − v| < 0.51 ulp(v): for α, β > 2 Loader's
//                                               decomposition of the generalized binomial mass, (n + 1)
//                                               e^(δ(n) − δ(k) − δ(n−k) − bd0(k, nx) − bd0(n−k, n(1−x)))
//                                               √(n/(2π k (n − k))), k = α − 1, n = α + β − 2; otherwise
//                                               (α − 1) log x + (β − 1) log(1 − x) − log B(α, β) in
//                                               double-double; one rounding
//   cdf I_x(α, β), ccdf 1 − I_x(α, β),          the bound of lever::ibeta, ibetac, ibeta_inv and
//   quantile, cquantile                         ibetac_inv (0.51 ulp)
//   log_pdf, entropy                            |y − v| < 1 ulp(v); the entropy, log B(α, β) − (α − 1)
//                                               ψ(α) − (β − 1) ψ(β) + (n − 2) ψ(n), n = α + β, written
//                                               with Stirling's error δ: ½ log(αβ/n³) + ½ log 2π + ½ (1 −
//                                               1/α − 1/β + 2/n) + δ(α) + δ(β) − δ(n) − (α − 1) δ'(α) −
//                                               (β − 1) δ'(β) + (n − 2) δ'(n), without the cancellations
//                                               of the usual form
// Draws: approximate (R1): X = G₁/(G₁ + G₂), G₁ and G₂ of the gamma laws of shapes α and β (Marsaglia
// and Tsang's method), in logarithms when α < 1 or β < 1, 1/(1 + e^(log G₂ − log G₁)).
// Cost (Apple Clang 21, -O2): a draw 0.55 µs (0.66 µs in logarithms); pdf 1.4 µs, cdf 2.4 µs, quantile
// 26 µs (α = 2, β = 5).
//
// Contracts: α, β > 0 finite; quantile(p), cquantile(q) for p, q in [0, 1] (narrow, LEVER_PRE, never
// noexcept). A NaN argument gives a NaN. Costs: pdf O(1); cdf, ccdf those of the incomplete beta
// function; quantiles those of its inverse.
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/probability/detail/arithmetic.hpp>
#include <lever/notions/probability/detail/exact.hpp>
#include <lever/notions/probability/detail/gamma.hpp>
#include <lever/notions/probability/law.hpp>
#include <lever/notions/sets/interval.hpp>
#include <lever/notions/special_functions/beta.hpp>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::laws {

template <law_real P = double>
class beta;

template <floating_real P>
class beta<P> {
public:
    using real_type = P;
    using value_type = P;

    struct parameters {
        double alpha = 1;
        double beta = 1;
    };

    // Every member built in the initializer list, the checks first (through the first member): MSVC's
    // optimizer (Release, VS 18) stored the second shape as the first when the members were assigned
    // in the body and the constructor was inlined into a loop (design/decisions.md S24).
    constexpr explicit beta(parameters q)
        : a_(checked(q).alpha), b_(q.beta), first_(q.alpha), second_(q.beta) {}

    constexpr double a() const noexcept { return a_; }
    constexpr double b() const noexcept { return b_; }
    constexpr sets::interval<double> support() const { return sets::interval<double>(0.0, 1.0); }

    constexpr double mean() const { return (exact_a() / (exact_a() + exact_b())).rounded(); }
    constexpr double variance() const {
        using probability::detail::exact_value;
        exact_value const n = exact_a() + exact_b();
        return (exact_a() * exact_b() / (n * n * (n + exact_value::of(1)))).rounded();
    }
    // (α − 1)/(α + β − 2) for α, β > 1; 0 or 1 at an end; NaN when the mode is not unique.
    constexpr double mode() const {
        using probability::detail::exact_value;
        if (a_ > 1 && b_ > 1) {
            exact_value const one = exact_value::of(1);
            return ((exact_a() - one) / (exact_a() + exact_b() - exact_value::of(2))).rounded();
        }
        if (a_ <= 1 && b_ > 1) {
            return 0;
        }
        if (a_ > 1 && b_ <= 1) {
            return 1;
        }
        return probability::detail::quiet_nan;
    }
    // 2 (β − α) √(α + β + 1) / ((α + β + 2) √(αβ)).
    constexpr double skewness(approximate_t) const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        auto const [d, d_error] = sd::two_sum(b_, -a_);
        if (d == 0) {
            return 0;
        }
        auto const [n, n_error] = sd::two_sum(a_, b_);
        auto const n1 = xd::sum({n, n_error}, {1.0, 0.0});
        auto const n2 = xd::sum({n, n_error}, {2.0, 0.0});
        xd::scaled const numerator =
            xd::normalized(probability::detail::magnitude(d), d < 0 ? -d_error : d_error) * xd::sqrt(xd::normalized(n1.hi, n1.lo));
        xd::scaled const denominator =
            xd::normalized(n2.hi, n2.lo) * xd::sqrt(xd::normalized(a_, 0.0) * xd::normalized(b_, 0.0));
        xd::scaled r = numerator / denominator;
        r.e += 1; // 2 ·
        double const value = xd::rounded(r);
        return d < 0 ? -value : value;
    }
    constexpr double excess_kurtosis() const {
        using probability::detail::exact_value;
        exact_value const n = exact_a() + exact_b();
        exact_value const ab = exact_a() * exact_b();
        exact_value const d = exact_a() - exact_b();
        exact_value const n2 = n + exact_value::of(2);
        return (exact_value::of(6) * (d * d * (n + exact_value::of(1)) - ab * n2) / (ab * n2 * (n + exact_value::of(3)))).rounded();
    }

    constexpr double entropy(approximate_t) const noexcept {
        auto const [hi, lo] = probability::detail::beta_entropy(a_, b_);
        return hi + lo;
    }

    constexpr double pdf(double x, approximate_t) const noexcept {
        namespace xd = probability::detail::xd;
        if (!(x >= 0 && x <= 1)) {
            return probability::detail::is_nan(x) ? x : 0.0;
        }
        if (x == 0 || x == 1) {
            return edge(x == 0 ? a_ : b_, x == 0 ? b_ : a_, false);
        }
        auto const [e_hi, e_lo, factor] = density_exponent(x);
        if (e_hi < -1500) {
            return 0;
        }
        if (e_hi > 1400) {
            return probability::detail::infinity;
        }
        return xd::rounded(xd::exp_scaled(e_hi, e_lo) * factor);
    }

    constexpr double log_pdf(double x, approximate_t) const noexcept {
        namespace xd = probability::detail::xd;
        if (!(x >= 0 && x <= 1)) {
            return probability::detail::is_nan(x) ? x : -probability::detail::infinity;
        }
        if (x == 0 || x == 1) {
            return edge(x == 0 ? a_ : b_, x == 0 ? b_ : a_, true);
        }
        auto const [e_hi, e_lo, factor] = density_exponent(x);
        auto const e = xd::sum({e_hi, e_lo}, xd::log(factor));
        return e.hi + e.lo;
    }

    // I_x(α, β).
    constexpr double cdf(double x, approximate_t) const noexcept {
        if (probability::detail::is_nan(x)) {
            return x;
        }
        return x <= 0 ? 0.0 : x >= 1 ? 1.0 : special_functions::detail::ibeta(a_, b_, x);
    }
    // 1 − I_x(α, β), without cancellation.
    constexpr double ccdf(double x, approximate_t) const noexcept {
        if (probability::detail::is_nan(x)) {
            return x;
        }
        return x <= 0 ? 1.0 : x >= 1 ? 0.0 : special_functions::detail::ibetac(a_, b_, x);
    }

    constexpr double quantile(double p, approximate_t) const {
        LEVER_PRE(p >= 0 && p <= 1);
        return special_functions::detail::ibeta_inv(a_, b_, p);
    }
    // The x with P(X > x) = q, without forming 1 − q.
    constexpr double cquantile(double q, approximate_t) const {
        LEVER_PRE(q >= 0 && q <= 1);
        return special_functions::detail::ibetac_inv(a_, b_, q);
    }

    friend constexpr bool operator==(beta const& u, beta const& v) noexcept { return u.a_ == v.a_ && u.b_ == v.b_; }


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

    constexpr probability::detail::exact_value exact_a() const { return probability::detail::exact_value::of(a_); }
    constexpr probability::detail::exact_value exact_b() const { return probability::detail::exact_value::of(b_); }

    // G₁/(G₁ + G₂); in logarithms when a shape is below 1 (U^(1/a) may underflow).
    template <class G>
    constexpr double sample(G& g, approximate_t) const {
        if (a_ >= 1 && b_ >= 1) {
            double const first = first_.draw(g);
            double const second = second_.draw(g);
            return first / (first + second);
        }
        double const first = first_.draw_log(g);
        double const second = second_.draw_log(g);
        return 1 / (1 + special_functions::detail::exp_of(second - first));
    }

    struct exponent_and_factor {
        double hi, lo;
        probability::detail::scaled factor;
    };

    // pdf = e^(hi + lo) · factor.
    constexpr exponent_and_factor density_exponent(double x) const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        if (a_ > 2 && b_ > 2) { // the generalized binomial
            double const k = a_ - 1;
            double const m = b_ - 1; // exact below 2^53
            auto const [n_hi, n_lo] = sd::two_sum(k, m);
            auto const [q_hi, q_lo] = sd::two_sum(1.0, -x);
            auto const np = xd::mul({n_hi, n_lo}, {x, 0.0});
            auto const nq = xd::mul({n_hi, n_lo}, {q_hi, q_lo});
            auto e = xd::stirling_error(n_hi, n_lo);
            e = xd::sum(e, xd::negated(xd::stirling_error(k)));
            e = xd::sum(e, xd::negated(xd::stirling_error(m)));
            e = xd::sum(e, xd::negated(xd::deviance(k, np.hi, np.lo)));
            e = xd::sum(e, xd::negated(xd::deviance(m, nq.hi, nq.lo)));
            xd::scaled const n = xd::normalized(n_hi, n_lo);
            auto const [u_hi, u_lo] = xd::sum({n_hi, n_lo}, {1.0, 0.0});
            xd::scaled const factor = xd::normalized(u_hi, u_lo) * xd::sqrt(n / (xd::normalized(k, 0.0) * xd::normalized(m, 0.0))) *
                                      xd::normalized(probability::detail::inv_sqrt_2pi_hi, probability::detail::inv_sqrt_2pi_lo);
            return {e.hi, e.lo, factor};
        }
        // (α − 1) log x + (β − 1) log(1 − x) − log B(α, β)
        auto const [am_hi, am_lo] = sd::two_sum(a_, -1.0);
        auto const [bm_hi, bm_lo] = sd::two_sum(b_, -1.0);
        // −log B(α, β); log B(1, t) = −log t exactly (log_beta is accurate only absolutely near 0)
        probability::detail::double_double e{};
        if (a_ == 1) {
            e = xd::log_precise(b_);
        } else if (b_ == 1) {
            e = xd::log_precise(a_);
        } else {
            e = xd::negated(xd::log_beta(a_, b_));
        }
        if (am_hi != 0) {
            e = xd::sum(e, xd::mul({am_hi, am_lo}, xd::log_precise(x)));
        }
        if (bm_hi != 0) {
            e = xd::sum(e, xd::mul({bm_hi, bm_lo}, xd::log1p_negative(-x)));
        }
        return {e.hi, e.lo, xd::normalized(1.0, 0.0)};
    }

    // The density at 0 (s = α, t = β) or at 1 (s = β, t = α): +∞, 0, or t when s = 1 (B(1, t) = 1/t).
    constexpr double edge(double s, double t, bool logarithm) const noexcept {
        if (s < 1) {
            return probability::detail::infinity;
        }
        if (s > 1) {
            return logarithm ? -probability::detail::infinity : 0.0;
        }
        if (logarithm) {
            auto const [hi, lo] = probability::detail::xd::log_precise(t);
            return hi + lo;
        }
        return t;
    }

    static constexpr parameters const& checked(parameters const& q) {
        floating_point_arithmetic::detail::require_subnormals(); // first: a precondition on a subnormal parameter would read it as 0
        LEVER_PRE(q.alpha > 0 && probability::detail::is_finite(q.alpha) && q.beta > 0 && probability::detail::is_finite(q.beta));
        return q;
    }

    double a_;
    double b_;
    probability::detail::gamma_variate first_;
    probability::detail::gamma_variate second_;
};

// The law over double by default: laws::beta({…}).
beta(beta<>::parameters) -> beta<>;

} // namespace lever::probability::laws

LEVER_FPA_PROTECTED_END
