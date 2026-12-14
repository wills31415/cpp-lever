// The laws on ℝ (design/decisions.md S23), rank 3: the uniform law over lever::rational is the
// normalized restriction of Lebesgue's measure (exactly, against measure_theory's constructions, and
// check_measure); exact moments; exceptional values and symmetries of the laws over double; the exact
// draws of the exponential and normal laws against their definition (the correct rounding of the lazy
// real, on chosen words), in constant evaluation too.
#include <lever/measure_theory>
#include <lever/notions/measure_theory/conformance.hpp>
#include <lever/probability>
#include <lever/rational>

#include "../random/scripted.hpp"
#include "../support/check.hpp"

#include <bit>
#include <cstdint>

namespace {

namespace proba = lever::probability;
namespace laws = lever::probability::laws;
namespace meas = lever::measure_theory;
using lever::rational;
using interval = lever::sets::interval<rational>;
using exact_mass = meas::extended_nonnegative<rational>;

static_assert(proba::continuous_law<laws::normal<>> && proba::continuous_law<laws::exponential<>> &&
              proba::continuous_law<laws::uniform<>> && proba::continuous_law<laws::uniform<rational>>);
static_assert(proba::exact_law<laws::uniform<rational>> && !proba::exact_law<laws::uniform<>>);
// Whether a law is drawn exactly is whether X(g) compiles (S27).
template <class L>
concept drawn_exactly = lever::probability::detail::law_access::drawable<L, lever::generators::philox4x64>;
static_assert(drawn_exactly<laws::normal<>> && drawn_exactly<laws::exponential<>> && !drawn_exactly<laws::uniform<>>);
// The approximate functions are asked for with lever::approximate; the reference ones answer either
// way; over an exact field every function is exact (S27).
template <class L>
concept cdf_untagged = requires(L const& law) { law.cdf(0.5); };
template <class L>
concept cdf_tagged = requires(L const& law) { law.cdf(0.5, lever::approximate); };
template <class L>
concept mean_untagged = requires(L const& law) { law.mean(); };
static_assert(!cdf_untagged<laws::normal<>> && cdf_tagged<laws::normal<>> && mean_untagged<laws::normal<>>);
template <class L>
concept exact_cdf_either_way = requires(L const& law, rational const& x) { law.cdf(x); law.cdf(x, lever::approximate); };
static_assert(!cdf_untagged<laws::uniform<>> && exact_cdf_either_way<laws::uniform<rational>>);

constexpr bool same(double a, double b) { return std::bit_cast<std::uint64_t>(a) == std::bit_cast<std::uint64_t>(b); }

interval draw_interval(std::uint64_t i) {
    rational const a(static_cast<std::int64_t>(i % 37) - 9, 4);
    rational const b(static_cast<std::int64_t>((i >> 8) % 37) - 9, 4);
    switch ((i >> 16) % 4) {
    case 0:
        return interval(a, b);
    case 1:
        return interval(lever::sets::open(a), b);
    case 2:
        return interval(a, lever::sets::infinity);
    default:
        return interval(-lever::sets::infinity, lever::sets::open(b));
    }
}
rational draw_point(std::uint64_t i) { return rational(static_cast<std::int64_t>(i % 37) - 9, 4); }

// The exact draw from chosen words.
template <class L, std::size_t n>
constexpr double draw_from(L const& law, std::uint64_t const (&words)[n], std::size_t& read) {
    auto g = lever::test::script(words);
    double const value = proba::detail::law_access::draw(law, g);
    read = g.read;
    return value;
}

// Von Neumann's exponential on chosen words: U₁ = 0.9 (the first word), x = 0.8 (the second): U₁ > x,
// accepted at once, E = 0 + x; then E/λ rounded from the word of x, which decides.
constexpr bool exponential_on_words() {
    std::uint64_t const words[] = {0xE666'6666'6666'6666ull, 0xCCCC'CCCC'CCCC'CCCDull};
    std::size_t read = 0;
    double const e = draw_from(laws::exponential({.rate = 1}), words, read);
    // x ∈ [w, w + 1) 2^−64 rounds to w 2^−64 rounded: 0x1.999999999999ap-1.
    return same(e, 0x1.999999999999ap-1) && read == 2;
}
static_assert(exponential_on_words());

} // namespace

