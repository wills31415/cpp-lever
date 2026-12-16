// The binomial law: the number of successes in n independent Bernoulli trials of parameter p,
// P(X = k) = C(n, k) p^k (1 − p)^(n − k), 0 ≤ k ≤ n.
//
//   namespace laws = lever::probability::laws;
//   laws::binomial const b({.trials = 20, .p = 0.3});
//   b.pmf(6, lever::approximate); b.cdf(6, lever::approximate); b.quantile(0.5, lever::approximate); b.mean();
//   laws::binomial<lever::rational> const exact({.trials = 10, .p = rational(1, 3)});
//   exact.pmf(3) == rational(15360, 59049);
//
// Over double (charter §2.1; design/decisions.md S23):
//   mean n p, variance n p (1 − p),              correctly rounded (exactly, then rounded once)
//   excess_kurtosis (1 − 6 p q)/(n p q)
//   mode ⌊(n + 1) p⌋ (at most n)                 exact
//   skewness (1 − 2p)/√(n p q)                   |y − v| < 0.51 ulp(v)
//   pmf                                          |y − v| < 0.51 ulp(v): Loader's decomposition,
//                                                e^(δ(n) − δ(k) − δ(n−k) − bd0(k, np) − bd0(n−k, nq))
//                                                · √(n / (2π k (n − k))), one rounding
//   log_pmf                                      |y − v| < 1 ulp(v)
//   cdf 1 − I_p(k + 1, n − k), ccdf I_p(…)       the bound of lever::ibetac and lever::ibeta
//                                                (0.51 ulp, for n up to 2^20)
//   quantile(u)                                  the least k with F(k) ≥ u, F decided on the
//                                                incomplete beta function in double-double: the
//                                                quantile of the true law unless F(k) lies within
//                                                2^−60 (relatively) of u
// Over an exact ordered field P: every function exact (sums of C(n, k) p^k q^(n−k), the coefficients
// those of combinatorics, given in P); a measure of measure_theory.
//
// Draws. Over double: approximate (R1: the same bits for the same build; elsewhere a decision of
// rejection may differ by a rounding): with p' = min(p, 1 − p) and the symmetry, sequential
// inversion for n p' < 10, BTRS otherwise (Hörmann, "The generation of binomial random variates",
// 1993: a transformed rejection, O(1)). Over P: exact, by inversion of F on the words of U.
//
// Contracts: n ≥ 0, 0 ≤ p ≤ 1; quantile(u) for u in [0, 1] (narrow, LEVER_PRE, never noexcept);
// quantile(0) = 0. Costs: pmf O(1), cdf and ccdf those of the incomplete beta function, quantile
// O(log n) of them; over P, cdf O(k) operations of P, the moments O(1).
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/combinatorics/counting.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/measure_theory/extended.hpp>
#include <lever/notions/probability/detail/arithmetic.hpp>
#include <lever/notions/probability/detail/discrete.hpp>
#include <lever/notions/probability/detail/exact.hpp>
#include <lever/notions/probability/law.hpp>
#include <lever/notions/random/uniform.hpp>
#include <lever/notions/sets/interval.hpp>
#include <lever/notions/special_functions/beta.hpp>
#include <lever/notions/special_functions/error_function.hpp>
#include <lever/notions/special_functions/gamma.hpp>

#include <cstdint>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability::laws {

template <law_real P = double, law_integer I = std::int64_t>
class binomial;

namespace detail {
namespace fpa = floating_point_arithmetic;

// p^k, k ≥ 0, in an exact field, by repeated squaring.
template <class P>
constexpr P power(P base, std::uint64_t k) {
    P result(1);
    while (k != 0) {
        if ((k & 1) != 0) {
            result = result * base;
        }
        k >>= 1;
        if (k != 0) {
            base = base * base;
        }
    }
    return result;
}

// Φ⁻¹(u), u in (0, 1), approximately: the start of the searches of the quantiles.
constexpr double normal_quantile_guess(double u) noexcept {
    return -fpa::detail::unfused_mul(0x1.6a09e667f3bcdp+0, special_functions::detail::erfc_inv(2.0 * u));
}

} // namespace detail

template <floating_real P, law_integer I>
class binomial<P, I> {
public:
    using real_type = P;
    using value_type = I;

    struct parameters {
        I trials = 1;
        double p = 0.5;
    };

    constexpr explicit binomial(parameters q) : n_(q.trials), p_(q.p) {
        floating_point_arithmetic::detail::require_subnormals(); // first: a precondition on a subnormal parameter would read it as 0
        LEVER_PRE(q.trials >= 0 && q.p >= 0 && q.p <= 1);
        prepare();
    }

