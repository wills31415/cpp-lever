// The gamma family over double (design/decisions.md S24), rank 3: the moments correctly rounded
// against lever::rational, exceptional values and the ends of the supports, the identities between
// the laws (χ²(k) is gamma(k/2, 1/2), beta(1, 1) the uniform law, the symmetries of the beta and
// Student laws, bit for bit), the round trips through the quantiles, and the approximate draws: in the
// support, the same values at run time and in constant evaluation (R1).
#include <lever/probability.hpp>
#include <lever/rational.hpp>

#include "../support/check.hpp"

#include <bit>
#include <cstdint>

namespace {

namespace prob = lever::probability;
namespace laws = lever::probability::laws;
using lever::rational;
using lever::generators::philox4x64;

constexpr double infinity_value = lever::probability::detail::infinity;
constexpr double nan_value = lever::probability::detail::quiet_nan;

constexpr bool same(double u, double v) { return std::bit_cast<std::uint64_t>(u) == std::bit_cast<std::uint64_t>(v); }
constexpr bool is_nan(double u) { return u != u; }

// |u − v| ≤ count ulps, counted on the bit patterns (u, v > 0).
constexpr bool close(double u, double v, std::int64_t count) {
    auto const i = static_cast<std::int64_t>(std::bit_cast<std::uint64_t>(u));
    auto const j = static_cast<std::int64_t>(std::bit_cast<std::uint64_t>(v));
    return i - j <= count && j - i <= count;
}

static_assert(prob::continuous_law<laws::gamma<>> && prob::continuous_law<laws::chi_squared<>> &&
              prob::continuous_law<laws::beta<>> && prob::continuous_law<laws::student_t<>> &&
              prob::continuous_law<laws::fisher_f<>>);
static_assert(!laws::gamma<>::exact_draw && !laws::chi_squared<>::exact_draw && !laws::beta<>::exact_draw &&
              !laws::student_t<>::exact_draw && !laws::fisher_f<>::exact_draw);
static_assert(!prob::exact_law<laws::gamma<>> && !prob::exact_law<laws::beta<>>);

// Draws of each law at the outcomes of a generator: the same at run time and in constant evaluation.
struct draws {
    double gamma_large, gamma_small, chi_squared, beta_large, beta_small, student, student_small, fisher, fisher_small;
};

constexpr draws draw_at(std::uint64_t i) {
    philox4x64 g(2026);
    prob::space omega;
    prob::variable const G1(omega, laws::gamma({.shape = 2.5, .rate = 2}));
    prob::variable const G2(omega, laws::gamma({.shape = 0.3, .rate = 1}));
    prob::variable const C(omega, laws::chi_squared({.degrees_of_freedom = 3}));
    prob::variable const B1(omega, laws::beta({.alpha = 2, .beta = 5}));
    prob::variable const B2(omega, laws::beta({.alpha = 0.5, .beta = 0.25}));
    prob::variable const T1(omega, laws::student_t({.degrees_of_freedom = 5}));
    prob::variable const T2(omega, laws::student_t({.degrees_of_freedom = 0.7}));
    prob::variable const F1(omega, laws::fisher_f({.d1 = 5, .d2 = 10}));
    prob::variable const F2(omega, laws::fisher_f({.d1 = 1, .d2 = 0.5}));
    prob::outcome const w(omega, g.substream(i));
    return {G1(w), G2(w), C(w), B1(w), B2(w), T1(w), T2(w), F1(w), F2(w)};
}

constexpr bool draws_hold(std::uint64_t i, draws const& d) {
    draws const e = draw_at(i);
    return same(d.gamma_large, e.gamma_large) && same(d.gamma_small, e.gamma_small) && same(d.chi_squared, e.chi_squared) &&
           same(d.beta_large, e.beta_large) && same(d.beta_small, e.beta_small) && same(d.student, e.student) &&
           same(d.student_small, e.student_small) && same(d.fisher, e.fisher) && same(d.fisher_small, e.fisher_small);
}

constexpr draws compile_time_draws[] = {draw_at(0), draw_at(1), draw_at(2)};

constexpr bool in_supports(draws const& d) {
    return d.gamma_large >= 0 && d.gamma_small >= 0 && d.chi_squared >= 0 && d.beta_large >= 0 && d.beta_large <= 1 &&
           d.beta_small >= 0 && d.beta_small <= 1 && !is_nan(d.student) && !is_nan(d.student_small) && d.fisher >= 0 &&
           d.fisher_small >= 0;
}
static_assert(in_supports(compile_time_draws[0]) && in_supports(compile_time_draws[1]) && in_supports(compile_time_draws[2]));

// χ²(k) is gamma(k/2, 1/2): every function, bit for bit (and in constant evaluation).
constexpr bool chi_squared_is_gamma(double k, double x, double p) {
    laws::chi_squared const c({.degrees_of_freedom = k});
    laws::gamma const g({.shape = k / 2, .rate = 0.5});
    return c.as_gamma() == g && same(c.pdf(x), g.pdf(x)) && same(c.cdf(x), g.cdf(x)) && same(c.ccdf(x), g.ccdf(x)) &&
           same(c.quantile(p), g.quantile(p)) && same(c.cquantile(p), g.cquantile(p)) && same(c.entropy(), g.entropy()) &&
           same(c.mean(), g.mean()) && same(c.variance(), g.variance()) && same(c.mode(), g.mode()) &&
           same(c.excess_kurtosis(), g.excess_kurtosis());
}
static_assert(chi_squared_is_gamma(3, 2.5, 0.25));

// The Student law is symmetric: F(−t) = 1 − F(t), the density even, the quantiles opposite (p with 1 − p
// exact).
constexpr bool student_symmetric(double nu, double t, double p) {
    laws::student_t const s({.degrees_of_freedom = nu});
    return same(s.cdf(-t), s.ccdf(t)) && same(s.ccdf(-t), s.cdf(t)) && same(s.pdf(-t), s.pdf(t)) &&
           same(s.log_pdf(-t), s.log_pdf(t)) && same(s.quantile(p), -s.quantile(1 - p)) && same(s.cquantile(p), -s.quantile(p)) &&
           same(s.cquantile(1 - p), s.quantile(p));
}
// (At run time only: an inverse of the incomplete beta function exceeds Clang's default step limit.)

} // namespace

