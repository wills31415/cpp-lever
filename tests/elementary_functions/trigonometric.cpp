// sin, cos, tan, asin, acos, atan and atan2, correctly rounded in binary64 and binary32: against the reference
// vectors (mpmath, rank 1) at run time and, on a stride of them, in constant evaluation; the
// exceptional values of Annex F, the signs of zero and the symmetries (rank 3).
#include <lever/elementary_functions>

#include "../support/check.hpp"
#include "check.hpp"

#include <cstdint>
#include <iterator>
#include <limits>
#include <utility>

namespace {

namespace vectors = lever::test::elementary_vectors;
using lever::test::same;

template <class T>
using unary = T (*)(T);
template <class T>
using binary = T (*)(T, T);

constexpr double inf = std::numeric_limits<double>::infinity();
constexpr double nan = std::numeric_limits<double>::quiet_NaN();
constexpr double pi = 0x1.921fb54442d18p+1, half_pi = 0x1.921fb54442d18p+0;

static_assert(lever::sin(1.0) == 0x1.aed548f090ceep-1 && lever::cos(0.5) == 0x1.c1528065b7d5p-1);
static_assert(lever::atan(1.0) == 0x1.921fb54442d18p-1 && lever::atan2(1.0, -1.0) == 0x1.2d97c7f3321d2p+1);
static_assert(lever::sin(6381956970095103 * 0x1p797) == 1.0); // the worst case of the reduction
static_assert(lever::cos(6381956970095103 * 0x1p797) == -0x1.14ae72e6ba22fp-61);

// Exceptional values (Annex F of C), signs of zero included.
static_assert(same(lever::sin(-0.0), -0.0) && same(lever::tan(-0.0), -0.0) && lever::cos(-0.0) == 1.0);
static_assert(same(lever::sin(inf), nan) && same(lever::cos(-inf), nan) && same(lever::tan(inf), nan));
static_assert(same(lever::sin(nan), nan) && same(lever::atan(nan), nan) && same(lever::atan2(nan, 1.0), nan));
static_assert(same(lever::atan(-0.0), -0.0) && lever::atan(inf) == half_pi && lever::atan(-inf) == -half_pi);
static_assert(same(lever::atan2(-0.0, 0.0), -0.0) && lever::atan2(0.0, -0.0) == pi && lever::atan2(-0.0, -0.0) == -pi);
static_assert(lever::atan2(-0.0, -1.0) == -pi && lever::atan2(1.0, 0.0) == half_pi && lever::atan2(-1.0, -0.0) == -half_pi);
static_assert(lever::atan2(1.0, -inf) == pi && same(lever::atan2(-1.0, inf), -0.0) && lever::atan2(inf, 5.0) == half_pi);
static_assert(lever::atan2(-inf, -inf) == -0x1.2d97c7f3321d2p+1 && lever::atan2(inf, inf) == 0x1.921fb54442d18p-1);
static_assert(same(lever::sin(-0.0f), -0.0f) && same(lever::cos(std::numeric_limits<float>::infinity()), std::numeric_limits<float>::quiet_NaN()));

// asin and acos: values, the edges of their domain, Annex F.
static_assert(lever::asin(0.5) == 0x1.0c152382d7366p-1 && lever::acos(0.5) == 0x1.0c152382d7366p+0);
static_assert(lever::acos(1 - 0x1p-53) == 0x1p-26 && lever::asin(1 - 0x1p-53) == 0x1.921fb50442d18p+0);
static_assert(same(lever::asin(-0.0), -0.0) && lever::asin(1.0) == half_pi && lever::asin(-1.0) == -half_pi);
static_assert(same(lever::acos(1.0), 0.0) && lever::acos(-1.0) == pi && lever::acos(0.0) == half_pi && lever::acos(-0.0) == half_pi);
static_assert(same(lever::asin(1 + 0x1p-52), nan) && same(lever::acos(-inf), nan) && same(lever::asin(nan), nan));
static_assert(same(lever::acos(nan), nan) && same(lever::asin(-0.0f), -0.0f) && lever::acos(1.0f) == 0.0f);

static_assert(noexcept(lever::sin(1.0)) && noexcept(lever::atan2(1.0f, 2.0f)) && noexcept(lever::acos(0.5f)));
template <class... A>
concept sin_accepts = requires(A... a) { lever::sin(a...); };
static_assert(sin_accepts<double> && sin_accepts<float> && !sin_accepts<int> && !sin_accepts<long double>);

constexpr std::size_t stride = 23;
template <class T, std::size_t n>
constexpr auto strided(T const (&)[n]) {
    return std::make_index_sequence<(n + stride - 1) / stride>{};
}
using lever::test::binary_stride;
using lever::test::unary_stride;
static_assert(unary_stride<stride, vectors::sin64, static_cast<unary<double>>(lever::sin)>(strided(vectors::sin64)));
static_assert(unary_stride<stride, vectors::sin32, static_cast<unary<float>>(lever::sin)>(strided(vectors::sin32)));
static_assert(unary_stride<stride, vectors::cos64, static_cast<unary<double>>(lever::cos)>(strided(vectors::cos64)));
static_assert(unary_stride<stride, vectors::cos32, static_cast<unary<float>>(lever::cos)>(strided(vectors::cos32)));
static_assert(unary_stride<stride, vectors::tan64, static_cast<unary<double>>(lever::tan)>(strided(vectors::tan64)));
static_assert(unary_stride<stride, vectors::tan32, static_cast<unary<float>>(lever::tan)>(strided(vectors::tan32)));
static_assert(unary_stride<stride, vectors::atan64, static_cast<unary<double>>(lever::atan)>(strided(vectors::atan64)));
static_assert(unary_stride<stride, vectors::atan32, static_cast<unary<float>>(lever::atan)>(strided(vectors::atan32)));
static_assert(unary_stride<stride, vectors::asin64, static_cast<unary<double>>(lever::asin)>(strided(vectors::asin64)));
static_assert(unary_stride<stride, vectors::asin32, static_cast<unary<float>>(lever::asin)>(strided(vectors::asin32)));
static_assert(unary_stride<stride, vectors::acos64, static_cast<unary<double>>(lever::acos)>(strided(vectors::acos64)));
static_assert(unary_stride<stride, vectors::acos32, static_cast<unary<float>>(lever::acos)>(strided(vectors::acos32)));
static_assert(binary_stride<stride, vectors::atan264, static_cast<binary<double>>(lever::atan2)>(strided(vectors::atan264)));
static_assert(binary_stride<stride, vectors::atan232, static_cast<binary<float>>(lever::atan2)>(strided(vectors::atan232)));

} // namespace