    constexpr I trials() const noexcept { return n_; }
    constexpr double p() const noexcept { return p_; }
    // [0, n], or {0} for p = 0, {n} for p = 1.
    constexpr sets::interval<I> support() const { return sets::interval<I>(p_ == 1 ? n_ : I(0), p_ == 0 ? I(0) : n_); }

    constexpr double mean() const { return (exact_n() * exact_p()).rounded(); }
    constexpr double variance() const { return (exact_n() * exact_p() * exact_q()).rounded(); }
    constexpr double excess_kurtosis() const {
        if (degenerate()) { // 0/0
            return probability::detail::quiet_nan;
        }
        using probability::detail::exact_value;
        exact_value const pq = exact_p() * exact_q();
        return ((exact_value::of(1) - exact_value::of(6) * pq) / (exact_n() * pq)).rounded();
    }
    constexpr double skewness(approximate_t) const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        if (degenerate()) {
            return probability::detail::quiet_nan;
        }
        auto const [q, q_error] = sd::two_sum(1.0, -p_);
        auto const [d, d_error] = sd::two_sum(q, -p_); // 1 − 2p = q − p, with the error of q
        double const d_lo = d_error + q_error;
        if (d == 0 && d_lo == 0) {
            return 0;
        }
        xd::scaled const npq = xd::normalized(static_cast<double>(n_), 0.0) * xd::normalized(p_, 0.0) * xd::normalized(q, q_error);
        xd::scaled const ratio = xd::normalized(probability::detail::magnitude(d), d < 0 ? -d_lo : d_lo) / xd::sqrt(npq);
        double const r = xd::rounded(ratio);
        return d < 0 ? -r : r;
    }
    constexpr I mode() const {
        using probability::detail::exact_value;
        // ⌊(n + 1) p⌋ ≤ n + 1, at most n (p = 1).
        double const m = ((exact_n() + exact_value::of(1)) * exact_p()).rounded();
        auto const k = static_cast<I>(probability::detail::xd::floor_nonnegative(m));
        return k > n_ ? n_ : k;
    }

    constexpr double pmf(I k, approximate_t) const noexcept {
        namespace xd = probability::detail::xd;
        if (k < 0 || k > n_) {
            return 0;
        }
        if (p_ == 0 || p_ == 1 || n_ == 0) {
            return k == (p_ == 1 ? n_ : I(0)) ? 1.0 : 0.0;
        }
        auto const [e_hi, e_lo] = log_mass(k);
        if (e_hi < -746) {
            return 0;
        }
        xd::scaled value = xd::exp_scaled(e_hi, e_lo);
        if (k != 0 && k != n_) {
            value = value * prefactor(k);
        }
        return xd::rounded(value);
    }

    constexpr double log_pmf(I k, approximate_t) const noexcept {
        namespace xd = probability::detail::xd;
        if (k < 0 || k > n_) {
            return -probability::detail::infinity;
        }
        if (p_ == 0 || p_ == 1 || n_ == 0) {
            return k == (p_ == 1 ? n_ : I(0)) ? 0.0 : -probability::detail::infinity;
        }
        auto e = log_mass(k);
        if (k != 0 && k != n_) {
            e = xd::sum(e, xd::log(prefactor(k)));
        }
        return e.hi + e.lo;
    }

    // P(X ≤ k) = 1 − I_p(k + 1, n − k).
    constexpr double cdf(I k, approximate_t) const noexcept {
        if (k < 0) {
            return 0;
        }
        if (k >= n_ || p_ == 0) {
            return 1;
        }
        if (p_ == 1) {
            return 0;
        }
        return special_functions::detail::ibetac(static_cast<double>(k) + 1, static_cast<double>(n_ - k), p_);
    }

    // P(X > k) = I_p(k + 1, n − k).
    constexpr double ccdf(I k, approximate_t) const noexcept {
        if (k < 0) {
            return 1;
        }
        if (k >= n_ || p_ == 0) {
            return 0;
        }
        if (p_ == 1) {
            return 1;
        }
        return special_functions::detail::ibeta(static_cast<double>(k) + 1, static_cast<double>(n_ - k), p_);
    }

    // The least k with P(X ≤ k) ≥ u: an exponential search from the Cornish–Fisher estimate, then
    // bisection, F decided on the incomplete beta function in double-double.
    constexpr I quantile(double u, approximate_t) const {
        namespace fp = floating_point_arithmetic::detail;
        LEVER_PRE(u >= 0 && u <= 1);
        if (u == 0 || p_ == 0 || n_ == 0) {
            return support().lower();
        }
        if (u == 1 || p_ == 1) {
            return n_;
        }
        double const n = static_cast<double>(n_);
        double const q = 1 - p_;
        double const z = detail::normal_quantile_guess(u);
        double const m = fp::unfused_mul(n, p_);
        double guess = (m + fp::unfused_mul(z, special_functions::detail::sqrt_of(fp::unfused_mul(m, q)))) +
                       fp::unfused_mul(fp::unfused_mul(z, z) - 1.0, q - p_) / 6; // Cornish–Fisher
        guess = guess < 0 ? 0 : guess > n ? n : guess;
        auto const ge = [&](I k) { // P(X ≤ k) ≥ u
            if (k >= n_) {
                return true;
            }
            auto const [value, complement] = special_functions::detail::incomplete_beta(static_cast<double>(k) + 1, static_cast<double>(n_ - k), p_);
            return probability::detail::at_least(value, complement, u); // complement: value = 1 − I = F
        };
        return probability::detail::smallest_true(static_cast<I>(guess), I(0), n_, ge);
    }

    friend constexpr bool operator==(binomial const& a, binomial const& b) noexcept { return a.n_ == b.n_ && a.p_ == b.p_; }


    // Without lever::approximate the reference is asked for (design/decisions.md S27): refused, by a
    // deleted overload whose parameter names the rule.
    template <class... T, class skewness_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void skewness(T...) const = delete;
    template <class... T, class pmf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void pmf(T...) const = delete;
    template <class... T, class log_pmf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void log_pmf(T...) const = delete;
    template <class... T, class cdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void cdf(T...) const = delete;
    template <class... T, class ccdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void ccdf(T...) const = delete;
    template <class... T, class quantile_of_a_law_over_double_is_approximate_ask_for_lever_approximate = void>
        requires(!std::is_same_v<T, approximate_t> && ...)
    void quantile(T...) const = delete;
    // Asked with lever::approximate, a function that has its reference answers with it: the
    // guarantee only grows (S27).
    constexpr double mean(approximate_t) const { return mean(); }
    constexpr double variance(approximate_t) const { return variance(); }
    constexpr double excess_kurtosis(approximate_t) const { return excess_kurtosis(); }
    constexpr I mode(approximate_t) const { return mode(); }

