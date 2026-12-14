// The elementary functions on arrays and in the index notation (design/decisions.md S26, point 4; S35):
// the three writings of an image of a family give the same bits, the functions' own.
#include <lever/elementary_functions>
#include <lever/mdarray> // after the functions: the order does not matter (S53)

#include "../support/check.hpp"

#include <cstddef>
#include <type_traits>
#include <utility>

namespace {

using vector = lever::mdarray<double, lever::dims<1>>;
using matrix = lever::mdarray<double, lever::dims<2>>;

void equivalences() {
    auto [i, j] = lever::axis<2>();
    std::size_t const n = 9;
    vector x(n), y(n);
    for (std::size_t k = 0; k < n; ++k) {
        x[k] = static_cast<double>(k) * 0.25 - 1.0;
        y[k] = static_cast<double>(k) + 1.0;
    }
    vector a = lever::exp(x);                 // whole arrays
    vector b(n), c(n);
    b[i] = lever::exp(x[i]);                  // the index notation
    static_assert(lever::detail::md::calls_a_function_v<decltype(lever::exp(x[i]) + x[i])>);
    c[i] = lever::exp(x)[i];                  // a whole-array expression indexed
    for (std::size_t k = 0; k < n; ++k) {
        LEVER_TEST_CHECK(a[k] == lever::exp(x[k]) && b[k] == a[k] && c[k] == a[k]);
    }
    // Binary functions, with arrays or scalars on either side.
    vector p = lever::pow(y, 2.0), q = lever::atan2(x, y);
    for (std::size_t k = 0; k < n; ++k) {
        LEVER_TEST_CHECK(p[k] == lever::pow(y[k], 2.0) && q[k] == lever::atan2(x[k], y[k]));
    }
    // Composed in one loop with the operators; a named expression is a live formula.
    auto e = lever::log1p(lever::exp(x)) * 2.0;
    vector f = e;
    LEVER_TEST_CHECK(f[3] == lever::log1p(lever::exp(x[3])) * 2.0);
    // Axes as values: h_{ij} = exp(−(i + j)/2).
    matrix h(3, 3);
    h[i, j] = lever::exp(-0.5 * (i + j));
    LEVER_TEST_CHECK(h[1, 2] == lever::exp(-1.5));
    // Softmax, a sum along j inside the denominator.
    vector soft(n);
    soft[i] = lever::exp(x[i]) / lever::sum[j](lever::exp(x[j]));
    double total = 0;
    for (std::size_t k = 0; k < n; ++k) total += soft[k];
    LEVER_TEST_CHECK(total > 1 - 0x1p-50 && total < 1 + 0x1p-50);
}

// On numbers, the functions are unchanged; on a family they are lazy expressions.
static_assert(std::is_same_v<decltype(lever::exp(1.0)), double>);
static_assert(lever::detail::md::expression<decltype(lever::exp(std::declval<vector const&>()))>);
// A loop that calls a function gets no forced vectorization (Clang 23 reports one it cannot do).
static_assert(lever::detail::md::calls_a_function_v<decltype(lever::exp(std::declval<vector const&>()) * 2.0)>);
static_assert(!lever::detail::md::calls_a_function_v<decltype(std::declval<vector const&>() * 2.0)>);

} // namespace

int main() {
    equivalences();
    return LEVER_TEST_RESULT();
}
