// Representation: exponent, ulp, successor, predecessor, against the reference vectors
// (tools/references/fpa.py, exact values: rank 1), in constant evaluation and at run time; and
// against <cmath> (ilogb, nextafter, exact for these operations: a second implementation, rank 2)
// on random bit patterns of every kind.
#include <lever/notions/core/mix.hpp>
#include <lever/floating_point_arithmetic>

#include "../support/check.hpp"
#include "bits.hpp"
#include "vectors.hpp"

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>

namespace {

namespace fpa = lever::floating_point_arithmetic;
namespace vectors = lever::test::fpa_vectors;
using lever::test::from_bits;
using lever::test::matches;

static_assert(fpa::exponent(6.0) == 2 && fpa::exponent(1.0) == 0 && fpa::exponent(0.75) == -1);
static_assert(fpa::exponent(0x1p-1074) == -1074 && fpa::exponent(0x1p-149f) == -149);
static_assert(fpa::exponent(std::numeric_limits<double>::max()) == 1023);
static_assert(fpa::exponent(0.0) == std::numeric_limits<int>::min());
static_assert(fpa::ulp(1.0) == 0x1p-52 && fpa::ulp(1.0f) == 0x1p-23f && fpa::ulp(-3.0) == 0x1p-51);
static_assert(fpa::ulp(0.0) == 0x1p-1074 && fpa::ulp(0x1p-1030) == 0x1p-1074 && fpa::ulp(0x1p-1022) == 0x1p-1074);
static_assert(fpa::ulp(std::numeric_limits<double>::max()) == 0x1p971);
static_assert(fpa::successor(1.0) == 1 + 0x1p-52 && fpa::predecessor(1.0) == 1 - 0x1p-53);
static_assert(fpa::successor(0.0) == 0x1p-1074 && fpa::successor(-0.0) == 0x1p-1074);
static_assert(fpa::successor(std::numeric_limits<double>::max()) == std::numeric_limits<double>::infinity());
static_assert(fpa::successor(-std::numeric_limits<double>::infinity()) == -std::numeric_limits<double>::max());
static_assert(fpa::predecessor(0x1p-1074) == 0 && fpa::successor(-1.0f) == -1 + 0x1p-24f);
static_assert(fpa::binary_format<float> && fpa::binary_format<double> && !fpa::binary_format<long double>);
static_assert(!fpa::binary_format<int> && !fpa::binary_format<double const>);

// The representation functions have wide contracts.
static_assert(noexcept(fpa::exponent(1.0)) && noexcept(fpa::ulp(1.0f)) && noexcept(fpa::successor(1.0)) &&
              noexcept(fpa::predecessor(1.0f)));

template <class U, std::size_t n>
constexpr bool vectors_hold(vectors::representation_case<U> const (&cases)[n]) {
    for (auto const& c : cases) {
        auto const x = from_bits(c.x);
        if (fpa::exponent(x) != c.exponent || !matches(fpa::ulp(x), c.ulp) || !matches(fpa::successor(x), c.successor) ||
            !matches(fpa::predecessor(x), c.predecessor)) {
            return false;
        }
    }
    return true;
}

static_assert(vectors_hold(vectors::representation64));
static_assert(vectors_hold(vectors::representation32));

template <class T>
bool same(T a, T b) {
    return lever::test::same(a, b);
}

// floating_point_arithmetic against <cmath> on one pattern.
template <class T>
void against_cmath(T x) {
    T const infinity = std::numeric_limits<T>::infinity();
    if (std::isnan(x)) {
        LEVER_TEST_CHECK(std::isnan(fpa::successor(x)) && std::isnan(fpa::predecessor(x)) && std::isnan(fpa::ulp(x)));
        return;
    }
    LEVER_TEST_CHECK(same(fpa::successor(x), std::nextafter(x, infinity)) ||
                     (x == 0 && same(fpa::successor(x), std::numeric_limits<T>::denorm_min())));
    LEVER_TEST_CHECK(same(fpa::predecessor(x), std::nextafter(x, -infinity)) ||
                     (x == 0 && same(fpa::predecessor(x), -std::numeric_limits<T>::denorm_min())));
    if (std::isfinite(x) && x != 0) {
        LEVER_TEST_CHECK(fpa::exponent(x) == std::ilogb(x));
        // ulp: the gap between |x| and its successor (Goldberg: the gap above, at powers of two too).
        T const a = std::fabs(x);
        LEVER_TEST_CHECK(same(fpa::ulp(x), fpa::successor(a) - a) || a == std::numeric_limits<T>::max());
    }
}

} // namespace

int main() {
    LEVER_TEST_CHECK(vectors_hold(vectors::representation64));
    LEVER_TEST_CHECK(vectors_hold(vectors::representation32));
    for (std::uint64_t i = 0; i < 200000; ++i) {
        std::uint64_t const b = lever::mix(2026, i);
        against_cmath(std::bit_cast<double>(b));
        against_cmath(std::bit_cast<float>(static_cast<std::uint32_t>(b)));
    }
    LEVER_TEST_CHECK(fpa::ulp(-std::numeric_limits<double>::infinity()) == std::numeric_limits<double>::infinity());
    return LEVER_TEST_RESULT();
}
