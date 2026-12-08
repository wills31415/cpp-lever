// Named expressions (design/decisions.md S26, G): `auto` names an expression, evaluated at each use with
// the values of that moment; it is an operand like a named array (borrowed) and copies what it holds.
// In the index notation a name closes its axes: a named expression is its value with every axis
// summed, which enters a statement as a scalar.
#include <lever/mdarray.hpp>

#include "../support/check.hpp"

#include <cstddef>

namespace {

using vector = lever::mdarray<double, lever::dims<1>>;

vector make(std::size_t n, double first) {
    vector v(n);
    for (std::size_t k = 0; k < n; ++k) v[k] = first + static_cast<double>(k);
    return v;
}

// Whole arrays: a live formula.
void whole_arrays() {
    vector a = make(4, 1.0), b = make(4, 10.0);
    auto e = a + b;                       // nothing computed
    vector c = e;                         // computed here
    LEVER_TEST_CHECK(c[0] == 11.0 && c[3] == 17.0);
    a[0] = 100.0;                         // e sees it: evaluated at each use
    c = e;
    LEVER_TEST_CHECK(c[0] == 110.0);
    // An operand like a named array: e * e + a, borrowed, in one loop.
    vector d = e * e + a;
    LEVER_TEST_CHECK(d[1] == (2.0 + 11.0) * (2.0 + 11.0) + 2.0);
    // A copy holds the same borrowed arrays; a temporary is owned and copied.
    auto f = e;
    vector g = f;
    LEVER_TEST_CHECK(g == c);
    auto h = a + make(4, 0.5);            // owns the temporary
    auto h2 = h;
    vector hv = h2;
    LEVER_TEST_CHECK(hv[1] == 2.0 + 1.5);
    LEVER_TEST_CHECK(lever::sum(e) == 110.0 + 13.0 + 15.0 + 17.0);
    // Indexing a named expression: (a + b)[i].
    auto [i] = lever::axis<1>();
    vector r(4);
    r[i] = e[i] * 2.0;
    LEVER_TEST_CHECK(r[3] == 34.0);
}

// The index notation: a name closes its axes.
void index_notation() {
    auto [i, j] = lever::axis<2>();
    vector x = make(3, 1.0), y = make(3, 2.0);  // 1 2 3, 2 3 4
    auto dot = x[j] * y[j];                      // Σ_j x_j y_j = 2 + 6 + 12 = 20, computed at its use
    double const s = dot;
    LEVER_TEST_CHECK(s == 20.0);
    vector r(3);
    r[i] = dot * x[i];                           // the value 20 broadcast: the j of dot is closed
    LEVER_TEST_CHECK(r[0] == 20.0 && r[2] == 60.0);
    r[j] = dot;                                  // a new j: r_j = Σ_k x_k y_k
    LEVER_TEST_CHECK(r[1] == 20.0);
    x[0] = 0.0;                                  // evaluated at each use
    double const t = dot;
    LEVER_TEST_CHECK(t == 18.0);
}

} // namespace

int main() {
    whole_arrays();
    index_notation();
    return LEVER_TEST_RESULT();
}
