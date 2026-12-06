// The compile-time ratio: normalization, the literal _q, exact arithmetic and order, and its use as
// a template argument. Every check runs at compile time: the operations are consteval.
#include <lever/rational.hpp>

#include <cstdint>
#include <type_traits>

using lever::ratio;
using namespace lever::literals;

namespace {

// A template taking an exact rational exponent, as pow<y>(x) does (charter §5.5).
template <ratio y>
constexpr ratio exponent() {
    return y;
}

// Distinct values are distinct template arguments; equal values, written differently, are one.
template <ratio y>
struct tag {};

// The extremes of the range: ±(2^63 − 1).
constexpr std::int64_t max = 0x7FFF'FFFF'FFFF'FFFF;

} // namespace

// Structural, regular, and trivially copyable: a constant to pass around.
static_assert(std::is_trivially_copyable_v<ratio> && std::is_default_constructible_v<ratio>);

// Normalized on construction: gcd 1, positive denominator.
static_assert(ratio() == ratio(0) && ratio().num == 0 && ratio().den == 1);
static_assert(ratio(2, 4) == ratio(1, 2) && ratio(2, 4).num == 1 && ratio(2, 4).den == 2);
static_assert(ratio(3, -6).num == -1 && ratio(3, -6).den == 2);
static_assert(ratio(0, -5) == ratio(0) && ratio(-max, max) == ratio(-1));
static_assert(ratio(7u, 14ull) == ratio(1, 2) && ratio(std::int8_t{-4}, short{6}) == ratio(-2, 3));

// The literal: n_q is n/1, so that 1/3_q is the ratio 1/3, and an int converts to a ratio.
static_assert(3_q == ratio(3) && 3_q == 3 && (1/3_q).num == 1 && (1/3_q).den == 3);
static_assert(2/4_q == 1/2_q && -1/3_q == ratio(-1, 3) && 3_q/2 == ratio(3, 2) && 0_q == 0);
static_assert((1/3_q).is_integer() == false && (6/3_q).is_integer() && (6/3_q) == 2);

// Arithmetic, exact.
static_assert(1/3_q + 1/6_q == 1/2_q && 1/2_q - 1/3_q == 1/6_q && 1/2_q - 1/2_q == 0);
static_assert(2/3_q * 9/4_q == 3/2_q && (2/3_q) / (4/9_q) == 3/2_q && 1 / (1/3_q) == 3);
static_assert(-(1/3_q) == -1/3_q && +(1/3_q) == 1/3_q && -(-1/3_q) == 1/3_q && -0_q == 0);
static_assert(1/3_q * 3 == 1 && 5 - 1/2_q == 9/2_q && 1/3_q * 0 == 0);
// Intermediates are reduced first: no overflow where the exact result fits.
static_assert(ratio(max, 2) * ratio(2, max) == 1 && ratio(1, max) + ratio(1, max) == ratio(2, max));
static_assert(ratio(max) - ratio(max) == 0 && ratio(max, 3) / ratio(max, 3) == 1);

// Order, exact over the whole range (no overflow even for close neighbours of large terms).
static_assert(1/3_q < 1/2_q && -1/2_q < -1/3_q && -1/3_q < 0 && 0 < 1/3_q);
static_assert(1/2_q > 1/3_q && 1/2_q >= 1/2_q && 1/2_q <= 1/2_q && !(1/2_q < 1/2_q));
static_assert(!(ratio(max - 1, max) < ratio(max - 2, max - 1)) && ratio(max - 2, max - 1) < ratio(max - 1, max));
static_assert(ratio(-max, 3) < ratio(-max + 1, 3) && ratio(max, max - 1) > 1 && ratio(1, max) > 0);

// A template argument: exact exponents, between < >.
static_assert(exponent<1/3_q>() == ratio(1, 3) && exponent<2>() == 2 && exponent<-1/2_q>() == ratio(-1, 2));
static_assert(std::is_same_v<tag<1/2_q>, tag<2/4_q>> && std::is_same_v<tag<2>, tag<4/2_q>>);
static_assert(!std::is_same_v<tag<1/2_q>, tag<1/3_q>> && std::is_same_v<tag<1/3_q + 1/6_q>, tag<1/2_q>>);

int main() {
    // At run time, a ratio is a read-only constant: its value and members are those computed.
    constexpr ratio third = 1/3_q;
    ratio copy = third;
    copy = 2/6_q;
    return copy == third && copy.num == 1 && copy.den == 3 ? 0 : 1;
}
