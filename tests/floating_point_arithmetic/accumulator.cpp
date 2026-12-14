// The long accumulators: the exact sum of binary64 values and products, rounded once. Independent
// references: lever::integer (exact sums of integers brought to a common scale, then its correctly
// rounded conversion to binary64, design/decisions.md S6), limit cases of IEEE 754, independence of
// the order and of a split into merged accumulators, the large accumulator giving the same bits,
// and constant evaluation.
#include <lever/notions/core/mix.hpp>
#include <lever/notions/floating_point_arithmetic/accumulator.hpp>
#include <lever/integer>

#include "../support/check.hpp"
#include "bits.hpp"

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

namespace {

using lever::floating_point_arithmetic::detail::large_long_accumulator;
using lever::floating_point_arithmetic::detail::long_accumulator;
using lever::test::same;

template <class T = double, class... X>
constexpr T exact_sum(X... x) {
    long_accumulator s;
    (s.add(x), ...);
    return s.template rounded<T>();
}

static_assert(exact_sum(1e308, 1.0, -1e308) == 1.0 && exact_sum(0.1, 0.2, -0.3) == 0x1p-55);
static_assert(exact_sum(0x1p-1074, 0x1p-1074) == 0x1p-1073);
static_assert([] {
    long_accumulator s;
    s.add_product(0x1p1000, 0x1p1000);
    s.add_product(-0x1p1000, 0x1p1000);
    s.add(3.0);
    return s.rounded() == 3.0;
}());

struct stream {
    std::uint64_t seed, index = 0;
    std::uint64_t operator()() { return lever::mix(seed, index++); }
};

// Signed integers of at most 60 bits, brought to the scale 2^e: their exact sum is an integer, and
// its conversion to binary64 is correctly rounded.
void against_integers() {
    stream g{52};
    for (int c = 0; c < 20000; ++c) {
        int const n = 1 + static_cast<int>(g() % 40);
        int const e = static_cast<int>(g() % 200) - 100;
        lever::integer total(0);
        long_accumulator s;
        for (int k = 0; k < n; ++k) {
            auto const v = static_cast<std::int64_t>(g() >> (4 + g() % 50)) * ((g() & 1) != 0 ? 1 : -1);
            double const rounded = static_cast<double>(v); // the term actually added: v rounded to 53 bits
            total += lever::integer(rounded);
            s.add(std::ldexp(rounded, e));
        }
        double const want = std::ldexp(static_cast<double>(total), e);
        LEVER_TEST_CHECK(same(s.rounded(), want == 0 ? 0.0 : want));
    }
}

// Products a·b for a, b integers of at most 26 bits, exact in binary64.
void products() {
    stream g{7};
    for (int c = 0; c < 20000; ++c) {
        lever::integer total(0);
        long_accumulator s;
        for (int k = 0; k < 16; ++k) {
            auto const a = static_cast<std::int64_t>(g() % (1 << 26)) - (1 << 25);
            auto const b = static_cast<std::int64_t>(g() % (1 << 26)) - (1 << 25);
            total += lever::integer(a) * lever::integer(b);
            s.add_product(std::ldexp(static_cast<double>(a), -40), std::ldexp(static_cast<double>(b), 30));
        }
        LEVER_TEST_CHECK(same(s.rounded(), std::ldexp(static_cast<double>(total), -10)));
    }
    // A product below the least subnormal, made visible by no other term: +0.
    long_accumulator u;
    u.add_product(0x1p-1074, 0x1p-1074);
    LEVER_TEST_CHECK(same(u.rounded(), 0.0));
    LEVER_TEST_CHECK(u.sign() == 1);
}

void special_values() {
    double const infinity = std::numeric_limits<double>::infinity();
    LEVER_TEST_CHECK(exact_sum(1.0, 0x1p-53) == 1.0 && exact_sum(1.0, 0x1p-53, 0x1p-200) == 1.0 + 0x1p-52); // even, then sticky
    LEVER_TEST_CHECK(exact_sum(0x1.fffffffffffffp1023, 0x1p970) == infinity);             // overflow by rounding
    LEVER_TEST_CHECK(exact_sum(0x1.fffffffffffffp1023, 0x1p969) == 0x1.fffffffffffffp1023); // below the midpoint
    LEVER_TEST_CHECK(std::isnan(exact_sum(infinity, -infinity)) && exact_sum(infinity, 1.0, -1e308) == infinity);
    LEVER_TEST_CHECK(std::isnan(exact_sum(std::numeric_limits<double>::quiet_NaN(), 1.0)));
    LEVER_TEST_CHECK(same(exact_sum(-0.0, -0.0), -0.0) && same(exact_sum(-0.0, 0.0), 0.0) && same(exact_sum(1.0, -1.0), 0.0));
    LEVER_TEST_CHECK(same(long_accumulator{}.rounded(), 0.0));
    long_accumulator p;
    p.add_product(infinity, 0.0);
    LEVER_TEST_CHECK(std::isnan(p.rounded()));
    long_accumulator q;
    q.add_product(-infinity, 2.0);
    LEVER_TEST_CHECK(q.rounded() == -infinity);
    // To binary32: a single rounding (no double rounding through binary64).
    LEVER_TEST_CHECK(exact_sum<float>(1.0, 0x1p-24, 0x1p-60) == 1.0f + 0x1p-23f);
    LEVER_TEST_CHECK(exact_sum<float>(0x1p-149, 0x1p-151) == 0x1p-149f &&
                     exact_sum<float>(3e38, 3e38) == std::numeric_limits<float>::infinity());
}

// The result depends neither on the order nor on a split into merged accumulators.
void order_independent() {
    stream g{11};
    for (int c = 0; c < 500; ++c) {
        std::vector<double> x(1 + g() % 300);
        for (double& v : x) {
            double const u = static_cast<double>(static_cast<std::int64_t>(g())) * 0x1p-63;
            v = std::ldexp(u, static_cast<int>(g() % 120) - 60);
        }
        long_accumulator forward, backward, left, right;
        for (double const v : x) {
            forward.add(v);
        }
        for (auto it = x.rbegin(); it != x.rend(); ++it) {
            backward.add(*it);
        }
        for (std::size_t k = 0; k < x.size(); ++k) {
            (k % 3 == 0 ? left : right).add(x[k]);
        }
        left.add(right);
        LEVER_TEST_CHECK(same(forward.rounded(), backward.rounded()) && same(forward.rounded(), left.rounded()));
    }
}

// The large accumulator gives the bits of the small one, bins flushed on the way included (more
// than 2^11 terms of one exponent), special values and signed zeros.
void large_matches_small() {
    stream g{71};
    auto uniform = [&] { return static_cast<double>(static_cast<std::int64_t>(g())) * 0x1p-63; };
    for (int c = 0; c < 40; ++c) {
        std::size_t const n = 1 + g() % 20000;
        long_accumulator small;
        auto const large = std::make_unique<large_long_accumulator>();
        for (std::size_t k = 0; k < n; ++k) {
            int const span = c % 2 == 0 ? 4 : 2000, shift = c % 2 == 0 ? 2 : 1050;
            double x = std::ldexp(uniform(), static_cast<int>(g() % static_cast<std::uint64_t>(span)) - shift);
            if (g() % 997 == 0) {
                x = std::bit_cast<double>(g() & 0x800f'ffff'ffff'ffffu); // a subnormal or a signed zero
            }
            small.add(x);
            large->add(x);
        }
        LEVER_TEST_CHECK(same(small.rounded(), large->rounded()) &&
                         same(small.rounded<float>(), large->rounded<float>()));
    }
    // Products: the same bits, near the bounds (integer path) as far from them (two_product).
    for (int c = 0; c < 40; ++c) {
        long_accumulator small;
        auto const large = std::make_unique<large_long_accumulator>();
        int const span = c % 2 == 0 ? 40 : 1000;
        for (int k = 0; k < 5000; ++k) {
            double const a = std::ldexp(uniform(), static_cast<int>(g() % static_cast<std::uint64_t>(span)) - span / 2);
            double const b = std::ldexp(uniform(), static_cast<int>(g() % static_cast<std::uint64_t>(span)) - span / 2);
            small.add_product(a, b);
            large->add_product(a, b);
        }
        LEVER_TEST_CHECK(same(small.rounded(), large->rounded()));
    }
    auto const z = std::make_unique<large_long_accumulator>();
    z->add(-0.0);
    LEVER_TEST_CHECK(same(z->rounded(), -0.0));
    z->add(std::numeric_limits<double>::infinity());
    LEVER_TEST_CHECK(z->rounded() == std::numeric_limits<double>::infinity());
}

} // namespace

int main() {
    against_integers();
    products();
    special_values();
    order_independent();
    large_matches_small();
    return LEVER_TEST_RESULT();
}
