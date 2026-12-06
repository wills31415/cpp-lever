// Comparisons and masks of whole arrays (design/decisions.md S22): every comparison, connective,
// where, min and max against the hand-written loop, on doubles and rationals; == stays the equality
// of two arrays; integers compared on their values; all, any, count; argmin and argmax (the first
// position in row-major order, whatever the layout; the first NaN); NaN and signed zeros; shapes;
// aliasing; constant evaluation.
#include <lever/mdarray.hpp>
#include <lever/rational.hpp>

#include "../support/check.hpp"

#include <cmath>
#include <cstddef>
#include <limits>
#include <type_traits>

namespace {

using matrix = lever::mdarray<double, lever::dims<2>>;
using vector = lever::mdarray<double, lever::dims<1>>;
using mask_matrix = lever::mdarray<bool, lever::dims<2>>;

constexpr bool constant() {
    lever::mdarray<int, lever::extents<std::size_t, 2, 3>> const a{{3, -1, 4}, {1, -5, 9}};
    lever::mdarray<int, lever::extents<std::size_t, 2, 3>> const b{{2, 7, 1}, {8, -5, 8}};
    lever::mdarray const less = a < b;
    lever::mdarray const same = lever::equal(a, b);
    lever::mdarray const clipped = lever::where(a > 0, a, 0);
    lever::mdarray const largest = lever::max(a, b);
    auto const lowest = lever::argmin(a);
    auto const highest = lever::argmax(a - b);
    return less[0, 1] && !less[0, 0] && same[1, 1] && !same[0, 0] && clipped[0, 1] == 0 && clipped[1, 2] == 9 &&
           largest[0, 1] == 7 && lowest == lever::mdposition<2>{1, 1} && highest == lever::mdposition<2>{0, 2} &&
           lever::count(a < 0) == 2 && lever::all(a < 10) && !lever::any(a > 9) && lever::any(!(a < b) && (a > 2));
}
static_assert(constant());

// Dyadic values with few bits, of both signs, with repetitions (ties).
double entry(std::size_t x, std::size_t y, int k) {
    return static_cast<double>(static_cast<int>((7 * x + 13 * y + 5 * static_cast<std::size_t>(k)) % 9) - 4) / 4;
}

template <class T = double>
lever::mdarray<T, lever::dims<2>> make(std::size_t rows, std::size_t columns, int k) {
    lever::mdarray<T, lever::dims<2>> a(rows, columns);
    for (std::size_t x = 0; x < rows; ++x)
        for (std::size_t y = 0; y < columns; ++y) a[x, y] = T(static_cast<int>(entry(x, y, k) * 4)) / T(4);
    return a;
}

// The elements of a mask against those of a function of the position.
template <class Mask, class F>
bool holds_where(Mask const& m, F f) {
    for (std::size_t x = 0; x < m.extent(0); ++x)
        for (std::size_t y = 0; y < m.extent(1); ++y)
            if (m[x, y] != f(x, y)) return false;
    return true;
}

template <class T>
void comparisons() {
    std::size_t const rows = 5, columns = 7;
    auto const a = make<T>(rows, columns, 1);
    auto const b = make<T>(rows, columns, 2);
    T const s = T(1) / T(4);
    using mask_type = lever::mdarray<bool, lever::dims<2>>;
    mask_type const less = a < b, less_equal = a <= s, greater = s > b, greater_equal = a >= b;
    mask_type const same = lever::equal(a, b), different = lever::not_equal(a, s);
    LEVER_TEST_CHECK(holds_where(less, [&](std::size_t x, std::size_t y) { return a[x, y] < b[x, y]; }));
    LEVER_TEST_CHECK(holds_where(less_equal, [&](std::size_t x, std::size_t y) { return a[x, y] <= s; }));
    LEVER_TEST_CHECK(holds_where(greater, [&](std::size_t x, std::size_t y) { return s > b[x, y]; }));
    LEVER_TEST_CHECK(holds_where(greater_equal, [&](std::size_t x, std::size_t y) { return a[x, y] >= b[x, y]; }));
    LEVER_TEST_CHECK(holds_where(same, [&](std::size_t x, std::size_t y) { return a[x, y] == b[x, y]; }));
    LEVER_TEST_CHECK(holds_where(different, [&](std::size_t x, std::size_t y) { return a[x, y] != s; }));
    // The connectives, both operands evaluated.
    mask_type const both = (a < b) && !(a > s), either = (a < 0) || lever::equal(b, s);
    LEVER_TEST_CHECK(holds_where(both, [&](std::size_t x, std::size_t y) { return a[x, y] < b[x, y] && !(a[x, y] > s); }));
    mask_type const neither = !((a < 0) || (b < 0));
    LEVER_TEST_CHECK(holds_where(either, [&](std::size_t x, std::size_t y) { return a[x, y] < 0 || b[x, y] == s; }));
    LEVER_TEST_CHECK(holds_where(neither, [&](std::size_t x, std::size_t y) { return !(a[x, y] < 0 || b[x, y] < 0); }));
    // where, min, max.
    lever::mdarray<T, lever::dims<2>> const clipped = lever::where(a > 0, a, 0);
    lever::mdarray<T, lever::dims<2>> const lower = lever::min(a, b), upper = lever::max(s, b);
    for (std::size_t x = 0; x < rows; ++x)
        for (std::size_t y = 0; y < columns; ++y) {
            LEVER_TEST_CHECK(clipped[x, y] == (a[x, y] > 0 ? a[x, y] : T(0)));
            LEVER_TEST_CHECK(lower[x, y] == (b[x, y] < a[x, y] ? b[x, y] : a[x, y]));
            LEVER_TEST_CHECK(upper[x, y] == (s < b[x, y] ? b[x, y] : s));
        }
    // Reductions of masks; an Iverson bracket in a numeric operation.
    std::ptrdiff_t positive = 0;
    T positive_sum = T(0);
    bool every = true, some = false;
    for (std::size_t x = 0; x < rows; ++x)
        for (std::size_t y = 0; y < columns; ++y) {
            if (a[x, y] > 0) {
                ++positive;
                positive_sum += a[x, y];
            }
            every = every && a[x, y] <= b[x, y] + 2;
            some = some || a[x, y] == b[x, y];
        }
    LEVER_TEST_CHECK(lever::count(a > 0) == positive);
    LEVER_TEST_CHECK(lever::sum(lever::where(a > 0, a, 0)) == positive_sum);
    if constexpr (std::is_floating_point_v<T>) {
        LEVER_TEST_CHECK(lever::sum((a > 0) * a) == positive_sum); // machine numbers take a bool as 0 or 1
    }
    LEVER_TEST_CHECK(lever::all(a <= b + 2) == every && lever::any(lever::equal(a, b)) == some);
    // == of two arrays is one bool (a regular type).
    static_assert(std::is_same_v<decltype(a == b), bool>);
    LEVER_TEST_CHECK(!(a == b) && a == a && lever::all(lever::equal(a, a)));
}

// argmin and argmax: the first position in row-major order, whatever the layout and the operand.
void extrema() {
    vector v(6);
    double const values_in_order[6] = {2, -1, 3, -1, 3, 0};
    for (std::size_t t = 0; t < 6; ++t) v[t] = values_in_order[t];
    LEVER_TEST_CHECK(lever::argmin(v) == lever::mdposition<1>(1) && lever::argmax(v) == lever::mdposition<1>(2));
    LEVER_TEST_CHECK(v[lever::argmax(v)] == lever::max(v) && v[lever::argmin(v)] == lever::min(v));
    // Equal minima at (0, 1) and (1, 0): (0, 1) first in row-major order, in both layouts, although
    // (1, 0) comes first in the storage of layout_left.
    matrix const right{{1, 0}, {0, 1}};
    lever::mdarray<double, lever::dims<2>, lever::layout_left> const left(right);
    LEVER_TEST_CHECK(left.data()[1] == 0 && lever::argmin(left) == lever::mdposition<2>{0, 1});
    LEVER_TEST_CHECK(lever::argmin(right) == lever::mdposition<2>{0, 1} && lever::argmax(left) == lever::mdposition<2>{0, 0});
    // Of a view and of an expression.
    lever::mdarray_view<double const, lever::dims<2>, lever::layout_left> const transposed(right.data(), 2, 2);
    LEVER_TEST_CHECK(lever::argmax(transposed - right * 2) == lever::mdposition<2>{0, 1});
    auto const a = make(9, 11, 3);
    auto const best = lever::argmax(a * a);
    std::size_t first_x = 0, first_y = 0;
    for (std::size_t x = 0; x < 9; ++x)
        for (std::size_t y = 0; y < 11; ++y)
            if (a[x, y] * a[x, y] > a[first_x, first_y] * a[first_x, first_y]) {
                first_x = x;
                first_y = y;
            }
    LEVER_TEST_CHECK(best == lever::mdposition<2>{first_x, first_y});
    // Index type: the position is of the extents' index type.
    lever::mdarray<int, lever::extents<int, 3>> const small{};
    static_assert(std::is_same_v<decltype(lever::argmin(small)), lever::mdposition<1, int>>);
    static_assert(std::is_same_v<decltype(lever::count(small > 0)), int>);
    static_assert(std::is_same_v<decltype(lever::count(a > 0)), std::make_signed_t<std::size_t>>);
}

// IEEE 754: a comparison with a NaN is false except ≠; min, max, argmin and argmax let the first NaN
// win; min and max of equal values give the first (signed zeros).
void exceptional_values() {
    double const nan = std::numeric_limits<double>::quiet_NaN();
    vector v(5);
    double const values_in_order[5] = {3, 1, nan, nan, 0};
    for (std::size_t t = 0; t < 5; ++t) v[t] = values_in_order[t];
    lever::mdarray const less = v < 2.0, same = lever::equal(v, v), different = lever::not_equal(v, v);
    LEVER_TEST_CHECK(!less[0] && less[1] && !less[2] && !less[3] && less[4]);
    LEVER_TEST_CHECK(same[0] && !same[2] && !different[0] && different[2] && different[3]);
    LEVER_TEST_CHECK(!(v == v)); // the equality of two arrays is that of their elements
    LEVER_TEST_CHECK(lever::argmin(v) == lever::mdposition<1>(2) && lever::argmax(v) == lever::mdposition<1>(2));
    vector const lower = lever::min(v, 2.0), upper = lever::max(2.0, v);
    LEVER_TEST_CHECK(lower[0] == 2 && lower[1] == 1 && std::isnan(lower[2]) && std::isnan(upper[3]) && upper[4] == 2);
    vector first_nan(3);
    first_nan[0] = nan;
    LEVER_TEST_CHECK(lever::argmax(first_nan) == lever::mdposition<1>(0) && lever::argmin(first_nan) == lever::mdposition<1>(0));
    vector const clean = lever::where(lever::not_equal(v, v), 0.0, v);
    LEVER_TEST_CHECK(clean[2] == 0 && clean[3] == 0 && clean[0] == 3 && lever::all(lever::equal(clean, clean)));
    // Signed zeros: equal, so the first is kept.
    vector zeros(2);
    zeros[0] = 0.0;
    zeros[1] = -0.0;
    vector const lowest = lever::min(zeros, -0.0), highest = lever::max(-0.0, zeros);
    LEVER_TEST_CHECK(!std::signbit(lowest[0]) && std::signbit(lowest[1]) && std::signbit(highest[0]));
    LEVER_TEST_CHECK(lever::argmin(zeros) == lever::mdposition<1>(0) && lever::argmax(zeros) == lever::mdposition<1>(0));
    LEVER_TEST_CHECK(lever::all(lever::equal(zeros, 0.0)));
}

// Integers on their values: −1 < 0u, and the extremes of the types.
void integers() {
    lever::mdarray<int, lever::dims<1>> signed_values(4);
    signed_values[0] = -1;
    signed_values[1] = 0;
    signed_values[2] = 1;
    signed_values[3] = std::numeric_limits<int>::min();
    lever::mdarray const below = signed_values < 0u, same = lever::equal(signed_values, 4294967295u);
    LEVER_TEST_CHECK(below[0] && !below[1] && !below[2] && below[3] && lever::count(same) == 0);
    lever::mdarray<unsigned long long, lever::dims<1>> huge(2);
    huge[0] = std::numeric_limits<unsigned long long>::max();
    huge[1] = 3;
    lever::mdarray const greater = huge > -1, at_most = huge <= 3ll;
    LEVER_TEST_CHECK(greater[0] && greater[1] && !at_most[0] && at_most[1]);
    lever::mdarray const lowest = lever::min(signed_values, 0ll);
    static_assert(std::is_same_v<decltype(lowest), lever::mdarray<long long, lever::dims<1>> const>);
    LEVER_TEST_CHECK(lowest[0] == -1 && lowest[2] == 0 && lowest[3] == std::numeric_limits<int>::min());
}

} // namespace

