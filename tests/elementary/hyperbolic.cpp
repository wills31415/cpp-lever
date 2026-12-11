// sinh, cosh and tanh, correctly rounded in binary64 and binary32: against the reference vectors
// (mpmath, rank 1) at run time and, on a stride of them, in constant evaluation; the exceptional
// values of Annex F, the signs of zero, the overflow threshold and the symmetries (rank 3).
#include <lever/elementary.hpp>

#include "../support/check.hpp"
#include "check.hpp"

#include <cstdint>
#include <limits>
#include <utility>

namespace {

namespace vectors = lever::test::elementary_vectors;
using lever::test::same;

template <class T>
using unary = T (*)(T);

constexpr double inf = std::numeric_limits<double>::infinity();
constexpr double nan = std::numeric_limits<double>::quiet_NaN();
constexpr float inf_f = std::numeric_limits<float>::infinity();

static_assert(lever::sinh(1.0) == 0x1.2cd9fc44eb982p+0 && lever::cosh(1.0) == 0x1.8b07551d9f550p+0);
static_assert(lever::tanh(0.5) == 0x1.d9353d7568af3p-2 && lever::cosh(-40.0) == 0x1.a220d397972ebp+56);

// The overflow threshold: the largest double whose sinh is finite, and the next one.
static_assert(lever::sinh(0x1.633ce8fb9f87dp+9) == 0x1.ffffffffffd3bp+1023);
static_assert(lever::sinh(0x1.633ce8fb9f87ep+9) == inf && lever::cosh(-0x1.633ce8fb9f87ep+9) == inf);

// Exceptional values (Annex F of C), signs of zero included.
static_assert(same(lever::sinh(-0.0), -0.0) && same(lever::tanh(-0.0), -0.0) && lever::cosh(-0.0) == 1.0);
static_assert(lever::sinh(inf) == inf && lever::sinh(-inf) == -inf && lever::cosh(-inf) == inf);
static_assert(lever::tanh(inf) == 1.0 && lever::tanh(-inf) == -1.0 && lever::tanh(-30.0) == -1.0);
static_assert(same(lever::sinh(nan), nan) && same(lever::cosh(nan), nan) && same(lever::tanh(nan), nan));
static_assert(same(lever::sinh(-0.0f), -0.0f) && lever::cosh(-inf_f) == inf_f && lever::tanh(-inf_f) == -1.0f);
static_assert(lever::sinh(5e-324) == 5e-324 && lever::tanh(-5e-324) == -5e-324);

static_assert(noexcept(lever::sinh(1.0)) && noexcept(lever::tanh(1.0f)));
template <class... A>
concept sinh_accepts = requires(A... a) { lever::sinh(a...); };
static_assert(sinh_accepts<double> && sinh_accepts<float> && !sinh_accepts<int> && !sinh_accepts<long double>);

constexpr std::size_t stride = 23;
template <class T, std::size_t n>
constexpr auto strided(T const (&)[n]) {
    return std::make_index_sequence<(n + stride - 1) / stride>{};
}
using lever::test::unary_stride;
static_assert(unary_stride<stride, vectors::sinh64, static_cast<unary<double>>(lever::sinh)>(strided(vectors::sinh64)));
static_assert(unary_stride<stride, vectors::sinh32, static_cast<unary<float>>(lever::sinh)>(strided(vectors::sinh32)));
static_assert(unary_stride<stride, vectors::cosh64, static_cast<unary<double>>(lever::cosh)>(strided(vectors::cosh64)));
static_assert(unary_stride<stride, vectors::cosh32, static_cast<unary<float>>(lever::cosh)>(strided(vectors::cosh32)));
static_assert(unary_stride<stride, vectors::tanh64, static_cast<unary<double>>(lever::tanh)>(strided(vectors::tanh64)));
static_assert(unary_stride<stride, vectors::tanh32, static_cast<unary<float>>(lever::tanh)>(strided(vectors::tanh32)));

} // namespace

int main() {
    using lever::test::unary_failures;
    int failures = 0;
    failures += unary_failures("sinh", vectors::sinh64, static_cast<unary<double>>(lever::sinh));
    failures += unary_failures("sinh", vectors::sinh32, static_cast<unary<float>>(lever::sinh));
    failures += unary_failures("cosh", vectors::cosh64, static_cast<unary<double>>(lever::cosh));
    failures += unary_failures("cosh", vectors::cosh32, static_cast<unary<float>>(lever::cosh));
    failures += unary_failures("tanh", vectors::tanh64, static_cast<unary<double>>(lever::tanh));
    failures += unary_failures("tanh", vectors::tanh32, static_cast<unary<float>>(lever::tanh));
    LEVER_TEST_CHECK(failures == 0);

    // Symmetries: sinh and tanh are odd, cosh is even.
    for (auto const& c : vectors::sinh64) {
        double const x = lever::test::from_bits(c.x);
        LEVER_TEST_CHECK(same(lever::sinh(-x), -lever::sinh(x)) && same(lever::cosh(-x), lever::cosh(x)));
        LEVER_TEST_CHECK(same(lever::tanh(-x), -lever::tanh(x)));
    }
    return LEVER_TEST_RESULT();
}
