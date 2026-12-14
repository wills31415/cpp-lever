// The two phases of Ziv's method agree (rank 2: a second implementation, by another algorithm): on
// random arguments over each domain, every public function, whose fast phase in double-double
// decides almost always, gives the bits of its accurate phase in multiprecision fixed point, called
// directly; in binary64 and in binary32 (where the accurate phase rounds to binary32 at once, without
// the binary64 step). And the fixed point's rounding against the processor's conversions.
#include <lever/notions/core/mix.hpp>
#include <lever/elementary_functions>
#include <lever/notions/floating_point_arithmetic/detail/fixed_point.hpp>

#include "../support/check.hpp"

#include <bit>
#include <cstdint>

namespace {

namespace accurate = lever::elementary_functions::detail::accurate;
namespace fpa = lever::floating_point_arithmetic;

constexpr std::uint64_t seed = 0x4c45'5645'525f'4546u;

// A double uniform in [a, b), from the counter-based stream.
double uniform(std::uint64_t& index, double a, double b) {
    double const unit = static_cast<double>(lever::mix(seed, index++) >> 11) * 0x1p-53;
    return a + (b - a) * unit;
}

// ± 2^u, u uniform in [lo, hi).
double magnitude(std::uint64_t& index, double lo, double hi) {
    double const u = uniform(index, lo, hi);
    double const v = lever::exp2(u);
    return (lever::mix(seed, index++) & 1u) != 0 ? -v : v;
}

template <class T>
bool agree(T fast, std::uint64_t pattern) {
    return std::bit_cast<lever::floating_point_arithmetic::detail::bits_of<T>>(fast) == pattern;
}

int checked = 0;

void check_unary(std::uint64_t& index, double lo, double hi, bool logarithmic, int count) {
    for (int i = 0; i < count; ++i) {
        double const x = logarithmic ? magnitude(index, lo, hi) : uniform(index, lo, hi);
        float const xf = static_cast<float>(x);
        double const ax = x < 0 ? -x : x;
        float const axf = xf < 0 ? -xf : xf;
        LEVER_TEST_CHECK(ax > 700 || agree(lever::exp(x), accurate::exp<double>(x)));
        LEVER_TEST_CHECK(agree(lever::sin(x), accurate::sin<double>(x)) && agree(lever::cos(x), accurate::cos<double>(x)));
        LEVER_TEST_CHECK(agree(lever::tan(x), accurate::tan<double>(x)) && agree(lever::atan(x), accurate::atan<double>(x)));
        LEVER_TEST_CHECK(ax == 1 || agree(lever::log(ax), accurate::log<double>(ax)));
        LEVER_TEST_CHECK(ax == 1 || agree(lever::log2(ax), accurate::log2<double>(ax)));
        LEVER_TEST_CHECK(ax == 1 || agree(lever::log10(ax), accurate::log10<double>(ax)));
        LEVER_TEST_CHECK(ax > 700 || (agree(lever::sinh(x), accurate::sinh<double>(x)) && agree(lever::cosh(x), accurate::cosh<double>(x))));
        LEVER_TEST_CHECK(ax > 22 || agree(lever::tanh(x), accurate::tanh<double>(x)));
        LEVER_TEST_CHECK(agree(lever::asinh(x), accurate::asinh<double>(x)));
        LEVER_TEST_CHECK(ax <= 1 || agree(lever::acosh(ax), accurate::acosh<double>(ax)));
        LEVER_TEST_CHECK(ax >= 1 || agree(lever::atanh(x), accurate::atanh<double>(x)));
        LEVER_TEST_CHECK(ax >= 1 || ax < 0x1p-26 || agree(lever::asin(x), accurate::asin<double>(x)));
        LEVER_TEST_CHECK(ax >= 1 || agree(lever::acos(x), accurate::acos<double>(x)));
        checked += 17;
        if (axf == 0 || axf > 0x1p127f) { // beyond binary32: the accurate phase takes finite nonzero values
            continue;
        }
        LEVER_TEST_CHECK(agree(lever::sin(xf), accurate::sin<float>(xf)) && agree(lever::cos(xf), accurate::cos<float>(xf)));
        LEVER_TEST_CHECK(agree(lever::tan(xf), accurate::tan<float>(xf)) && agree(lever::atan(xf), accurate::atan<float>(xf)));
        LEVER_TEST_CHECK(axf == 1 || agree(lever::log(axf), accurate::log<float>(axf)));
        LEVER_TEST_CHECK(axf > 89 || (agree(lever::sinh(xf), accurate::sinh<float>(xf)) && agree(lever::cosh(xf), accurate::cosh<float>(xf))));
        LEVER_TEST_CHECK(axf > 22 || agree(lever::tanh(xf), accurate::tanh<float>(xf)));
        LEVER_TEST_CHECK(agree(lever::asinh(xf), accurate::asinh<float>(xf)));
        LEVER_TEST_CHECK(axf <= 1 || agree(lever::acosh(axf), accurate::acosh<float>(axf)));
        LEVER_TEST_CHECK(axf >= 1 || agree(lever::atanh(xf), accurate::atanh<float>(xf)));
        checked += 11;
    }
}

} // namespace