int main() {
    LEVER_TEST_CHECK(constant());
    comparisons<double>();
    comparisons<lever::rational>();
    extrema();
    exceptional_values();
    integers();

    // Empty arrays: all holds, any does not, count is 0.
    vector const empty;
    LEVER_TEST_CHECK(lever::all(empty > 0) && !lever::any(empty > 0) && lever::count(empty > 0) == 0);

    // Dynamic shapes that differ: the result does not exist.
    matrix const a(2, 3), b(3, 2);
    bool thrown = false;
    try {
        mask_matrix const m = a < b;
        (void)m;
    } catch (lever::shape_mismatch const&) {
        thrown = true;
    }
    LEVER_TEST_CHECK(thrown);

    // Aliasing: in place when read at the positions written; through new storage otherwise.
    matrix x{{1, -2, 3}, {-4, 5, -6}, {7, -8, 9}};
    double const* const storage = x.data();
    x = lever::where(x > 0, x, -x / 2);
    LEVER_TEST_CHECK(x.data() == storage && x == matrix{{1, 1, 3}, {2, 5, 3}, {7, 4, 9}});
    lever::mdarray_view<double const, lever::dims<2>, lever::layout_left> const t(x.data(), 3, 3);
    x = lever::max(x, t); // the symmetric part above: max(x, xᵀ)
    LEVER_TEST_CHECK(x == matrix{{1, 2, 7}, {2, 5, 4}, {7, 4, 9}});

    // A mask computed once, then used as an array.
    mask_matrix const positive = x > 4;
    matrix const kept = lever::where(positive, x, 0.0);
    LEVER_TEST_CHECK(lever::count(positive) == 4 && lever::sum(kept) == 7 + 5 + 7 + 9);
    return LEVER_TEST_RESULT();
}
