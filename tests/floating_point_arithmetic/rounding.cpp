// Directed rounding: add, subtract, multiply, divide, sqrt and round<float> in the four directions,
// in binary32 and binary64, against the reference vectors (tools/references/fpa.py: exact values
// rounded by IEEE 754's rules, rank 1), in constant evaluation and at run time: special values,
// ties, cancellations, subnormals, overflow and the signs of zero included.
#include <lever/floating_point_arithmetic>

#include "../support/check.hpp"
#include "bits.hpp"
#include "vectors.hpp"

#include <bit>
#include <cstdint>
#include <iterator>
#include <limits>
#include <type_traits>
#include <utility>

namespace {

namespace fpa = lever::floating_point_arithmetic;
namespace vectors = lever::test::fpa_vectors;
using lever::test::from_bits;
using lever::test::matches;

static_assert(fpa::add(1.0, 0x1p-60, fpa::toward_positive) == 1 + 0x1p-52);
static_assert(fpa::add(1.0, 0x1p-60, fpa::toward_negative) == 1.0 && fpa::add(1.0, 0x1p-60) == 1.0);
static_assert(fpa::add(-1.0, -0x1p-60, fpa::toward_zero) == -1.0 && fpa::add(-1.0, -0x1p-60, fpa::toward_negative) == -1 - 0x1p-52);
static_assert(fpa::multiply(1.0 / 3, 3.0, fpa::toward_positive) == 1.0 && fpa::multiply(1.0 / 3, 3.0, fpa::toward_negative) == 1 - 0x1p-53);
static_assert(fpa::divide(1.0, 3.0, fpa::toward_positive) == fpa::successor(fpa::divide(1.0, 3.0, fpa::toward_negative)));
static_assert(fpa::sqrt(2.0, fpa::toward_negative) == 0x1.6a09e667f3bccp0 && fpa::sqrt(2.0, fpa::toward_positive) == 0x1.6a09e667f3bcdp0);
static_assert(fpa::round<float>(1 + 0x1p-40, fpa::toward_positive) == 1 + 0x1p-23f);
static_assert(std::bit_cast<std::uint64_t>(fpa::subtract(1.0, 1.0, fpa::toward_negative)) == std::bit_cast<std::uint64_t>(-0.0));

// Wide contracts.
static_assert(noexcept(fpa::add(1.0, 2.0, fpa::toward_zero)) && noexcept(fpa::divide(1.0f, 2.0f)) &&
              noexcept(fpa::sqrt(2.0, fpa::toward_negative)) && noexcept(fpa::round<float>(1.0)));
// The direction is a tag of its own, and the formats are binary32 and binary64 only, not mixed.
template <class... A>
concept addable = requires(A... a) { fpa::add(a...); };
template <class... A>
concept rootable = requires(A... a) { fpa::sqrt(a...); };
static_assert(addable<double, double> && addable<float, float, fpa::toward_zero_t>);
static_assert(!addable<double, double, int> && !addable<double, float> && !addable<long double, long double>);
static_assert(rootable<double, fpa::toward_negative_t> && !rootable<int> && !rootable<double, fpa::to_nearest_t, int>);

// Constant evaluation refuses an operation that overflows, divides by zero or produces a NaN
// (GCC, Clang): there, only the operations whose operands and result to nearest are finite and
// whose divisor is not zero are checked; at run time, all of them.
template <class A, class R>
constexpr bool evaluable(A a, A b, R nearest) {
    using fpa::detail::is_finite;
    return !std::is_constant_evaluated() || (is_finite(a) && is_finite(b) && is_finite(nearest));
}

template <class U, class D>
constexpr bool directed_holds(vectors::directed_case<U> const& c, int i, D direction) {
    auto const a = from_bits(c.a), b = from_bits(c.b);
    using fpa::detail::is_zero;
    bool ok = true;
    if (evaluable(a, b, from_bits(c.sum[0]))) {
        ok = ok && matches(fpa::add(a, b, direction), c.sum[i]) && matches(fpa::add(b, a, direction), c.sum[i]);
    }
    if (evaluable(a, b, from_bits(c.difference[0]))) {
        ok = ok && matches(fpa::subtract(a, b, direction), c.difference[i]);
    }
    if (evaluable(a, b, from_bits(c.product[0]))) {
        ok = ok && matches(fpa::multiply(a, b, direction), c.product[i]) && matches(fpa::multiply(b, a, direction), c.product[i]);
    }
    if (evaluable(a, b, from_bits(c.quotient[0])) && (!std::is_constant_evaluated() || !is_zero(b))) {
        ok = ok && matches(fpa::divide(a, b, direction), c.quotient[i]);
    }
    if (evaluable(a, a, from_bits(c.root[0]))) {
        ok = ok && matches(fpa::sqrt(a, direction), c.root[i]);
    }
    return ok;
}

// Each case of [from, to) in the four directions; the index of the first failing case, or −1.
template <class U, std::size_t n>
constexpr int first_failure(vectors::directed_case<U> const (&cases)[n], std::size_t from = 0, std::size_t to = n) {
    for (std::size_t k = from; k < to && k < n; ++k) {
        auto const& c = cases[k];
        if (!directed_holds(c, 0, fpa::to_nearest) || !directed_holds(c, 1, fpa::toward_zero) ||
            !directed_holds(c, 2, fpa::toward_positive) || !directed_holds(c, 3, fpa::toward_negative)) {
            return static_cast<int>(k);
        }
        // The default direction is to nearest.
        if (!std::is_constant_evaluated() && !matches(fpa::add(from_bits(c.a), from_bits(c.b)), c.sum[0])) {
            return static_cast<int>(k);
        }
    }
    return -1;
}

constexpr bool narrowing_holds() {
    for (auto const& c : vectors::narrowing) {
        double const x = from_bits(c.x);
        if (!evaluable(x, x, from_bits(c.narrowed[0]))) {
            continue;
        }
        if (!matches(fpa::round<float>(x), c.narrowed[0]) || !matches(fpa::round<float>(x, fpa::toward_zero), c.narrowed[1]) ||
            !matches(fpa::round<float>(x, fpa::toward_positive), c.narrowed[2]) ||
            !matches(fpa::round<float>(x, fpa::toward_negative), c.narrowed[3])) {
            return false;
        }
    }
    return true;
}

// Constant evaluation of the whole tables (Dekker's product and the integer square root), by
// chunks: each variable is a constant evaluation of its own, and compilers bound the steps of one.
constexpr std::size_t chunk = 2;
template <std::size_t k>
constexpr bool directed64_chunk = first_failure(vectors::directed64, k * chunk, (k + 1) * chunk) == -1;
template <std::size_t k>
constexpr bool directed32_chunk = first_failure(vectors::directed32, k * chunk, (k + 1) * chunk) == -1;
template <std::size_t... k>
constexpr bool every_chunk(std::index_sequence<k...>) {
    return ((directed64_chunk<k> && directed32_chunk<k>) && ...);
}
static_assert(every_chunk(std::make_index_sequence<(std::size(vectors::directed64) + chunk - 1) / chunk>{}));
static_assert(std::size(vectors::directed64) == std::size(vectors::directed32));
static_assert(narrowing_holds());

} // namespace

int main() {
    LEVER_TEST_CHECK(first_failure(vectors::directed64) == -1);
    LEVER_TEST_CHECK(first_failure(vectors::directed32) == -1);
    LEVER_TEST_CHECK(narrowing_holds());
    // Rounding to a format at least as precise is exact.
    LEVER_TEST_CHECK(fpa::round<double>(0.1f, fpa::toward_positive) == static_cast<double>(0.1f));
    LEVER_TEST_CHECK(fpa::multiply(std::numeric_limits<double>::max(), 2.0, fpa::toward_zero) == std::numeric_limits<double>::max());
    return LEVER_TEST_RESULT();
}
