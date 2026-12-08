// Positions and counts written into floating point (design/decisions.md S26 A.4, F2; S38): their
// range is known from the lengths, checked once per statement against the exact integers of the type.
#include <lever/mdarray.hpp>

#include "../support/check.hpp"

#include <cstddef>
#include <cstdint>

namespace {

using vector = lever::mdarray<double, lever::dims<1>>;
using matrix = lever::mdarray<double, lever::dims<2>>;
using small_floats = lever::mdarray<float, lever::dims<1>>;
using integers = lever::mdarray<std::int64_t, lever::dims<1>>;

constexpr bool constant() {
    auto [i, j] = lever::axis<2>();
    lever::mdarray<double, lever::extents<std::size_t, 3, 4>> h;
    h[i, j] = 2 * i + j - 1;
    return h[2, 3] == 6 && h[0, 0] == -1;
}
static_assert(constant());

void positions() {
    auto [i, j] = lever::axis<2>();
    vector a(5);
    a[i] = i;
    for (std::size_t k = 0; k < 5; ++k) LEVER_TEST_CHECK(a[k] == static_cast<double>(k));
    matrix h(3, 4);
    h[i, j] = lever::max(i, j) * 10 - i * j;
    for (std::size_t x = 0; x < 3; ++x)
        for (std::size_t y = 0; y < 4; ++y)
            LEVER_TEST_CHECK(h[x, y] == static_cast<double>((x > y ? x : y) * 10 - x * y));
    // A count along an axis, and a sum of positions.
    matrix m{{1, -2, 3}, {-4, -5, 6}};
    vector c(2);
    c[i] = lever::count[j](m[i, j] > 0);
    LEVER_TEST_CHECK(c[0] == 2 && c[1] == 1);
}

// What stays refused: data of int64 (not a position), a truth value; lever::cast says the
// conversion.
template <class V, class W, class I>
constexpr bool refusals(V& v, W& w, I& n) {
    auto [i, j] = lever::axis<2>();
    static_assert(requires { v[i] = i; } && requires { w[i] = 3 * i; });
    static_assert(!requires { v[i] = n[i]; }, "an int64 element is data, not a position");
    static_assert(!requires { v[i] = i > 0; }, "a truth value is no number");
    static_assert(!requires { v[i] = n[i] + i; }, "data and positions: cast it");
    static_assert(requires { v[i] = lever::cast<double>(n[i] + i); });
    static_cast<void>(j);
    static_assert(!requires { n[i] = 0.5 * i; }, "a double into an int64 stays refused");
    return true;
}

} // namespace

int main() {
    LEVER_TEST_CHECK(constant());
    vector v(3);
    small_floats w(3);
    integers n(3);
    LEVER_TEST_CHECK(refusals(v, w, n));
    positions();
    return LEVER_TEST_RESULT();
}