int main() {
    using lever::test::binary_failures;
    using lever::test::unary_failures;
    int failures = 0;
    failures += unary_failures("sin", vectors::sin64, static_cast<unary<double>>(lever::sin));
    failures += unary_failures("sin", vectors::sin32, static_cast<unary<float>>(lever::sin));
    failures += unary_failures("cos", vectors::cos64, static_cast<unary<double>>(lever::cos));
    failures += unary_failures("cos", vectors::cos32, static_cast<unary<float>>(lever::cos));
    failures += unary_failures("tan", vectors::tan64, static_cast<unary<double>>(lever::tan));
    failures += unary_failures("tan", vectors::tan32, static_cast<unary<float>>(lever::tan));
    failures += unary_failures("atan", vectors::atan64, static_cast<unary<double>>(lever::atan));
    failures += unary_failures("atan", vectors::atan32, static_cast<unary<float>>(lever::atan));
    failures += unary_failures("asin", vectors::asin64, static_cast<unary<double>>(lever::asin));
    failures += unary_failures("asin", vectors::asin32, static_cast<unary<float>>(lever::asin));
    failures += unary_failures("acos", vectors::acos64, static_cast<unary<double>>(lever::acos));
    failures += unary_failures("acos", vectors::acos32, static_cast<unary<float>>(lever::acos));
    failures += binary_failures("atan2", vectors::atan264, static_cast<binary<double>>(lever::atan2));
    failures += binary_failures("atan2", vectors::atan232, static_cast<binary<float>>(lever::atan2));
    LEVER_TEST_CHECK(failures == 0);

    // Symmetries: sin, tan, asin and atan are odd, cos is even, acos(−x) = π − acos(x) is not exact
    // after rounding: not tested; atan2(−y, x) = −atan2(y, x), and the
    // octant identity atan2(y, x) = π/2 − atan2(x, y) is not exact after rounding: not tested.
    for (auto const& c : vectors::sin64) {
        double const x = lever::test::from_bits(c.x);
        LEVER_TEST_CHECK(same(lever::sin(-x), -lever::sin(x)) && same(lever::cos(-x), lever::cos(x)));
        LEVER_TEST_CHECK(same(lever::tan(-x), -lever::tan(x)) && same(lever::atan(-x), -lever::atan(x)));
    }
    for (auto const& c : vectors::asin64) {
        double const x = lever::test::from_bits(c.x);
        LEVER_TEST_CHECK(same(lever::asin(-x), -lever::asin(x)));
    }
    for (auto const& c : vectors::atan264) {
        double const y = lever::test::from_bits(c.first), x = lever::test::from_bits(c.second);
        LEVER_TEST_CHECK(same(lever::atan2(-y, x), -lever::atan2(y, x)));
    }
    return LEVER_TEST_RESULT();
}