private:
    friend struct probability::detail::law_access;

    constexpr bool degenerate() const noexcept { return n_ == 0 || p_ == 0 || p_ == 1; }
    constexpr probability::detail::exact_value exact_n() const { return probability::detail::exact_value::of(n_); }
    constexpr probability::detail::exact_value exact_p() const { return probability::detail::exact_value::of(p_); }
    constexpr probability::detail::exact_value exact_q() const {
        return probability::detail::exact_value::of(1) - probability::detail::exact_value::of(p_);
    }

    // The constants of the draw.
    constexpr void prepare() noexcept {
        namespace fp = floating_point_arithmetic::detail;
        mirrored_ = p_ > 0.5;
        double const pp = mirrored_ ? 1 - p_ : p_;
        double const qq = 1 - pp;
        double const n = static_cast<double>(n_);
        pp_ = pp;
        if (n_ == 0 || pp == 0) {
            return;
        }
        if (fp::unfused_mul(n, pp) < 10) {
            start_ = special_functions::detail::exp_of(fp::unfused_mul(n, special_functions::detail::log1p_of(-pp)));
            ratio_ = pp / qq;
            return;
        }
        double const spq = special_functions::detail::sqrt_of(fp::unfused_mul(fp::unfused_mul(n, pp), qq));
        b_ = 1.15 + fp::unfused_mul(2.53, spq);
        a_ = (-0.0873 + fp::unfused_mul(0.0248, b_)) + fp::unfused_mul(0.01, pp);
        c_ = fp::unfused_mul(n, pp) + 0.5;
        vr_ = 0.92 - 4.2 / b_;
        alpha_ = fp::unfused_mul(2.83 + 5.1 / b_, spq);
        lpq_ = special_functions::detail::log_of(pp / qq);
        m_ = probability::detail::xd::floor_nonnegative(fp::unfused_mul(n + 1, pp));
        h_ = lever::lgamma(m_ + 1, lever::approximate) + lever::lgamma((n - m_) + 1, lever::approximate);
    }

    // Inversion for n p' < 10, BTRS otherwise; X = n − X' when p > 1/2.
    template <class G>
    constexpr I sample(G& g, approximate_t) const {
        namespace fp = floating_point_arithmetic::detail;
        if (n_ == 0 || pp_ == 0) {
            return mirrored_ ? n_ : I(0);
        }
        double const n = static_cast<double>(n_);
        I k = 0;
        if (b_ == 0) { // inversion: P(X ≤ k) ≥ U
            double const u = random::uniform_real<double>(g);
            double term = start_;
            double cumulative = term;
            while (u > cumulative && k < n_ && term > 0) {
                term = fp::unfused_mul(fp::unfused_mul(term, ratio_), static_cast<double>(n_ - k)) / static_cast<double>(k + 1);
                ++k;
                cumulative = cumulative + term;
            }
        } else { // BTRS
            for (;;) {
                double const u = random::uniform_real<double>(g) - 0.5;
                double v = random::uniform_real<double>(g);
                double const us = 0.5 - (u < 0 ? -u : u);
                if (us == 0) {
                    continue;
                }
                double const kd = fp::unfused_mul(fp::unfused_mul(2.0, a_) / us + b_, u) + c_;
                if (!(kd >= 0) || kd >= n + 1) {
                    continue;
                }
                double const kf = probability::detail::xd::floor_nonnegative(kd);
                if (us >= 0.07 && v <= vr_) {
                    k = static_cast<I>(kf);
                    break;
                }
                v = special_functions::detail::log_of(fp::unfused_mul(v, alpha_) / (a_ / fp::unfused_mul(us, us) + b_));
                double const bound = (h_ - lever::lgamma(kf + 1, lever::approximate)) - lever::lgamma((n - kf) + 1, lever::approximate) + fp::unfused_mul(kf - m_, lpq_);
                if (v <= bound) {
                    k = static_cast<I>(kf);
                    break;
                }
            }
        }
        return mirrored_ ? static_cast<I>(n_ - k) : k;
    }

    // The exponent of the mass, in double-double: n log(1 − p) (k = 0), n log p (k = n), otherwise
    // δ(n) − δ(k) − δ(n − k) − bd0(k, np) − bd0(n − k, n(1 − p)).
    constexpr probability::detail::double_double log_mass(I k) const noexcept {
        namespace sd = probability::detail::sd;
        namespace xd = probability::detail::xd;
        auto const nn = probability::detail::exact_split(static_cast<std::uint64_t>(n_));
        if (k == 0) {
            return probability::detail::times(nn, xd::log1p_negative(-p_));
        }
        if (k == n_) {
            return probability::detail::times(nn, xd::log_precise(p_));
        }
        double const n = static_cast<double>(n_);
        double const x = static_cast<double>(k);
        double const y = static_cast<double>(n_ - k);
        auto const [q, q_error] = sd::two_sum(1.0, -p_);
        auto const np = xd::product(n, p_);
        auto const [nq1, nq1_error] = xd::product(n, q);
        auto const [nq_hi, nq_lo] = sd::fast_two_sum(nq1, nq1_error + floating_point_arithmetic::detail::unfused_mul(n, q_error));
        auto e = xd::stirling_error(n);
        e = xd::sum(e, xd::negated(xd::stirling_error(x)));
        e = xd::sum(e, xd::negated(xd::stirling_error(y)));
        e = xd::sum(e, xd::negated(xd::deviance(x, np.hi, np.lo)));
        e = xd::sum(e, xd::negated(xd::deviance(y, nq_hi, nq_lo)));
        return e;
    }

    // √(n / (2π k (n − k))), 0 < k < n.
    constexpr probability::detail::scaled prefactor(I k) const noexcept {
        namespace xd = probability::detail::xd;
        xd::scaled const r = xd::normalized(static_cast<double>(n_), 0.0) /
                             (xd::normalized(static_cast<double>(k), 0.0) * xd::normalized(static_cast<double>(n_ - k), 0.0));
        return xd::sqrt(r) * xd::normalized(probability::detail::inv_sqrt_2pi_hi, probability::detail::inv_sqrt_2pi_lo);
    }

    I n_;
    double p_;
    bool mirrored_ = false;                       // the draw: p > 1/2, X = n − X'
    double pp_ = 0, start_ = 0, ratio_ = 0;       // p'; inversion
    double a_ = 0, b_ = 0, c_ = 0, vr_ = 0, alpha_ = 0, lpq_ = 0, m_ = 0, h_ = 0; // BTRS
};

