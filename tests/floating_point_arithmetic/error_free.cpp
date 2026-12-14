// Error-free transformations: two_sum, fast_two_sum and two_product in binary32 and binary64,
// against the reference vectors (tools/references/fpa.py: rank 1), in constant evaluation (Dekker's
// product) and at run time (the hardware fma where there is one); and their defining property,
// a ∘ b = rounded + error exactly, checked by the long accumulator (an exact sum in integers) on
// random operands (rank 3).
#include <lever/notions/core/mix.hpp>
#include <lever/floating_point_arithmetic>
#include <lever/notions/floating_point_arithmetic/accumulator.hpp>

#include "../support/check.hpp"
#include "bits.hpp"
#include "vectors.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <utility>

namespace {

namespace fpa = lever::floating_point_arithmetic;
namespace vectors = lever::test::fpa_vectors;
using fpa::detail::long_accumulator;
using lever::test::from_bits;
using lever::test::matches;

static_assert([] {
    auto const [s, e] = fpa::two_sum(1.0, 0x1p-60);
    return s == 1.0 && e == 0x1p-60;
}());
static_assert([] {
    auto const [p, e] = fpa::two_product(1 + 0x1p-30, 1 + 0x1p-30);
    return p == 1 + 0x1p-29 && e == 0x1p-60;
}());
static_assert([] {
    auto const [p, e] = fpa::two_product(1 + 0x1p-12f, 1 + 0x1p-12f);
    return p == 1 + 0x1p-11f && e == 0x1p-24f;
}());
static_assert([] {
    auto const [p, e] = fpa::two_product(0x1.8p1000, 1 + 0x1p-52); // a factor beyond 2^995
    return p == 0x1.8p1000 * (1 + 0x1p-52) && e == -0x1p947;       // 1.5 + 2⁻⁵² + 2⁻⁵³: a tie, to even
}());
static_assert(fpa::unfused_mul(3.0, 0.5) == 1.5);

// Wide contracts are noexcept; narrow ones are not (Lakos rule, charter §4.4).
static_assert(noexcept(fpa::two_sum(1.0, 2.0)) && noexcept(fpa::unfused_mul(1.0f, 2.0f)));
static_assert(!noexcept(fpa::fast_two_sum(2.0, 1.0)) && !noexcept(fpa::two_product(1.0, 2.0)));

template <class U, std::size_t n>
constexpr bool sums_hold(vectors::error_free_case<U> const (&cases)[n], std::size_t from = 0, std::size_t to = n) {
    for (std::size_t k = from; k < to && k < n; ++k) {
        auto const& c = cases[k];
        auto const a = from_bits(c.a), b = from_bits(c.b);
        auto const [s, e] = fpa::two_sum(a, b);
        auto const [s2, e2] = fpa::two_sum(b, a);
        if (!matches(s, c.rounded) || !matches(e, c.error) || !matches(s2, c.rounded) || !matches(e2, c.error)) {
            return false;
        }
        // fast_two_sum, where its precondition holds: the same result.
        auto const [s3, e3] = fpa::detail::magnitude(a) >= fpa::detail::magnitude(b) ? fpa::fast_two_sum(a, b)
                                                                                     : fpa::fast_two_sum(b, a);
        if (!matches(s3, c.rounded) || !matches(e3, c.error)) {
            return false;
        }
    }
    return true;
}

template <class U, std::size_t n>
constexpr bool products_hold(vectors::error_free_case<U> const (&cases)[n], std::size_t from = 0, std::size_t to = n) {
    for (std::size_t k = from; k < to && k < n; ++k) {
        auto const& c = cases[k];
        auto const [p, e] = fpa::two_product(from_bits(c.a), from_bits(c.b));
        auto const [p2, e2] = fpa::two_product(from_bits(c.b), from_bits(c.a));
        if (!matches(p, c.rounded) || !matches(e, c.error) || !matches(p2, c.rounded) || !matches(e2, c.error)) {
            return false;
        }
    }
    return true;
}

// In constant evaluation (Dekker's product) by chunks: each variable is a constant evaluation of its
// own, and compilers bound the steps of one.
constexpr std::size_t chunk = 10;
template <std::size_t k>
constexpr bool error_free_chunk =
    sums_hold(vectors::two_sum64, k * chunk, (k + 1) * chunk) && sums_hold(vectors::two_sum32, k * chunk, (k + 1) * chunk) &&
    products_hold(vectors::two_product64, k * chunk, (k + 1) * chunk) &&
    products_hold(vectors::two_product32, k * chunk, (k + 1) * chunk);
template <std::size_t... k>
constexpr bool every_chunk(std::index_sequence<k...>) {
    return (error_free_chunk<k> && ...);
}
static_assert(std::size(vectors::two_sum64) == std::size(vectors::two_product32));
static_assert(every_chunk(std::make_index_sequence<(std::size(vectors::two_sum64) + chunk - 1) / chunk>{}));

// A finite binary64 of exponent in [lo, hi], from a 64-bit word.
double random_double(std::uint64_t seed, std::uint64_t& index, int lo, int hi) {
    std::uint64_t const b = lever::mix(seed, index++);
    int const e = lo + static_cast<int>(b % static_cast<std::uint64_t>(hi - lo + 1));
    double const m = 1 + static_cast<double>(lever::mix(seed, index++) >> 12) * 0x1p-52; // exact
    return std::ldexp((b >> 63) != 0 ? -m : m, e);
}

// The exact sum of the terms is zero: an integer computation, no floating-point operation.
template <class... X>
int exact_sign(X... terms) {
    long_accumulator s;
    (s.add(terms), ...);
    return s.sign();
}

} // namespace

