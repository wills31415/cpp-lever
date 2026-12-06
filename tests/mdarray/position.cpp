// Positions and displacements (design/decisions.md S21): the affine model refused or accepted at
// compile time, construction and conversions, the operations at the limits of their types, the
// orders, concat, norms, the Euclidean division, contains, wrap and clamp, access by a position.
#include <lever/mdarray.hpp>

#include "../support/check.hpp"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace {

using lever::mddisplacement;
using lever::mdposition;

using P2 = mdposition<2>;
using D2 = mddisplacement<2>;

template <class A, class B>
concept addable = requires(A a, B b) { a + b; };
template <class A, class B>
concept subtractable = requires(A a, B b) { a - b; };
template <class A, class B>
concept multipliable = requires(A a, B b) { a * b; };
template <class A, class B>
concept divisible = requires(A a, B b) { a / b; };
template <class A, class B>
concept remaindered = requires(A a, B b) { a % b; };
template <class A, class B>
concept equality_comparable = requires(A a, B b) { a == b; };
template <class A, class B>
concept ordered = requires(A a, B b) { a < b; };
template <class A>
concept negatable = requires(A a) { -a; };
template <class A>
concept incrementable = requires(A a) { ++a; };
template <class A, class B>
concept partially_ordered = requires(A a, B b) { all_less(a, b); };

// The affine model: only its operations exist.
static_assert(!addable<P2, P2>, "position + position");
static_assert(!negatable<P2>, "-position");
static_assert(!multipliable<int, P2> && !multipliable<P2, int>, "integer times position");
static_assert(!divisible<P2, int> && !remaindered<P2, int>, "position / integer, position % integer");
static_assert(!incrementable<P2> && !incrementable<D2>, "the next position depends on an index set");
static_assert(!addable<P2, int> && !addable<D2, int>, "an integer is not a displacement");
static_assert(!multipliable<D2, D2>, "displacement times displacement");
static_assert(!equality_comparable<P2, D2> && !ordered<P2, D2>, "position and displacement compared");
static_assert(!subtractable<P2, mdposition<3>> && !equality_comparable<P2, mdposition<3>>, "different ranks");
static_assert(!addable<P2, mddisplacement<3>>, "different ranks");
static_assert(addable<P2, D2> && addable<D2, P2> && subtractable<P2, P2> && subtractable<P2, D2> && !subtractable<D2, P2>);
static_assert(multipliable<int, D2> && multipliable<D2, long> && divisible<D2, int> && remaindered<D2, int> && negatable<D2>);
static_assert(!std::is_constructible_v<P2, int> && !std::is_constructible_v<P2, int, int, int>, "exactly N components");
static_assert(!std::is_convertible_v<int, mdposition<1>> && !std::is_convertible_v<int, mddisplacement<1>>);
static_assert(std::is_constructible_v<mdposition<1>, int>);
static_assert(!std::is_constructible_v<P2, D2> && !std::is_constructible_v<D2, P2>, "no conversion between the kinds");
static_assert(!std::is_constructible_v<P2, bool, bool> && !std::is_constructible_v<P2, char, char>, "not indices");
static_assert(!partially_ordered<P2, D2> && partially_ordered<P2, P2> && partially_ordered<D2, D2>);

// Conversions between component types: implicit when lossless.
static_assert(std::is_convertible_v<mdposition<2, int>, mdposition<2, std::size_t>>);
static_assert(!std::is_convertible_v<mdposition<2, std::size_t>, mdposition<2, int>>);
static_assert(std::is_constructible_v<mdposition<2, int>, mdposition<2, std::size_t>>);
static_assert(std::is_convertible_v<mddisplacement<2, int>, mddisplacement<2, long long>>);
static_assert(!std::is_convertible_v<mddisplacement<2, long long>, mddisplacement<2, int>>);