int main() {
    // The draws: the same at run time as in constant evaluation, in the support.
    for (std::uint64_t i = 0; i < 3; ++i) {
        LEVER_TEST_CHECK(draws_hold(i, compile_time_draws[i]));
    }
    for (std::uint64_t i = 3; i < 2000; ++i) {
        LEVER_TEST_CHECK(in_supports(draw_at(i)));
    }

    // The gamma law: moments against lever::rational, correctly rounded.
    for (double const shape : {0.3, 1.0, 2.5, 7.25, 1000.5}) {
        for (double const rate : {0.1, 1.0, 3.0}) {
            laws::gamma const g({.shape = shape, .rate = rate});
            rational const a(shape);
            rational const l(rate);
            LEVER_TEST_CHECK(g.mean() == static_cast<double>(a / l));
            LEVER_TEST_CHECK(g.variance() == static_cast<double>(a / (l * l)));
            LEVER_TEST_CHECK(g.mode() == (shape <= 1 ? 0.0 : static_cast<double>((a - 1) / l)));
            LEVER_TEST_CHECK(g.excess_kurtosis() == static_cast<double>(rational(6) / a));
            // P + Q = 1 within the roundings; a quantile inverts the distribution function.
            for (double const x : {0.01, 0.5, 2.0, 30.0}) {
                double const sum = g.cdf(x) + g.ccdf(x);
                LEVER_TEST_CHECK(sum > 1 - 0x1p-52 && sum < 1 + 0x1p-52);
            }
            for (double const p : {0x1p-30, 0.1, 0.5, 0.9}) {
                LEVER_TEST_CHECK(close(g.cdf(g.quantile(p)), p, 1 << 10) || shape < 1);
                LEVER_TEST_CHECK(close(g.ccdf(g.cquantile(p)), p, 1 << 10) || shape < 1);
            }
        }
    }
    // Ends and exceptional values.
    laws::gamma const g({.shape = 2.5, .rate = 2});
    LEVER_TEST_CHECK(g.cdf(0) == 0 && g.ccdf(0) == 1 && g.cdf(-1) == 0 && g.cdf(infinity_value) == 1 && g.ccdf(infinity_value) == 0);
    LEVER_TEST_CHECK(g.pdf(0) == 0 && g.pdf(-1) == 0 && g.pdf(infinity_value) == 0 && g.log_pdf(0) == -infinity_value);
    LEVER_TEST_CHECK(g.quantile(0) == 0 && g.quantile(1) == infinity_value && g.cquantile(1) == 0 && g.cquantile(0) == infinity_value);
    LEVER_TEST_CHECK(is_nan(g.pdf(nan_value)) && is_nan(g.cdf(nan_value)) && is_nan(g.ccdf(nan_value)) && is_nan(g.log_pdf(nan_value)));
    laws::gamma const below_one({.shape = 0.5, .rate = 1});
    LEVER_TEST_CHECK(below_one.pdf(0) == infinity_value && below_one.log_pdf(0) == infinity_value && below_one.mode() == 0);
    // Shape 1: the exponential law (both within their bounds of the same values).
    laws::gamma const one({.shape = 1, .rate = 3});
    laws::exponential const e({.rate = 3});
    LEVER_TEST_CHECK(one.pdf(0) == 3 && same(one.mean(), e.mean()) && same(one.variance(), e.variance()));
    for (double const x : {0x1p-40, 0.01, 0.3, 1.0, 7.5, 100.0}) {
        LEVER_TEST_CHECK(close(one.pdf(x), e.pdf(x), 1) && close(one.cdf(x), e.cdf(x), 1) && close(one.ccdf(x), e.ccdf(x), 1));
    }
    // Below 2^−1000, P(a, λx) = (λx)^a/Γ(1 + a): not 0 for a small shape (the old code computed P at
    // the rounded product, 0 below the subnormals).
    laws::gamma const small({.shape = 1e-3, .rate = 0x1p-10});
    LEVER_TEST_CHECK(small.cdf(0x1p-1070) > 0.4 && small.cdf(0x1p-1070) < 0.5);
    LEVER_TEST_CHECK(small.cdf(0x1p-1070) + small.ccdf(0x1p-1070) > 1 - 0x1p-52);

    // χ²: moments exact or correctly rounded.
    laws::chi_squared const c({.degrees_of_freedom = 3});
    LEVER_TEST_CHECK(c.mean() == 3 && c.variance() == 6 && c.mode() == 1 && c.excess_kurtosis() == 4);
    LEVER_TEST_CHECK(laws::chi_squared({.degrees_of_freedom = 1}).mode() == 0);
    LEVER_TEST_CHECK(chi_squared_is_gamma(0.5, 1e-3, 0.01) && chi_squared_is_gamma(100, 120, 0.999));

    // The beta law: moments against lever::rational.
    for (double const alpha : {0.5, 1.0, 2.0, 30.0}) {
        for (double const beta : {0.25, 1.0, 5.0, 70.0}) {
            laws::beta const b({.alpha = alpha, .beta = beta});
            rational const a(alpha);
            rational const bb(beta);
            rational const n = a + bb;
            LEVER_TEST_CHECK(b.mean() == static_cast<double>(a / n));
            LEVER_TEST_CHECK(b.variance() == static_cast<double>(a * bb / (n * n * (n + 1))));
            LEVER_TEST_CHECK(b.excess_kurtosis() ==
                             static_cast<double>(6 * ((a - bb) * (a - bb) * (n + 1) - a * bb * (n + 2)) / (a * bb * (n + 2) * (n + 3))));
            if (alpha > 1 && beta > 1) {
                LEVER_TEST_CHECK(b.mode() == static_cast<double>((a - 1) / (n - 2)));
            }
            // I_x(α, β) = 1 − I_(1−x)(β, α), bit for bit; the density reflected likewise.
            laws::beta const reflected({.alpha = beta, .beta = alpha});
            for (double const x : {0.125, 0.25, 0.5, 0.75}) {
                LEVER_TEST_CHECK(same(b.cdf(x), reflected.ccdf(1 - x)) && same(b.ccdf(x), reflected.cdf(1 - x)));
                LEVER_TEST_CHECK(same(b.pdf(x), reflected.pdf(1 - x)));
            }
            LEVER_TEST_CHECK(b.skewness() == -reflected.skewness());
        }
    }
    laws::beta const flat({.alpha = 1, .beta = 1});
    for (double const x : {0x1p-60, 0.1, 0.5, 0.75, 1 - 0x1p-53}) {
        LEVER_TEST_CHECK(flat.cdf(x) == x && flat.pdf(x) == 1 && flat.quantile(x) == x);
    }
    LEVER_TEST_CHECK(flat.entropy() < 0x1p-70 && flat.entropy() > -0x1p-70 && is_nan(flat.mode()) && flat.skewness() == 0);
    laws::beta const b({.alpha = 2, .beta = 5});
    LEVER_TEST_CHECK(b.cdf(0) == 0 && b.cdf(1) == 1 && b.ccdf(0) == 1 && b.ccdf(1) == 0 && b.pdf(0) == 0 && b.pdf(1) == 0);
    LEVER_TEST_CHECK(b.quantile(0) == 0 && b.quantile(1) == 1 && b.cquantile(0) == 1 && b.cquantile(1) == 0);
    LEVER_TEST_CHECK(laws::beta({.alpha = 1, .beta = 3}).pdf(0) == 3 && laws::beta({.alpha = 0.5, .beta = 3}).pdf(0) == infinity_value);
    LEVER_TEST_CHECK(laws::beta({.alpha = 0.5, .beta = 3}).mode() == 0 && laws::beta({.alpha = 3, .beta = 1}).mode() == 1);
    LEVER_TEST_CHECK(is_nan(b.pdf(nan_value)) && is_nan(b.cdf(nan_value)) && b.pdf(1.5) == 0 && b.log_pdf(-1) == -infinity_value);

    // Student's law: moments, symmetry, the ends.
    laws::student_t const s({.degrees_of_freedom = 5});
    LEVER_TEST_CHECK(s.mean() == 0 && s.median() == 0 && s.mode() == 0 && s.skewness() == 0);
    LEVER_TEST_CHECK(s.variance() == static_cast<double>(rational(5, 3)) && s.excess_kurtosis() == 6);
    LEVER_TEST_CHECK(is_nan(laws::student_t({.degrees_of_freedom = 1}).mean()) &&
                     laws::student_t({.degrees_of_freedom = 2}).variance() == infinity_value &&
                     is_nan(laws::student_t({.degrees_of_freedom = 2}).excess_kurtosis()) &&
                     laws::student_t({.degrees_of_freedom = 3.5}).excess_kurtosis() == infinity_value &&
                     is_nan(laws::student_t({.degrees_of_freedom = 3}).skewness()));
    LEVER_TEST_CHECK(s.cdf(0) == 0.5 && s.ccdf(0) == 0.5 && s.quantile(0.5) == 0 && s.quantile(0) == -infinity_value &&
                     s.quantile(1) == infinity_value && s.cdf(-infinity_value) == 0 && s.cdf(infinity_value) == 1);
    for (double const nu : {0.5, 1.0, 2.0, 5.0, 30.0, 1e4}) {
        for (double const t : {0x1p-30, 0.5, 1.0, 3.0, 1e10}) {
            for (double const p : {0x1p-20, 0.0625, 0.25, 0.375}) {
                LEVER_TEST_CHECK(student_symmetric(nu, t, p));
            }
        }
    }

    // Fisher's law: moments against lever::rational; 1/X has the law F(d₂, d₁), so that P(X ≤ x) =
    // P(1/X ≥ 1/x) (within the roundings of 1/x); T² of Student's law of ν has the law F(1, ν).
    for (double const d1 : {1.0, 2.0, 5.0, 30.0}) {
        for (double const d2 : {0.5, 3.0, 10.0, 200.0}) {
            laws::fisher_f const f({.d1 = d1, .d2 = d2});
            rational const m(d1);
            rational const n(d2);
            if (d2 > 2) {
                LEVER_TEST_CHECK(f.mean() == static_cast<double>(n / (n - 2)));
            }
            if (d2 > 4) {
                LEVER_TEST_CHECK(f.variance() == static_cast<double>(2 * n * n * (m + n - 2) / (m * (n - 2) * (n - 2) * (n - 4))));
            }
            if (d1 > 2) {
                LEVER_TEST_CHECK(f.mode() == static_cast<double>((m - 2) / m * n / (n + 2)));
            }
            laws::fisher_f const inverse({.d1 = d2, .d2 = d1});
            for (double const x : {0.125, 0.5, 2.0, 8.0}) { // 1/x exact
                LEVER_TEST_CHECK(close(f.cdf(x), inverse.ccdf(1 / x), 2) && close(f.ccdf(x), inverse.cdf(1 / x), 2));
            }
        }
    }
    for (double const nu : {1.0, 3.0, 12.0}) {
        laws::fisher_f const f({.d1 = 1, .d2 = nu});
        laws::student_t const t({.degrees_of_freedom = nu});
        for (double const x : {0.25, 1.0, 4.0, 16.0}) { // √x exact: P(T² > x) = 2 P(T > √x)
            double const root = x == 0.25 ? 0.5 : x == 1.0 ? 1.0 : x == 4.0 ? 2.0 : 4.0;
            LEVER_TEST_CHECK(close(f.ccdf(x), 2 * t.ccdf(root), 2));
        }
    }
    laws::fisher_f const f({.d1 = 5, .d2 = 10});
    LEVER_TEST_CHECK(f.cdf(0) == 0 && f.ccdf(0) == 1 && f.pdf(0) == 0 && f.quantile(0) == 0 && f.quantile(1) == infinity_value);
    LEVER_TEST_CHECK(laws::fisher_f({.d1 = 2, .d2 = 7}).pdf(0) == 1 && laws::fisher_f({.d1 = 1, .d2 = 7}).pdf(0) == infinity_value);
    LEVER_TEST_CHECK(laws::fisher_f({.d1 = 5, .d2 = 2}).mean() == infinity_value && is_nan(laws::fisher_f({.d1 = 5, .d2 = 2}).variance()));
    LEVER_TEST_CHECK(is_nan(f.pdf(nan_value)) && is_nan(f.cdf(nan_value)) && f.pdf(-1) == 0);
    return LEVER_TEST_RESULT();
}