int main() {
    std::uint64_t index = 0;
    check_unary(index, -30, 30, true, 6000);  // magnitudes from 2^−30 to 2^30
    check_unary(index, -700, 700, true, 1200); // the whole range
    for (int i = 0; i < 6000; ++i) {
        double const x = uniform(index, -745, 709);
        LEVER_TEST_CHECK(agree(lever::exp(x), accurate::exp<double>(x)));
        double const t = uniform(index, -1074, 1023);
        LEVER_TEST_CHECK(agree(lever::exp2(t), accurate::exp2<double>(t)));
        double const m = magnitude(index, -50, 9);
        LEVER_TEST_CHECK(m < -38 || agree(lever::expm1(m), accurate::expm1<double>(m)));
        double const p = magnitude(index, -50, 3);
        LEVER_TEST_CHECK(p <= -1 || agree(lever::log1p(p), accurate::log1p<double>(p)));
        float const xf = static_cast<float>(uniform(index, -103, 88));
        LEVER_TEST_CHECK(agree(lever::exp(xf), accurate::exp<float>(xf)) && agree(lever::expm1(xf), accurate::expm1<float>(xf)));
        float const pf = static_cast<float>(magnitude(index, -30, 3));
        LEVER_TEST_CHECK(pf <= -1 || agree(lever::log1p(pf), accurate::log1p<float>(pf)));
        // pow on bases in [1/16, 16] and exponents keeping |y log x| below 700.
        double const base = uniform(index, 0.0625, 16), exponent = uniform(index, -200, 200);
        if (base != 1) {
            LEVER_TEST_CHECK(agree(lever::pow(base, exponent), accurate::pow<double>(base, exponent)));
        }
        double const y = magnitude(index, -40, 40), z = magnitude(index, -40, 40);
        LEVER_TEST_CHECK(agree(lever::atan2(y, z), accurate::atan2<double>(y, z)));
        // Near the edges: acosh near 1, atanh near ±1.
        double const near = 1 + lever::exp2(uniform(index, -52, 0));
        LEVER_TEST_CHECK(agree(lever::acosh(near), accurate::acosh<double>(near)));
        double const edge = 1 - lever::exp2(uniform(index, -53, -1));
        LEVER_TEST_CHECK(agree(lever::atanh(edge), accurate::atanh<double>(edge)));
        LEVER_TEST_CHECK(agree(lever::asin(edge), accurate::asin<double>(edge)) && agree(lever::acos(-edge), accurate::acos<double>(-edge)));
        checked += 14;
    }
    LEVER_TEST_CHECK(checked > 150000);

    // round_nearest of the fixed point: a double with its 53 bits exact gives itself, in binary64,
    // and its rounding to binary32 as the processor converts it, subnormals and overflow included
    // (round_nearest breaks a tie upward, never needed by its callers: a random double is a tie of
    // binary32 with probability 2^−29).
    for (int i = 0; i < 20000; ++i) {
        double const x = (static_cast<double>(lever::mix(seed, index++) >> 11) + 1) * 0x1p-53; // (0, 1]
        int const e = static_cast<int>(lever::mix(seed, index++) % 300u) - 160;            // [−160, 140)
        fpa::detail::fixed<4> const v = fpa::detail::from_double<4>(x);
        LEVER_TEST_CHECK(std::bit_cast<std::uint64_t>(x) == fpa::detail::round_nearest<double>(v, 0));
        float const narrowed = lever::elementary_functions::detail::to_float(x * fpa::detail::two_to<double>(e));
        LEVER_TEST_CHECK(std::bit_cast<std::uint32_t>(narrowed) == fpa::detail::round_nearest<float>(v, e));
    }
    return LEVER_TEST_RESULT();
}
