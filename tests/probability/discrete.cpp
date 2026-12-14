// The laws on ℤ (design/decisions.md S23), rank 3: exact properties over lever::rational (masses sum
// to 1, the distribution function is the sum of the masses, quantiles invert it, the moments are
// those of the masses), the measure view (check_measure, the probability of intervals, the
// constructions of measure_theory), and the laws over double against the exact ones (the correctly
// rounded functions bit for bit).
#include <lever/measure_theory>
#include <lever/notions/measure_theory/conformance.hpp>
#include <lever/probability>
#include <lever/rational>

#include "../support/check.hpp"

#include <cstdint>

namespace {

namespace proba = lever::probability;
namespace laws = lever::probability::laws;
namespace meas = lever::measure_theory;
using lever::rational;
using interval = lever::sets::interval<std::int64_t>;
using exact_mass = meas::extended_nonnegative<rational>;

static_assert(proba::discrete_law<laws::binomial<>>);
static_assert(proba::discrete_law<laws::binomial<rational>>);
static_assert(proba::exact_law<laws::binomial<rational>>);
static_assert(proba::exact_law<laws::geometric<rational>>);
static_assert(proba::exact_law<laws::bernoulli<rational>>);
static_assert(proba::exact_law<laws::discrete_uniform<rational>>);
static_assert(!proba::exact_law<laws::binomial<>>);
static_assert(!meas::measure<laws::geometric<>>);
// Whether a law is drawn exactly is whether X(g) compiles (S27).
template <class L>
concept drawn_exactly = lever::probability::detail::law_access::drawable<L, lever::generators::philox4x64>;
static_assert(drawn_exactly<laws::bernoulli<>> && drawn_exactly<laws::discrete_uniform<>> && !drawn_exactly<laws::binomial<>> &&
              !drawn_exactly<laws::geometric<>>);
static_assert(drawn_exactly<laws::binomial<rational>> && drawn_exactly<laws::geometric<rational>>);
// A law is not drawn: only its variables are.
template <class L>
concept drawable_by_users = requires(L const& law, lever::generators::philox4x64& g) { law.sample(g); };
static_assert(!drawable_by_users<laws::binomial<>> && !drawable_by_users<laws::bernoulli<rational>>);

// Σ pmf over the support, F(k) = Σ_{j ≤ k} pmf(j), ccdf = 1 − F, the quantile inverts F.
template <class L>
void check_exact_law(L const& law, std::int64_t last) {
    rational sum(0);
    rational first_moment(0);
    rational second_moment(0);
    for (std::int64_t k = law.support().lower(); k <= last; ++k) {
        rational const m = law.pmf(k);
        sum += m;
        first_moment += rational(k) * m;
        second_moment += rational(k) * rational(k) * m;
        LEVER_TEST_CHECK(law.cdf(k) == sum);
        LEVER_TEST_CHECK(law.ccdf(k) == rational(1) - sum);
        LEVER_TEST_CHECK(law(interval(k, k)) == exact_mass(m));
        LEVER_TEST_CHECK(law(interval(-lever::sets::infinity, k)) == exact_mass(sum));
        if (m != rational(0)) {
            LEVER_TEST_CHECK(law.quantile(law.cdf(k)) == k);
        }
    }
    LEVER_TEST_CHECK(law.pmf(law.support().lower() - 1) == rational(0));
    LEVER_TEST_CHECK(law.cdf(law.support().lower() - 1) == rational(0));
    if (law.support().bounded_above()) {
        LEVER_TEST_CHECK(sum == rational(1));
        LEVER_TEST_CHECK(law.mean() == first_moment);
        LEVER_TEST_CHECK(law.variance() == second_moment - first_moment * first_moment);
    }
    LEVER_TEST_CHECK(meas::total_mass(law) == exact_mass(rational(1)));
}

// Intervals and points of ℤ for check_measure: bounds in [−4, 40], some unbounded, some open.
interval draw_interval(std::uint64_t i) {
    auto const a = static_cast<std::int64_t>(i % 45) - 4;
    auto const b = static_cast<std::int64_t>((i >> 8) % 45) - 4;
    switch ((i >> 16) % 5) {
    case 0:
        return interval(a, b);
    case 1:
        return interval(lever::sets::open(a), b);
    case 2:
        return interval(a, lever::sets::infinity);
    case 3:
        return interval(-lever::sets::infinity, b);
    default:
        return interval(lever::sets::open(a), lever::sets::open(b));
    }
}
std::int64_t draw_point(std::uint64_t i) { return static_cast<std::int64_t>(i % 45) - 4; }

template <class L>
void check_measure_of(L const& law) {
    auto const report = lever::conformance::check_measure(law, draw_interval, draw_point, {.cases = 300, .seed = 0});
    LEVER_TEST_CHECK(report.passed);
}

} // namespace