int main() {
    LEVER_TEST_CHECK(sums_hold(vectors::two_sum64) && sums_hold(vectors::two_sum32));
    LEVER_TEST_CHECK(products_hold(vectors::two_product64) && products_hold(vectors::two_product32));

    std::uint64_t index = 0;
    for (int i = 0; i < 300000; ++i) {
        double const a = random_double(66, index, -500, 500), b = random_double(66, index, -500, 500);
        auto const [s, e] = fpa::two_sum(a, b);
        LEVER_TEST_CHECK(exact_sign(a, b, -s, -e) == 0);
        if (std::fabs(a) >= std::fabs(b)) {
            auto const [s2, e2] = fpa::fast_two_sum(a, b);
            LEVER_TEST_CHECK(lever::test::same(s2, s) && lever::test::same(e2, e));
        }
        // Products: exponents of sum ≥ −969, large factors included.
        double const c = random_double(66, index, -480, 1000);
        int const top = 1021 - fpa::exponent(c);
        double const d = random_double(66, index, -480, top > 1000 ? 1000 : top);
        if (fpa::exponent(c) + fpa::exponent(d) >= -969 && std::isfinite(fpa::unfused_mul(c, d))) {
            auto const [p, f] = fpa::two_product(c, d);
            long_accumulator u;
            u.add_product(c, d);
            u.add(-p);
            u.add(-f);
            LEVER_TEST_CHECK(u.sign() == 0);
        }
        float const x = static_cast<float>(random_double(66, index, -40, 40));
        float const y = static_cast<float>(random_double(66, index, -40, 40));
        auto const [pf, ef] = fpa::two_product(x, y);
        long_accumulator w;
        w.add_product(static_cast<double>(x), static_cast<double>(y));
        w.add(-static_cast<double>(pf));
        w.add(-static_cast<double>(ef));
        LEVER_TEST_CHECK(w.sign() == 0);
        auto const [sf, sef] = fpa::two_sum(x, y);
        LEVER_TEST_CHECK(exact_sign(static_cast<double>(x), static_cast<double>(y), -static_cast<double>(sf),
                                    -static_cast<double>(sef)) == 0);
    }
    return LEVER_TEST_RESULT();
}
