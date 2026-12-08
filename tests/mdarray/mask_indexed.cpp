// Comparisons and masks in the index notation (design/decisions.md S22), against the hand-written
// loop: comparisons at each position (== included), Iverson brackets, connectives, where with
// arrays and axes, min and max, the reductions all, any, count, argmin and argmax along axes (the
// first position, the first NaN), empty lengths, integers on their values, rationals, constant
// evaluation.
#include <lever/mdarray.hpp>
#include <lever/rational.hpp>

#include "../support/check.hpp"

#include <cstddef>
#include <limits>
#include <type_traits>

namespace {

using matrix = lever::mdarray<double, lever::dims<2>>;
using vector = lever::mdarray<double, lever::dims<1>>;
using truths = lever::mdarray<bool, lever::dims<1>>;
using position_row = lever::mdarray<std::ptrdiff_t, lever::dims<1>>;

constexpr bool constant() {
    auto [i, j] = lever::axis<2>();
    lever::mdarray<int, lever::extents<std::size_t, 2, 3>> const a{{3, -1, 4}, {1, -5, 9}};
    lever::mdarray<std::ptrdiff_t, lever::extents<std::size_t, 2>> best;
    best[i] = lever::argmax[j](a[i, j]);
    lever::mdarray<std::ptrdiff_t, lever::extents<std::size_t, 2>> negatives;
    negatives[i] = lever::count[j](a[i, j] < 0);
    lever::mdarray<int, lever::extents<std::size_t, 2, 3>> upper;
    upper[i, j] = lever::where(i <= j, a[i, j], 0);
    std::ptrdiff_t const lowest = lever::argmin[j](a[1, j]);
    bool const some = lever::any[i, j](a[i, j] == 9);
    return best[0] == 2 && best[1] == 2 && negatives[0] == 1 && negatives[1] == 1 && upper[1, 0] == 0 &&
           upper[1, 1] == -5 && lowest == 1 && some && lever::count[i, j](a[i, j] > 0) == 4;
}
static_assert(constant());

// Dyadic values with few bits, of both signs, with repetitions (ties).
template <class T = double>
lever::mdarray<T, lever::dims<2>> make(std::size_t rows, std::size_t columns, int k) {
    lever::mdarray<T, lever::dims<2>> a(rows, columns);
    for (std::size_t x = 0; x < rows; ++x)
        for (std::size_t y = 0; y < columns; ++y)
            a[x, y] = T(static_cast<int>((7 * x + 13 * y + 5 * static_cast<std::size_t>(k)) % 9) - 4) / T(4);
    return a;
}

template <class T>
void at_each_position() {
    auto [i, j] = lever::axis<2>();
    std::size_t const rows = 5, columns = 7;
    auto const a = make<T>(rows, columns, 1);
    auto const b = make<T>(rows, columns, 2);
    T const s = T(1) / T(4);
    lever::mdarray<bool, lever::dims<2>> less(rows, columns), same(rows, columns), mixed(rows, columns);
    less[i, j] = a[i, j] < b[i, j];
    same[i, j] = a[i, j] == b[i, j];
    mixed[i, j] = (a[i, j] >= s && !(b[i, j] != s)) || a[i, j] <= -s;
    lever::mdarray<T, lever::dims<2>> clipped(rows, columns), lower(rows, columns);
    clipped[i, j] = lever::where(a[i, j] > b[i, j], a[i, j], b[i, j]);
    lower[i, j] = lever::min(a[i, j], s);
    for (std::size_t x = 0; x < rows; ++x)
        for (std::size_t y = 0; y < columns; ++y) {
            LEVER_TEST_CHECK(less[x, y] == (a[x, y] < b[x, y]) && same[x, y] == (a[x, y] == b[x, y]));
            LEVER_TEST_CHECK(mixed[x, y] == ((a[x, y] >= s && !(b[x, y] != s)) || a[x, y] <= -s));
            LEVER_TEST_CHECK(clipped[x, y] == (a[x, y] > b[x, y] ? a[x, y] : b[x, y]));
            LEVER_TEST_CHECK(lower[x, y] == (s < a[x, y] ? s : a[x, y]));
        }
    // Reductions along an axis, per row.
    lever::mdarray<std::ptrdiff_t, lever::dims<1>> counted(rows), first_max(rows), first_min(rows);
    lever::mdarray<bool, lever::dims<1>> every(rows), some(rows);
    counted[i] = lever::count[j](a[i, j] > b[i, j]);
    every[i] = lever::all[j](a[i, j] <= 1);
    some[i] = lever::any[j](a[i, j] == b[i, j]);
    first_max[i] = lever::argmax[j](a[i, j]);
    first_min[i] = lever::argmin[j](a[i, j] - b[i, j]);
    for (std::size_t x = 0; x < rows; ++x) {
        std::ptrdiff_t c = 0;
        bool e = true, o = false;
        std::size_t hi = 0, lo = 0;
        for (std::size_t y = 0; y < columns; ++y) {
            c += a[x, y] > b[x, y] ? 1 : 0;
            e = e && a[x, y] <= 1;
            o = o || a[x, y] == b[x, y];
            if (a[x, hi] < a[x, y]) hi = y;
            if (a[x, y] - b[x, y] < a[x, lo] - b[x, lo]) lo = y;
        }
        LEVER_TEST_CHECK(counted[x] == c && every[x] == e && some[x] == o);
        LEVER_TEST_CHECK(first_max[x] == static_cast<std::ptrdiff_t>(hi) && first_min[x] == static_cast<std::ptrdiff_t>(lo));
    }
    // Entirely bound: a value at once.
    auto const total = lever::count[i, j](a[i, j] < b[i, j]);
    static_assert(std::is_same_v<decltype(total), std::ptrdiff_t const>);
    std::ptrdiff_t expected = 0;
    for (std::size_t x = 0; x < rows; ++x)
        for (std::size_t y = 0; y < columns; ++y) expected += less[x, y] ? 1 : 0;
    LEVER_TEST_CHECK(total == expected && lever::all[i, j](a[i, j] == a[i, j]) && !lever::any[i, j](a[i, j] != a[i, j]));
}

// Iverson brackets, axes compared, broadcasting.
void brackets_and_axes() {
    auto [i, j, k] = lever::axis<3>();
    std::size_t const n = 6;
    auto const a = make(n, n, 3);
    vector x(n), y(n);
    for (std::size_t t = 0; t < n; ++t) {
        x[t] = a[t, 0];
        y[t] = a[t, 1];
    }
    // Σ of the positive terms; Σᵢ [xᵢ < yᵢ] xᵢ yᵢ.
    double const positive = (x[i] > 0) * x[i];
    double const ordered = (x[i] < y[i]) * x[i] * y[i];
    double positive_expected = 0, ordered_expected = 0;
    for (std::size_t t = 0; t < n; ++t) {
        positive_expected += x[t] > 0 ? x[t] : 0;
        ordered_expected += x[t] < y[t] ? x[t] * y[t] : 0;
    }
    LEVER_TEST_CHECK(positive == positive_expected && ordered == ordered_expected);
    // The lower triangle, the identity, a band: axes compared.
    matrix lower(n, n), identity(n, n), band(n, n), outer_max(n, n);
    lower[i, j] = lever::where(i >= j, a[i, j], 0.0);
    identity[i, j] = lever::where(i == j, 1.0, 0.0);
    band[i, j] = (i - j <= 1 && j - i <= 1) * a[i, j];
    outer_max[i, j] = lever::max(x[i], y[j]);
    // max(i, j), min(i, j): the larger and smaller of two positions (S26), axes as values.
    matrix larger(n, n), smaller(n, n);
    larger[i, j] = 1.0 * lever::max(i, j);
    smaller[i, j] = 1.0 * lever::min(i, j);
    for (std::size_t r = 0; r < n; ++r)
        for (std::size_t c = 0; c < n; ++c) {
            LEVER_TEST_CHECK(larger[r, c] == static_cast<double>(r < c ? c : r));
            LEVER_TEST_CHECK(smaller[r, c] == static_cast<double>(r < c ? r : c));
        }
    matrix delta(n, n);
    delta[i, j] = 1.0 * lever::kronecker(i, j);
    LEVER_TEST_CHECK(identity == delta);
    for (std::size_t r = 0; r < n; ++r)
        for (std::size_t c = 0; c < n; ++c) {
            LEVER_TEST_CHECK(lower[r, c] == (r >= c ? a[r, c] : 0.0));
            LEVER_TEST_CHECK(band[r, c] == (r <= c + 1 && c <= r + 1 ? a[r, c] : 0.0));
            LEVER_TEST_CHECK(outer_max[r, c] == (x[r] < y[c] ? y[c] : x[r]));
        }
    // A mask inside a sum along another axis: the number of entries above each row's diagonal entry.
    position_row above(n);
    above[i] = lever::count[j](a[i, j] > a[i, i]);
    for (std::size_t r = 0; r < n; ++r) {
        std::ptrdiff_t c = 0;
        for (std::size_t t = 0; t < n; ++t) c += a[r, t] > a[r, r] ? 1 : 0;
        LEVER_TEST_CHECK(above[r] == c);
    }
    // A sum over the positions where a comparison holds: Σⱼ [aᵢⱼ > 0] aᵢⱼ bⱼₖ.
    matrix product(n, n);
    product[i, k] = (a[i, j] > 0) * a[i, j] * a[j, k];
    for (std::size_t r = 0; r < n; ++r)
        for (std::size_t c = 0; c < n; ++c) {
            double acc = 0;
            for (std::size_t t = 0; t < n; ++t) acc += a[r, t] > 0 ? a[r, t] * a[t, c] : 0.0;
            LEVER_TEST_CHECK(product[r, c] == acc);
        }
}

// argmin, argmax: the first position; the first NaN; integers on their values; empty lengths.
void exceptional_values() {
    auto [i, j] = lever::axis<2>();
    double const nan = std::numeric_limits<double>::quiet_NaN();
    matrix a{{2, -1, 3, -1}, {nan, 0, nan, 5}, {1, 1, 1, 1}};
    position_row lowest(3), highest(3);
    lowest[i] = lever::argmin[j](a[i, j]);
    highest[i] = lever::argmax[j](a[i, j]);
    LEVER_TEST_CHECK(lowest[0] == 1 && highest[0] == 2 && lowest[1] == 0 && highest[1] == 0);
    LEVER_TEST_CHECK(lowest[2] == 0 && highest[2] == 0);
    truths finite(3);
    finite[i] = lever::all[j](a[i, j] == a[i, j]);
    LEVER_TEST_CHECK(finite[0] && !finite[1] && finite[2]);
    LEVER_TEST_CHECK(lever::count[i, j](a[i, j] != a[i, j]) == 2 && lever::count[i, j](a[i, j] < 10.0) == 10);
    // Integers: −1 < 0u at each position.
    lever::mdarray<int, lever::dims<1>> signed_values(3);
    signed_values[0] = -1;
    signed_values[2] = 1;
    truths below(3);
    below[i] = signed_values[i] < 0u;
    LEVER_TEST_CHECK(below[0] && !below[1] && !below[2]);
    // Empty lengths: all holds, any does not, count is 0.
    matrix const empty(3, 0);
    truths every(3), some(3);
    position_row counted(3);
    every[i] = lever::all[j](empty[i, j] > 0);
    some[i] = lever::any[j](empty[i, j] > 0);
    counted[i] = lever::count[j](empty[i, j] > 0);
    LEVER_TEST_CHECK(every[0] && every[2] && !some[1] && counted[0] == 0);
}

} // namespace

int main() {
    LEVER_TEST_CHECK(constant());
    at_each_position<double>();
    at_each_position<lever::rational>();
    brackets_and_axes();
    exceptional_values();
    return LEVER_TEST_RESULT();
}