template <exact_real P, law_integer I>
class binomial<P, I> : public measure_theory::additive_extension {
public:
    using real_type = P;
    using value_type = I;
    using mass_type = P;
    using set_type = sets::interval<value_type>;
    using measure_theory::additive_extension::operator();

    struct parameters {
        I trials = 1;
        P p = P(1) / P(2);
    };

    constexpr explicit binomial(parameters q) : n_(q.trials), p_(q.p) {
        LEVER_PRE(q.trials >= 0 && !(q.p < P(0)) && !(P(1) < q.p));
    }

    constexpr I trials() const noexcept { return n_; }
    constexpr P const& p() const noexcept { return p_; }
    constexpr sets::interval<I> support() const { return sets::interval<I>(p_ == P(1) ? n_ : I(0), p_ == P(0) ? I(0) : n_); }

    constexpr P mean() const { return P(n_) * p_; }
    constexpr P variance() const { return P(n_) * p_ * P(P(1) - p_); }

    // C(n, k) p^k (1 − p)^(n − k).
    constexpr P pmf(I k) const {
        if (k < 0 || k > n_) {
            return P(0);
        }
        P const c = combinatorics::binomial<P>(static_cast<std::uint64_t>(n_), static_cast<std::uint64_t>(k));
        return c * detail::power(p_, static_cast<std::uint64_t>(k)) * detail::power(P(P(1) - p_), static_cast<std::uint64_t>(n_ - k));
    }
    constexpr P cdf(I k) const {
        if (k < 0) {
            return P(0);
        }
        if (k >= n_) {
            return P(1);
        }
        P mass = detail::power(P(P(1) - p_), static_cast<std::uint64_t>(n_)); // P(X = 0)
        P cumulative = mass;
        for (I j = 0; j < k; ++j) {
            mass = next_mass(mass, j);
            cumulative = cumulative + mass;
        }
        return cumulative;
    }
    constexpr P ccdf(I k) const { return P(1) - cdf(k); }
    constexpr I quantile(P const& u) const {
        LEVER_PRE(!(u < P(0)) && !(P(1) < u));
        if (u == P(0)) {
            return support().lower();
        }
        P cumulative(0);
        P mass = detail::power(P(P(1) - p_), static_cast<std::uint64_t>(n_)); // P(X = 0)
        for (I k = 0;; ++k) {
            cumulative = cumulative + mass;
            if (!(cumulative < u) || k == n_) {
                return k;
            }
            mass = next_mass(mass, k);
        }
    }

