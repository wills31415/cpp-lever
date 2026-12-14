// Directed rounding against the processor set to the corresponding rounding mode (<cfenv>, volatile
// operands so that nothing is folded: a second implementation, rank 2), in binary32 and binary64,
// on random patterns of the whole range (subnormals, overflow), on neighbouring operands
// (cancellations, quotients and products near 1) and on special values. The test changes the
// rounding mode and restores it; floating_point_arithmetic never does.
#include <lever/notions/core/mix.hpp>
#include <lever/floating_point_arithmetic>

#include "../support/check.hpp"
#include "bits.hpp"

#include <bit>
#include <cfenv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>

#if defined(_MSC_VER) && !defined(__clang__)
#    pragma fenv_access(on) // MSVC: the rounding mode is read by the test's own operations
#endif

namespace {

namespace fpa = lever::floating_point_arithmetic;
using lever::test::same;

int const modes[] = {FE_TONEAREST, FE_TOWARDZERO, FE_UPWARD, FE_DOWNWARD};

// The processor's result in mode m: volatile operands and result, nothing is folded.
template <class T, class Op>
T hardware(int m, T a, T b, Op op) {
    volatile T va = a, vb = b;
    std::fesetround(m);
    volatile T r = op(T(va), T(vb));
    std::fesetround(FE_TONEAREST);
    return r;
}

template <class T, class D>
void compare(int m, T a, T b, D d) {
    auto report = [&](char const* name, T got, T want) {
        if (!same(got, want)) {
            if (++lever::test::failures <= 20) {
                std::printf("%s(%a, %a) mode %d: %a, expected %a\n", name, static_cast<double>(a), static_cast<double>(b), m,
                            static_cast<double>(got), static_cast<double>(want));
            }
        }
    };
    report("add", fpa::add(a, b, d), hardware(m, a, b, [](T x, T y) { return x + y; }));
    report("subtract", fpa::subtract(a, b, d), hardware(m, a, b, [](T x, T y) { return x - y; }));
    report("multiply", fpa::multiply(a, b, d), hardware(m, a, b, [](T x, T y) { return x * y; }));
    report("divide", fpa::divide(a, b, d), hardware(m, a, b, [](T x, T y) { return x / y; }));
    report("sqrt", fpa::sqrt(a, d), hardware(m, a, b, [](T x, T) { return std::sqrt(x); }));
    if constexpr (sizeof(T) == 8) {
        report("round<float>", static_cast<T>(fpa::round<float>(a, d)),
               hardware(m, a, b, [](double x, double) { return static_cast<double>(static_cast<float>(x)); }));
    }
}

template <class T>
void all_modes(T a, T b) {
    compare(modes[0], a, b, fpa::to_nearest);
    compare(modes[1], a, b, fpa::toward_zero);
    compare(modes[2], a, b, fpa::toward_positive);
    compare(modes[3], a, b, fpa::toward_negative);
}

} // namespace

int main() {
    std::uint64_t index = 0;
    auto next = [&] { return lever::mix(1788, index++); };
    for (int i = 0; i < 100000; ++i) {
        double const a = std::bit_cast<double>(next());
        double b = std::bit_cast<double>(next());
        if (i % 2 != 0) {
            b = a * (1 + std::ldexp(static_cast<double>(next() >> 40), -30)); // neighbours
        }
        all_modes(a, b);
        float const x = std::bit_cast<float>(static_cast<std::uint32_t>(next()));
        float y = std::bit_cast<float>(static_cast<std::uint32_t>(next()));
        if (i % 2 != 0) {
            y = x * (1 + std::ldexp(static_cast<float>(next() >> 52), -15));
        }
        all_modes(x, y);
    }
    double const sd[] = {0.0, -0.0, 1.0, -1.0, 3.0, 0x1p-1074, -0x1p-1074, 0x1p-1022, 0x1.8p-1023, 1 + 0x1p-52,
                         std::numeric_limits<double>::max(), -std::numeric_limits<double>::max(),
                         std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity(),
                         std::numeric_limits<double>::quiet_NaN()};
    for (double const a : sd) {
        for (double const b : sd) {
            all_modes(a, b);
        }
    }
    float const sf[] = {0.0f, -0.0f, 1.0f, 3.0f, 0x1p-149f, 0x1p-126f, std::numeric_limits<float>::max(),
                        std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity()};
    for (float const a : sf) {
        for (float const b : sf) {
            all_modes(a, b);
        }
    }
    return LEVER_TEST_RESULT();
}
