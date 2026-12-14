// The special functions on arrays and in the index notation (design/decisions.md S35): the same values
// as on the elements, with the tag lever::approximate.
#include <lever/mdarray> // before the functions: the order does not matter (S53)
#include <lever/special_functions>

#include "../support/check.hpp"

#include <cstddef>

namespace {

using vector = lever::mdarray<double, lever::dims<1>>;

void pointwise() {
    auto [i] = lever::axis<1>();
    std::size_t const n = 7;
    vector x(n), a(n);
    for (std::size_t k = 0; k < n; ++k) {
        x[k] = static_cast<double>(k) * 0.5;
        a[k] = static_cast<double>(k) + 0.5;
    }
    vector p = lever::erfc(x, lever::approximate);
    vector q(n), r(n);
    q[i] = lever::erfc(x[i], lever::approximate);
    r[i] = lever::gamma_p(a[i], x[i], lever::approximate);
    vector s = lever::ibeta(2.0, 3.0, x * 0.1, lever::approximate);
    for (std::size_t k = 0; k < n; ++k) {
        LEVER_TEST_CHECK(p[k] == lever::erfc(x[k], lever::approximate) && q[k] == p[k]);
        LEVER_TEST_CHECK(r[k] == lever::gamma_p(a[k], x[k], lever::approximate));
        LEVER_TEST_CHECK(s[k] == lever::ibeta(2.0, 3.0, x[k] * 0.1, lever::approximate));
    }
}

// Without the tag the reference is asked for, on arrays as on numbers.
template <class T>
concept erf_untagged = requires(T const& x) { lever::erf(x); };
static_assert(!erf_untagged<vector>);

} // namespace

int main() {
    pointwise();
    return LEVER_TEST_RESULT();
}