int main() {
    laws::binomial<rational> const b({.trials = 10, .p = rational(1, 3)});
    LEVER_TEST_CHECK(b.pmf(3) == rational(15360, 59049));
    check_exact_law(b, 10);
    check_exact_law(laws::binomial<rational>({.trials = 7, .p = rational(0)}), 7);
    check_exact_law(laws::binomial<rational>({.trials = 7, .p = rational(1)}), 7);
    check_exact_law(laws::binomial<rational>({.trials = 0, .p = rational(2, 5)}), 0);
    check_exact_law(laws::discrete_uniform<rational>({.lower = -3, .upper = 4}), 4);
    check_exact_law(laws::bernoulli<rational>({.p = rational(2, 7)}), 1);
    check_exact_law(laws::bernoulli<rational>({.p = rational(0)}), 1);
    laws::geometric<rational> const g({.p = rational(1, 6)});
    check_exact_law(g, 30);
    LEVER_TEST_CHECK(g(interval(31, lever::sets::infinity)) == exact_mass(lever::pow(rational(5, 6), 31)));
    LEVER_TEST_CHECK(g.mean() == rational(5));
    LEVER_TEST_CHECK(g.variance() == rational(30));
    LEVER_TEST_CHECK(g.quantile(rational(1, 2)) == 3);  // F(3) = 1 − (5/6)⁴ = 671/1296 ≥ 1/2 > F(2)
    LEVER_TEST_CHECK(b.quantile(rational(0)) == 0);
    LEVER_TEST_CHECK(b.quantile(rational(1)) == 10);
    LEVER_TEST_CHECK(laws::discrete_uniform<rational>({.lower = 1, .upper = 6}).median() == 3);

    check_measure_of(b);
    check_measure_of(g);
    check_measure_of(laws::discrete_uniform<rational>({.lower = -2, .upper = 30}));
    check_measure_of(laws::bernoulli<rational>({.p = rational(1, 4)}));

    // The constructions of measure_theory: the mixture ½ B + ½ G is a measure of mass 1, its masses
    // the averages.
    auto const mixture = rational(1, 2) * b + rational(1, 2) * g;
    LEVER_TEST_CHECK(meas::total_mass(mixture) == exact_mass(rational(1)));
    LEVER_TEST_CHECK(mixture(interval(3, 3)) == exact_mass(rational(1, 2) * (b.pmf(3) + g.pmf(3))));
    check_measure_of(mixture);

    // Over double: the correctly rounded functions are the rounding of the exact ones.
    for (double const p : {0.3, 0.5, 0x1p-30, 1 - 0x1p-40, 0.1}) {
        laws::binomial<> const bd({.trials = 37, .p = p});
        laws::binomial<rational> const be({.trials = 37, .p = rational(p)});
        LEVER_TEST_CHECK(bd.mean() == static_cast<double>(be.mean()));
        LEVER_TEST_CHECK(bd.variance() == static_cast<double>(be.variance()));
        laws::geometric<> const gd({.p = p});
        laws::geometric<rational> const ge({.p = rational(p)});
        LEVER_TEST_CHECK(gd.mean() == static_cast<double>(ge.mean()));
        LEVER_TEST_CHECK(gd.variance() == static_cast<double>(ge.variance()));
        laws::bernoulli<> const bern({.p = p});
        laws::bernoulli<rational> const berne({.p = rational(p)});
        LEVER_TEST_CHECK(bern.variance() == static_cast<double>(berne.variance()));
        for (std::int64_t k = -1; k <= 2; ++k) {
            LEVER_TEST_CHECK(bern.pmf(k) == static_cast<double>(berne.pmf(k)));
            LEVER_TEST_CHECK(bern.cdf(k) == static_cast<double>(berne.cdf(k)));
            LEVER_TEST_CHECK(bern.ccdf(k) == static_cast<double>(berne.ccdf(k)));
        }
        for (double const u : {0.0, 0.25, 0.5, 1 - p, 0.75, 1.0}) {
            LEVER_TEST_CHECK(bern.quantile(u) == berne.quantile(rational(u)));
        }
    }
    laws::discrete_uniform<> const die({.lower = 1, .upper = 6});
    LEVER_TEST_CHECK(die.mean() == 3.5);
    LEVER_TEST_CHECK(die.variance() == static_cast<double>(rational(35, 12)));
    LEVER_TEST_CHECK(die.median() == 3);
    for (double const u : {0.0, 0x1p-60, 1.0 / 6, 0.5, 0.75, 1 - 0x1p-53, 1.0}) {
        LEVER_TEST_CHECK(die.quantile(u) == laws::discrete_uniform<rational>({.lower = 1, .upper = 6}).quantile(rational(u)));
    }
    // The widest law: 2^64 values.
    laws::discrete_uniform<> const wide({.lower = INT64_MIN, .upper = INT64_MAX});
    LEVER_TEST_CHECK(wide.quantile(0.5) == -1);
    LEVER_TEST_CHECK(wide.pmf(0, lever::approximate) == 0x1p-64);
    LEVER_TEST_CHECK(wide.mean() == -0.5);

    // Constant evaluation.
    static_assert(laws::binomial<>({.trials = 10, .p = 0.25}).mean() == 2.5);
    static_assert(laws::discrete_uniform<>({.lower = 0, .upper = 3}).quantile(0.5) == 1);
    static_assert(laws::geometric<>({.p = 0.5}).quantile(0.75, lever::approximate) == 1);
    return LEVER_TEST_RESULT();
}