// Deduction and the types of the results.
static_assert(std::is_same_v<decltype(mdposition{2, 1}), mdposition<2, std::size_t>>);
static_assert(std::is_same_v<decltype(mddisplacement{0, -1}), mddisplacement<2, std::ptrdiff_t>>);
static_assert(std::is_same_v<decltype(P2{} - P2{}), mddisplacement<2, std::ptrdiff_t>>);
static_assert(std::is_same_v<decltype(mdposition<2, int>{} - mdposition<2, int>{}), mddisplacement<2, int>>);
static_assert(std::is_same_v<decltype(mdposition<2, int>{} + D2{}), mdposition<2, int>>);
static_assert(std::is_same_v<decltype(mddisplacement<2, int>{} + D2{}), D2>);

constexpr bool affine() {
    P2 const p{2, 1}, q{1, 3};
    D2 const d{0, 1}, e{-3, 0};
    if (!(p - q == D2{1, -2}) || !(q + (p - q) == p) || !(p + d == P2{2, 2}) || !(d + p == P2{2, 2})) return false;
    if (!(p - d == P2{2, 0}) || !(d + e == D2{-3, 1}) || !(d - e == D2{3, 1}) || !(-e == D2{3, 0})) return false;
    if (!(3 * d == D2{0, 3}) || !(e * 2 == D2{-6, 0}) || !(D2{7, -7} / 2 == D2{3, -3}) || !(D2{7, -7} % 2 == D2{1, -1}))
        return false;
    P2 r = p;
    r += D2{1, 1};
    r -= D2{0, 2};
    if (!(r == P2{3, 0})) return false;
    if (!(P2::filled(4) == P2{4, 4}) || !(D2::unit(1) == D2{0, 1}) || !(D2::filled(-2) == D2{-2, -2})) return false;
    // The model of the order: lexicographic and total, componentwise and partial.
    if (!(P2{1, 9} < P2{2, 0}) || !((P2{2, 0} <=> P2{2, 0}) == 0) || !(D2{-1, 5} < D2{0, -5})) return false;
    if (all_less(P2{1, 9}, P2{2, 0}) || !all_less(P2{1, 1}, P2{2, 2}) || !all_less_equal(D2{-1, 0}, D2{-1, 0})) return false;
    // Rank 0: the origin, a single point.
    if (!(mdposition<0>() == mdposition<0>()) || !(mdposition<0>() - mdposition<0>() == mddisplacement<0>())) return false;
    // Built-in arrays, first and last, concat.
    int const raw[3] = {4, 5, 6};
    mdposition const t(raw);
    if (!(t.first<2>() == P2{4, 5}) || !(t.last<1>() == mdposition<1>(6)) || !(concat(p, t.last<1>()) == mdposition{2, 1, 6}))
        return false;
    if (!(concat(d, e, mddisplacement<1>(7)) == mddisplacement{0, 1, -3, 0, 7})) return false;
    return p[0] == 2 && p[1] == 1 && P2::rank() == 2;
}
static_assert(affine());

// Comparisons on the mathematical values, never the trap -1 < 0u.
static_assert(mddisplacement<1, int>(-1) < mddisplacement<1, long long>(0));
static_assert(mdposition<1, unsigned>(3u) == mdposition<1, long>(3));

constexpr bool norms_and_division() {
    mddisplacement const d{3, -4, 0};
    if (norm1(d) != 7 || norm_inf(d) != 4 || norm2_squared(d) != 25) return false;
    // a = q · k + r with 0 ≤ r < |k|, for both signs of k (as lever::integer's).
    for (int a = -9; a <= 9; ++a) {
        for (int k : {-4, -3, -1, 1, 2, 5}) {
            int const q = lever::div_euclid(a, k), r = lever::rem_euclid(a, k);
            if (a != q * k + r || r < 0 || r >= (k < 0 ? -k : k)) return false;
        }
    }
    if (lever::div_euclid(-7, 2) != -4 || lever::rem_euclid(-7, 2) != 1 || lever::rem_euclid(7u, 3u) != 1u) return false;
    return div_euclid(mddisplacement{-7, 7}, 2) == mddisplacement{-4, 3} && rem_euclid(mddisplacement{-7, 7}, 2) == mddisplacement{1, 1};
}
static_assert(norms_and_division());