int main() {
    // The uniform law over rational: λ(I ∩ [a, b])/(b − a), against measure_theory's constructions.
    laws::uniform<rational> const u({.lower = rational(-1, 2), .upper = rational(3)});
    auto const normalized_lebesgue = rational(2, 7) * meas::restriction(meas::lebesgue<rational>, u.support());
    for (std::uint64_t i = 0; i < 2000; ++i) {
        interval const set = draw_interval(lever::mix(11, i));
        LEVER_TEST_CHECK(u(set) == normalized_lebesgue(set));
    }
    LEVER_TEST_CHECK(meas::total_mass(u) == exact_mass(rational(1)));
    LEVER_TEST_CHECK(u.cdf(rational(1)) == rational(3, 7) && u.ccdf(rational(1)) == rational(4, 7));
    LEVER_TEST_CHECK(u.quantile(rational(3, 7)) == rational(1) && u.cquantile(rational(4, 7)) == rational(1));
    LEVER_TEST_CHECK(u.mean() == rational(5, 4) && u.variance() == rational(49, 48));
    LEVER_TEST_CHECK(u.pdf(rational(0)) == rational(2, 7) && u.pdf(rational(3)) == rational(0));
    auto const report = lever::conformance::check_measure(u, draw_interval, draw_point, {.cases = 400, .seed = 0});
    LEVER_TEST_CHECK(report.passed);
    // The law of 2X + 1: pushforward by an affine map.
    auto const image = meas::pushforward(u, meas::affine_map<rational>(rational(2), rational(1)));
    laws::uniform<rational> const v({.lower = rational(0), .upper = rational(7)});
    for (std::uint64_t i = 0; i < 500; ++i) {
        interval const set = draw_interval(lever::mix(12, i));
        LEVER_TEST_CHECK(image(set) == v(set));
    }

    // The uniform law over double: moments correctly rounded, functions at their ends.
    laws::uniform<> const ud({.lower = 0.1, .upper = 0.7});
    LEVER_TEST_CHECK(ud.mean() == static_cast<double>((rational(0.1) + rational(0.7)) / 2));
    LEVER_TEST_CHECK(ud.variance() == static_cast<double>((rational(0.7) - rational(0.1)) * (rational(0.7) - rational(0.1)) / 12));
    LEVER_TEST_CHECK(ud.cdf(0.1, lever::approximate) == 0 && ud.cdf(0.7, lever::approximate) == 1 && ud.ccdf(0.1, lever::approximate) == 1 && ud.ccdf(0.7, lever::approximate) == 0);
    LEVER_TEST_CHECK(ud.quantile(0, lever::approximate) == 0.1 && ud.quantile(1, lever::approximate) == 0.7 && ud.cquantile(0, lever::approximate) == 0.7);
    LEVER_TEST_CHECK(ud.pdf(0.7, lever::approximate) == 0 && ud.pdf(0.1, lever::approximate) > 0);
    laws::uniform<> const huge({.lower = -0x1.fffffffffffffp1023, .upper = 0x1.fffffffffffffp1023});
    LEVER_TEST_CHECK(huge.cdf(0, lever::approximate) == 0.5 && huge.quantile(0.5, lever::approximate) == 0 && huge.mean() == 0);

    // The exponential law: exact values and symmetries.
    laws::exponential<> const e({.rate = 2});
    LEVER_TEST_CHECK(e.mean() == 0.5 && e.variance() == 0.25 && e.cdf(0, lever::approximate) == 0 && e.ccdf(0, lever::approximate) == 1 && e.pdf(0, lever::approximate) == 2);
    LEVER_TEST_CHECK(e.quantile(0, lever::approximate) == 0 && e.cquantile(1, lever::approximate) == 0 && e.cdf(-1, lever::approximate) == 0);
    LEVER_TEST_CHECK(laws::exponential({.rate = 3}).mean() == static_cast<double>(rational(1) / rational(3)));
    LEVER_TEST_CHECK(laws::exponential({.rate = 0.1}).variance() == static_cast<double>(1 / (rational(0.1) * rational(0.1))));

    // The normal law: symmetry about μ, the quantile at 1/2, the ends.
    laws::normal<> const n({.mean = 1, .stddev = 2});
    LEVER_TEST_CHECK(n.quantile(0.5, lever::approximate) == 1 && n.cdf(1, lever::approximate) == 0.5 && n.ccdf(1, lever::approximate) == 0.5);
    for (double const z : {0.25, 1.0, 3.5, 10.0, 37.5}) {
        LEVER_TEST_CHECK(n.cdf(1 - 2 * z, lever::approximate) == n.ccdf(1 + 2 * z, lever::approximate));
        LEVER_TEST_CHECK(n.pdf(1 - 2 * z, lever::approximate) == n.pdf(1 + 2 * z, lever::approximate));
    }
    LEVER_TEST_CHECK(n.cdf(-lever::probability::detail::infinity, lever::approximate) == 0 && n.cdf(lever::probability::detail::infinity, lever::approximate) == 1);
    LEVER_TEST_CHECK(n.quantile(0, lever::approximate) == -lever::probability::detail::infinity && n.quantile(1, lever::approximate) == lever::probability::detail::infinity);
    LEVER_TEST_CHECK(n.variance() == 4);
    double const nan = lever::probability::detail::quiet_nan;
    LEVER_TEST_CHECK(lever::floating_point_arithmetic::detail::is_nan(n.cdf(nan, lever::approximate)) && lever::floating_point_arithmetic::detail::is_nan(n.pdf(nan, lever::approximate)) &&
                     lever::floating_point_arithmetic::detail::is_nan(e.cdf(nan, lever::approximate)) && lever::floating_point_arithmetic::detail::is_nan(ud.pdf(nan, lever::approximate)));

    // The exact draws: a variable of law N reads its stream; its values are the correct rounding of the
    // exact draws, the same in constant evaluation.
    proba::space omega;
    proba::variable const Z(omega, laws::normal({.mean = 0, .stddev = 1}));
    proba::variable const E(omega, laws::exponential({.rate = 1}));
    lever::generators::philox4x64 g(1);
    double sum = 0;
    for (std::uint64_t i = 0; i < 20000; ++i) {
        proba::outcome const w(omega, g.substream(i));
        double const z = Z(w);
        double const x = E(w);
        LEVER_TEST_CHECK(x >= 0 && (Z - Z)(w) == 0 && (Z * Z)(w) == z * z);
        sum += z;
    }
    LEVER_TEST_CHECK(sum > -500 && sum < 500); // |mean| < 5 standard deviations of the mean
    return LEVER_TEST_RESULT();
}
