// Correctly rounded sums: against the reference vectors (tools/references/fpa.py: the exact sum
// rounded in the four directions, rank 1), in constant evaluation and at run time; then, on random
// sequences of up to 20000 terms, the defining properties checked by the long accumulator (the
// directed results bracket the exact sum, as neighbours), the large accumulator (beyond 16384
// terms) and the path of ranges of unknown size giving the same bits, and the order of the terms
// not mattering (rank 3).
#include <lever/notions/core/mix.hpp>
#include <lever/floating_point_arithmetic>
#include <lever/notions/floating_point_arithmetic/accumulator.hpp>

#include "../support/check.hpp"
#include "bits.hpp"
#include "vectors.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <limits>
#include <ranges>
#include <span>
#include <utility>
#include <vector>

namespace {

namespace fpa = lever::floating_point_arithmetic;
namespace vectors = lever::test::fpa_vectors;
using fpa::detail::long_accumulator;
using lever::test::from_bits;
using lever::test::matches;
using lever::test::same;

static_assert(fpa::sum({1e100, 1.0, -1e100}) == 1.0);
static_assert(fpa::sum(std::array{1e100, 1.0, -1e100}) == 1.0);
static_assert(fpa::sum({1.0, 0x1p-60}, fpa::toward_positive) == 1 + 0x1p-52);
static_assert(fpa::sum({1.0f, 0x1p-40f}, fpa::toward_negative) == 1.0f);
static_assert(fpa::sum(std::array<double, 0>{}) == 0.0);
template <class R>
concept summable = requires(R r) { fpa::sum(r); };
static_assert(summable<std::vector<float>> && summable<std::span<double const>> && summable<double const (&)[2]>);
static_assert(!summable<std::array<int, 2>> && !summable<std::vector<long double>> && !summable<double>);

template <class U, std::size_t n>
constexpr bool vectors_hold(vectors::sum_case<U> const (&cases)[n], std::size_t from = 0, std::size_t to = n) {
    for (std::size_t k = from; k < to && k < n; ++k) {
        auto const& c = cases[k];
        using T = lever::test::float_of<U>;
        std::array<T, 16> terms{};
        bool finite = true;
        for (std::size_t i = 0; i < c.count; ++i) {
            terms[i] = from_bits(c.terms[i]);
            finite = finite && fpa::detail::is_finite(terms[i]);
        }
        if (std::is_constant_evaluated() && (!finite || !fpa::detail::is_finite(from_bits(c.sum[0])))) {
            continue; // constant evaluation refuses infinities and NaN (GCC)
        }
        std::span<T const> const view(terms.data(), c.count);
        if (!matches(fpa::sum(view), c.sum[0]) || !matches(fpa::sum(view, fpa::toward_zero), c.sum[1]) ||
            !matches(fpa::sum(view, fpa::toward_positive), c.sum[2]) ||
            !matches(fpa::sum(view, fpa::toward_negative), c.sum[3])) {
            return false;
        }
    }
    return true;
}

// In constant evaluation by chunks of two cases: each variable is a constant evaluation of its own,
// and compilers bound the steps of one.
template <std::size_t k>
constexpr bool sum_chunk = vectors_hold(vectors::sum64, 2 * k, 2 * k + 2) && vectors_hold(vectors::sum32, 2 * k, 2 * k + 2);
template <std::size_t... k>
constexpr bool every_chunk(std::index_sequence<k...>) {
    return (sum_chunk<k> && ...);
}
static_assert(std::size(vectors::sum64) == std::size(vectors::sum32));
static_assert(every_chunk(std::make_index_sequence<(std::size(vectors::sum64) + 1) / 2>{}));

// The sign of (exact sum of v) − r.
int gap(std::vector<double> const& v, double r) {
    long_accumulator s;
    for (double const x : v) {
        s.add(x);
    }
    s.add(-r);
    return s.sign();
}

} // namespace

int main() {
    LEVER_TEST_CHECK(vectors_hold(vectors::sum64) && vectors_hold(vectors::sum32));

    std::uint64_t index = 0;
    for (int const n : {1, 2, 3, 10, 100, 1000, 20000}) {
        for (int trial = 0; trial < (n > 1000 ? 3 : 200); ++trial) {
            std::vector<double> v(static_cast<std::size_t>(n));
            for (double& x : v) {
                double const m = static_cast<double>(static_cast<std::int64_t>(lever::mix(52, index++))) * 0x1p-63;
                x = std::ldexp(m, static_cast<int>(lever::mix(52, index++) % 200) - 100);
            }
            if (trial % 3 == 0) {
                v.push_back(-fpa::sum(v)); // an almost zero sum
            }
            double const up = fpa::sum(v, fpa::toward_positive), down = fpa::sum(v, fpa::toward_negative);
            double const near = fpa::sum(v), zero = fpa::sum(v, fpa::toward_zero);
            LEVER_TEST_CHECK(gap(v, up) <= 0 && gap(v, down) >= 0);
            LEVER_TEST_CHECK(up == down ? gap(v, up) == 0
                                        : (fpa::successor(down) == up && gap(v, up) < 0 && gap(v, down) > 0));
            LEVER_TEST_CHECK(near == up || near == down);
            LEVER_TEST_CHECK(zero == (down >= 0 ? down : up) || (down < 0 && up > 0));
            // The path of unknown size (small accumulator only): the same bits.
            auto unsized = v | std::views::filter([](double) { return true; });
            LEVER_TEST_CHECK(same(fpa::sum(unsized), near) && same(fpa::sum(unsized, fpa::toward_negative), down));
            // Another order: the same bits.
            std::vector<double> const reversed(v.rbegin(), v.rend());
            LEVER_TEST_CHECK(same(fpa::sum(reversed), near) && same(fpa::sum(reversed, fpa::toward_zero), zero));
        }
    }
    // Signed zeros, special values, the empty sum.
    double const infinity = std::numeric_limits<double>::infinity();
    LEVER_TEST_CHECK(same(fpa::sum(std::vector<double>{}), 0.0));
    LEVER_TEST_CHECK(same(fpa::sum({1.0, -1.0}, fpa::toward_negative), -0.0) && same(fpa::sum({1.0, -1.0}), 0.0));
    LEVER_TEST_CHECK(same(fpa::sum({0.0, 0.0}, fpa::toward_negative), 0.0) && same(fpa::sum({-0.0, -0.0}), -0.0));
    LEVER_TEST_CHECK(fpa::sum({infinity, 1.0}, fpa::toward_negative) == infinity && std::isnan(fpa::sum({infinity, -infinity})));
    double const big = std::numeric_limits<double>::max();
    LEVER_TEST_CHECK(fpa::sum({big, big}) == infinity && fpa::sum({big, big}, fpa::toward_zero) == big);
    // Float terms, a long sequence (the large accumulator), and its result in binary32.
    std::vector<float> f(20000, 0.1f);
    f.push_back(-2000.0f);
    long_accumulator exact;
    for (float const x : f) {
        exact.add(static_cast<double>(x));
    }
    LEVER_TEST_CHECK(same(fpa::sum(f), exact.rounded<float>()));
    return LEVER_TEST_RESULT();
}