    constexpr measure_theory::extended_nonnegative<P> operator()(sets::interval<I> const& set) const {
        return probability::detail::interval_probability<P>(set, [this](I k) { return cdf(k); });
    }

    friend constexpr bool operator==(binomial const&, binomial const&) = default;

    // Asked with lever::approximate, an exact function answers exactly: the guarantee only grows (S27).
    constexpr P pmf(I k, approximate_t) const { return pmf(k); }
    constexpr P cdf(I k, approximate_t) const { return cdf(k); }
    constexpr P ccdf(I k, approximate_t) const { return ccdf(k); }
    constexpr I quantile(P const& u, approximate_t) const { return quantile(u); }

    // Asked with lever::approximate, a function that has its reference answers with it: the
    // guarantee only grows (S27).
    constexpr P mean(approximate_t) const { return mean(); }
    constexpr P variance(approximate_t) const { return variance(); }

private:
    friend struct probability::detail::law_access;

    // P(X = k + 1) from P(X = k): · (n − k)/(k + 1) · p/(1 − p); from 0 when p = 1 (P(X = n) = 1).
    constexpr P next_mass(P const& mass, I k) const {
        if (p_ == P(1)) {
            if (k + 1 == n_) {
                return P(1);
            }
            return P(0);
        }
        return mass * P(n_ - k) / P(k + 1) * p_ / P(P(1) - p_);
    }

    // Inversion: the least k with U < F(k), F accumulated mass by mass.
    template <class G>
    constexpr I sample(G& g) const {
        P cumulative(0);
        P mass = detail::power(P(P(1) - p_), static_cast<std::uint64_t>(n_));
        I k = 0;
        return probability::detail::invert(I(0), [&] {
            if (k == n_) {
                return P(1);
            }
            if (k > 0) {
                mass = next_mass(mass, static_cast<I>(k - 1));
            }
            cumulative = cumulative + mass;
            ++k;
            return cumulative;
        }, g);
    }

    I n_;
    P p_;
};

// The law over double by default: laws::binomial({…}).
binomial(binomial<>::parameters) -> binomial<>;

} // namespace lever::probability::laws

LEVER_FPA_PROTECTED_END