// Index sets and boundaries.
constexpr bool boundaries() {
    lever::extents<std::size_t, 4, lever::dynamic_extent> const e(5); // 4 × 5
    if (!e.contains(P2{3, 4}) || e.contains(P2{4, 0}) || e.contains(P2{0, 5})) return false;
    if (!e.contains(P2{0, 0}, D2{3, 4}) || e.contains(P2{0, 0}, D2{-1, 0}) || e.contains(P2{3, 4}, D2{1, 0})) return false;
    if (!e.contains(P2{3, 4}, D2{-3, -4}) || !e.contains(P2{9, 0}, D2{-6, 0}) || e.contains(P2{9, 0}, D2{-5, 0})) return false;
    // Periodic: the torus.
    if (!(wrap(P2{3, 4}, D2{1, 1}, e) == P2{0, 0}) || !(wrap(P2{0, 0}, D2{-1, -6}, e) == P2{3, 4})) return false;
    if (!(wrap(P2{9, 12}, e) == P2{1, 2}) || !(wrap(P2{1, 1}, D2{-13, 21}, e) == P2{0, 2})) return false;
    // Replicated: the nearest position.
    if (!(clamp(P2{3, 4}, D2{1, 1}, e) == P2{3, 4}) || !(clamp(P2{1, 1}, D2{-5, 2}, e) == P2{0, 3})) return false;
    if (!(clamp(P2{9, 12}, e) == P2{3, 4}) || !(clamp(P2{9, 0}, D2{-7, 0}, e) == P2{2, 0})) return false;
    return true;
}
static_assert(boundaries());

// Access by a position.
constexpr bool access() {
    lever::mdarray<int, lever::extents<std::size_t, 2, 3>> m{{1, 2, 3}, {4, 5, 6}};
    m[P2{1, 2}] = 7;
    auto const v = m.view();
    return m[1, 2] == 7 && v[P2{0, 1}] == 2 && m.contains(P2{1, 2}) && !m.contains(P2{2, 0}) && v.contains(P2{0, 0});
}
static_assert(access());

} // namespace

int main() {
    LEVER_TEST_CHECK(affine());
    LEVER_TEST_CHECK(norms_and_division());
    LEVER_TEST_CHECK(boundaries());
    LEVER_TEST_CHECK(access());

    // At the limits of the component types: exact where representable.
    constexpr auto big = std::numeric_limits<std::ptrdiff_t>::max();
    constexpr auto least = std::numeric_limits<std::ptrdiff_t>::min();
    mddisplacement<1> const top(big), bottom(least);
    LEVER_TEST_CHECK(top - mddisplacement<1>(big) == mddisplacement<1>(0));
    LEVER_TEST_CHECK(bottom + top == mddisplacement<1>(-1));
    LEVER_TEST_CHECK(norm_inf(top) == big);
    LEVER_TEST_CHECK(mddisplacement<1>(least / 2) * 2 == bottom);
    mdposition<1> const far(static_cast<std::size_t>(big) + 1), origin;
    LEVER_TEST_CHECK(origin - far == bottom); // −(max + 1) = min, representable
    LEVER_TEST_CHECK(far - mdposition<1>(1) == top);
    std::uint8_t const small = 200;
    mdposition<1, std::uint8_t> const near(small);
    LEVER_TEST_CHECK(near + mddisplacement<1>(55) == mdposition<1, std::uint8_t>(255));
    LEVER_TEST_CHECK(lever::div_euclid(least + 1, std::ptrdiff_t(-1)) == big);
    LEVER_TEST_CHECK(lever::rem_euclid(least, std::ptrdiff_t(-1)) == 0);
    LEVER_TEST_CHECK(lever::rem_euclid(least, std::ptrdiff_t(3)) == 1); // −2⁶³ = −(2⁶³ + 1)/3 · 3 + 1...
    return LEVER_TEST_RESULT();
}
