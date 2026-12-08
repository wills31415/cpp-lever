// The index notation (design/decisions.md S21): the examples of the old design's table of sums,
// each against the hand-written loop, on doubles (dyadic values with few bits, or sums of fewer
// than 8 terms: the same bits whatever the order and the contraction) and on exact rationals;
// broadcasting, the diagonal, sections, compound assignments, axes as values, δ, functions,
// reductions along axes, aliasing, temporaries, layouts, shapes, constant evaluation.
#include <lever/mdarray.hpp>
#include <lever/rational.hpp>

#include "../support/check.hpp"

#include <cstddef>
#include <type_traits>

namespace {

using matrix = lever::mdarray<double, lever::dims<2>>;
using vector = lever::mdarray<double, lever::dims<1>>;
using cube = lever::mdarray<double, lever::dims<3>>;

// Dyadic values with few bits: every product and sum below is exact.
template <class T = double>
T entry(std::size_t a, std::size_t b, std::size_t c, int k) {
    return T(static_cast<int>((7 * a + 13 * b + 3 * c + 5 * static_cast<std::size_t>(k)) % 23) - 11) / T(4);
}

template <class T = double>
lever::mdarray<T, lever::dims<2>> make_matrix(std::size_t rows, std::size_t columns, int k) {
    lever::mdarray<T, lever::dims<2>> m(rows, columns);
    for (std::size_t a = 0; a < rows; ++a)
        for (std::size_t b = 0; b < columns; ++b) m[a, b] = entry<T>(a, b, 0, k);
    return m;
}

vector make_vector(std::size_t n, int k) {
    vector v(n);
    for (std::size_t a = 0; a < n; ++a) v[a] = entry(a, 0, 0, k);
    return v;
}

cube make_cube(std::size_t n0, std::size_t n1, std::size_t n2, int k) {
    cube t(n0, n1, n2);
    for (std::size_t a = 0; a < n0; ++a)
        for (std::size_t b = 0; b < n1; ++b)
            for (std::size_t c = 0; c < n2; ++c) t[a, b, c] = entry(a, b, c, k);
    return t;
}

// Matrix product, affine map, norm, trace, bilinear form.
template <class T>
void products() {
    using namespace lever::axes;
    std::size_t const rows = 5, inner = 9, columns = 3;
    auto const a = make_matrix<T>(rows, inner, 1);
    auto const b = make_matrix<T>(inner, columns, 2);
    lever::mdarray<T, lever::dims<2>> c(rows, columns);
    c[i, k] = a[i, j] * b[j, k];
    for (std::size_t x = 0; x < rows; ++x)
        for (std::size_t z = 0; z < columns; ++z) {
            T acc = T(0);
            for (std::size_t y = 0; y < inner; ++y) acc += a[x, y] * b[y, z];
            LEVER_TEST_CHECK(c[x, z] == acc);
        }
    auto const square = make_matrix<T>(inner, inner, 3);
    auto const x = make_matrix<T>(inner, 1, 4), w = make_matrix<T>(inner, 1, 5);
    lever::mdarray<T, lever::dims<1>> y(inner);
    y[p] = square[p, q] * x[q, 0] + w[p, 0];
    T bilinear_expected = T(0), norm_expected = T(0), trace_expected = T(0);
    for (std::size_t row = 0; row < inner; ++row) {
        T acc = T(0);
        for (std::size_t t = 0; t < inner; ++t) {
            acc += square[row, t] * x[t, 0];
            bilinear_expected += x[row, 0] * square[row, t] * w[t, 0];
        }
        LEVER_TEST_CHECK(y[row] == acc + w[row, 0]);
        norm_expected += x[row, 0] * x[row, 0];
        trace_expected += square[row, row];
    }
    T const norm = x[i, 0] * x[i, 0];
    T const trace = square[i, i];
    T const bilinear = x[p, 0] * square[p, q] * w[q, 0];
    LEVER_TEST_CHECK(norm == norm_expected && trace == trace_expected && bilinear == bilinear_expected);
}

// Diagonal, broadcasting, rows scaled, sections, compound assignments, axes as values, δ.
void elementwise() {
    auto [i, j, k] = lever::axis<3>();
    std::size_t const n = 6;
    matrix const a = make_matrix(n, n, 1);
    vector d(n);
    d[i] = a[i, i];
    matrix scaled(n, n);
    scaled[i, j] = d[i] * a[i, j];
    matrix outer(n, n);
    vector const u = make_vector(n, 2), v = make_vector(n, 3);
    outer[i, j] = u[i] + v[j];
    for (std::size_t x = 0; x < n; ++x) {
        LEVER_TEST_CHECK(d[x] == a[x, x]);
        for (std::size_t y = 0; y < n; ++y) {
            LEVER_TEST_CHECK(scaled[x, y] == a[x, x] * a[x, y]);
            LEVER_TEST_CHECK(outer[x, y] == u[x] + v[y]);
        }
    }
    matrix m = a;
    m[i, i] = 1.0;            // the diagonal
    m[1, j] = v[j];           // a row
    m[i, 0] = 0.0;            // a column
    m[i, j] *= u[i];          // i is on the left: never summed
    m[i, j] -= 0.5;
    for (std::size_t x = 0; x < n; ++x)
        for (std::size_t y = 0; y < n; ++y) {
            double e = x == y ? 1.0 : a[x, y];
            if (x == 1) e = v[y];
            if (y == 0) e = 0.0;
            LEVER_TEST_CHECK(m[x, y] == e * u[x] - 0.5);
        }
    matrix h(n, n);
    h[i, j] = 1.0 / (i + j + 1);
    vector grid(n);
    grid[i] = 0.25 + 0.5 * i;
    matrix hooke(3, 3);
    matrix const strain = make_matrix(3, 3, 4);
    double const lambda = 0.75, mu = 1.5;
    hooke[i, j] = lambda * strain[k, k] * lever::kronecker(i, j) + 2 * mu * strain[i, j];
    double const trace = strain[0, 0] + strain[1, 1] + strain[2, 2];
    for (std::size_t x = 0; x < n; ++x) {
        LEVER_TEST_CHECK(grid[x] == 0.25 + 0.5 * static_cast<double>(x));
        for (std::size_t y = 0; y < n; ++y) LEVER_TEST_CHECK(h[x, y] == 1.0 / static_cast<double>(x + y + 1));
    }
    for (std::size_t x = 0; x < 3; ++x)
        for (std::size_t y = 0; y < 3; ++y)
            LEVER_TEST_CHECK(hooke[x, y] == lambda * trace * (x == y ? 1 : 0) + 2 * mu * strain[x, y]);
    // −i, i − j: exact signed positions.
    lever::mdarray<std::ptrdiff_t, lever::dims<2>> difference(3, 4);
    difference[i, j] = i - j * 2 + -i;
    LEVER_TEST_CHECK(difference[2, 3] == -6 && difference[0, 0] == 0);
}

// Fields: computed at each point p.
void fields() {
    auto [p, i, j, q] = lever::axis<4>();
    std::size_t const points = 11, n = 3;
    cube const g = make_cube(points, n, n, 1), du = make_cube(points, n, n, 2);
    matrix const v = make_matrix(points, n, 3), u = make_matrix(points, n, 4);
    vector n2(points);
    n2[p] = g[p, i, j] * v[p, i] * v[p, j];
    matrix acceleration(points, n);
    acceleration[p, i] = u[p, j] * du[p, i, j];
    for (std::size_t x = 0; x < points; ++x) {
        double s = 0;
        for (std::size_t a = 0; a < n; ++a) {
            double t = 0;
            for (std::size_t b = 0; b < n; ++b) {
                s += g[x, a, b] * v[x, a] * v[x, b];
                t += u[x, b] * du[x, a, b];
            }
            LEVER_TEST_CHECK(acceleration[x, a] == t);
        }
        LEVER_TEST_CHECK(n2[x] == s);
    }
    // The same with static component counts (sums of a length known at compile time).
    lever::mdarray<double, lever::extents<std::size_t, lever::dynamic_extent, 3, 3>> gs(points);
    lever::mdarray<double, lever::extents<std::size_t, lever::dynamic_extent, 3>> vs(points);
    for (std::size_t x = 0; x < points; ++x)
        for (std::size_t a = 0; a < n; ++a) {
            vs[x, a] = v[x, a];
            for (std::size_t b = 0; b < n; ++b) gs[x, a, b] = g[x, a, b];
        }
    vector n2s(points);
    n2s[p] = gs[p, i, j] * vs[p, i] * vs[p, j];
    LEVER_TEST_CHECK(n2s == n2);
    // A mass matrix: M[i, j] = Σ_q w[q] φ[i, q] φ[j, q].
    matrix const phi = make_matrix(4, 7, 5);
    vector const weight = make_vector(7, 6);
    matrix mass(4, 4);
    mass[i, j] = weight[q] * phi[i, q] * phi[j, q];
    for (std::size_t a = 0; a < 4; ++a)
        for (std::size_t b = 0; b < 4; ++b) {
            double s = 0;
            for (std::size_t c = 0; c < 7; ++c) s += weight[c] * phi[a, c] * phi[b, c];
            LEVER_TEST_CHECK(mass[a, b] == s);
        }
}

// Functions of the user and explicit reductions along axes.
void functions_and_reductions() {
    auto [i, j] = lever::axis<2>();
    std::size_t const n = 7;
    vector const x = make_vector(n, 1), y = make_vector(n, 2);
    auto const f = lever::vectorize([](double t) { return t * t + 1.0; });
    auto const huber = lever::vectorize([](double a, double b) { return a < b ? b - a : 2 * (a - b); });
    vector soft(n);
    soft[i] = f(x[i]) / lever::sum[j](f(x[j]));
    double total = 0;
    for (std::size_t a = 0; a < n; ++a) total += x[a] * x[a] + 1.0;
    double loss_expected = 0;
    for (std::size_t a = 0; a < n; ++a) {
        LEVER_TEST_CHECK(soft[a] == (x[a] * x[a] + 1.0) / total);
        loss_expected += x[a] < y[a] ? y[a] - x[a] : 2 * (x[a] - y[a]);
    }
    double const loss = huber(x[i], y[i]); // Σ_i: i is summed through the function
    LEVER_TEST_CHECK(loss == loss_expected);
    // The sum is placed where all the written occurrences of j meet (S26): here the product, outside
    // f, although two of them are inside f's argument: Σ_j f(x_j y_j) x_j, not f(Σ_j x_j y_j) · …
    double const outside = f(x[j] * y[j]) * x[j];
    double outside_expected = 0;
    for (std::size_t a = 0; a < n; ++a) outside_expected += (x[a] * y[a] * (x[a] * y[a]) + 1.0) * x[a];
    LEVER_TEST_CHECK(outside == outside_expected);
    // Two occurrences inside f only: the sum is inside f's argument, f(Σ_j x_j y_j).
    double inner = 0;
    for (std::size_t a = 0; a < n; ++a) inner += x[a] * y[a];
    double const inside = f(x[j] * y[j]);
    LEVER_TEST_CHECK(inside == inner * inner + 1.0);
    matrix distance(n, n);
    distance[i, j] = huber(x[i] - x[j], y[i] - y[j]);
    LEVER_TEST_CHECK(distance[2, 5] == ((x[2] - x[5]) < (y[2] - y[5]) ? (y[2] - y[5]) - (x[2] - x[5]) : 2 * ((x[2] - x[5]) - (y[2] - y[5]))));

    matrix const a = make_matrix(5, n, 3);
    vector rows(5), largest(5), smallest(5), product(5);
    rows[i] = lever::sum[j](a[i, j]);
    largest[i] = lever::max[j](a[i, j]);
    smallest[i] = lever::min[j](a[i, j] * 2);
    product[i] = lever::prod[j](a[i, j] + 3);
    for (std::size_t r = 0; r < 5; ++r) {
        double s = 0, m = a[r, 0], l = 2 * a[r, 0], pr = 1;
        for (std::size_t c = 0; c < n; ++c) {
            s += a[r, c];
            m = a[r, c] > m ? a[r, c] : m;
            l = 2 * a[r, c] < l ? 2 * a[r, c] : l;
            pr *= a[r, c] + 3;
        }
        LEVER_TEST_CHECK(rows[r] == s && largest[r] == m && smallest[r] == l && product[r] == pr);
    }
    // Entirely bound: a value at once.
    auto const dot = lever::sum[i](x[i] * y[i]);
    static_assert(std::is_same_v<decltype(dot), double const>);
    double dot_expected = 0, frobenius_expected = 0;
    for (std::size_t c = 0; c < n; ++c) dot_expected += x[c] * y[c];
    for (std::size_t r = 0; r < 5; ++r)
        for (std::size_t c = 0; c < n; ++c) frobenius_expected += a[r, c] * a[r, c];
    double const frobenius = a[i, j] * a[i, j];
    LEVER_TEST_CHECK(dot == dot_expected && frobenius == frobenius_expected && lever::sum[i, j](a[i, j] * a[i, j]) == frobenius);
}

// The fixed order (charter §2.3): an implicit sum is the pairwise tree of lever::sum, bit for bit,
// on values that are not dyadic (1000 terms: blocks and the tree of their combination).
void order() {
    auto i = lever::axis();
    std::size_t const n = 1000;
    vector x(n), y(n);
    for (std::size_t a = 0; a < n; ++a) {
        x[a] = 1.0 / static_cast<double>(a + 3);
        y[a] = static_cast<double>(a % 17) / 7.0 - 1.1;
    }
    vector product(n);
    product[i] = x[i] * y[i];
    double const dot = x[i] * y[i];
    LEVER_TEST_CHECK(dot == lever::sum(product));
    LEVER_TEST_CHECK(lever::sum[i](x[i] * y[i]) == lever::sum(product));
}

// Aliasing (charter §2.1): read at the element written, in place; elsewhere, a temporary first.
void aliasing() {
    auto [i, j, k] = lever::axis<3>();
    matrix m{{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
    matrix const original = m;
    double const* const storage = m.data();
    m[i, j] = m[i, j] * 2 + 1;
    LEVER_TEST_CHECK(m.data() == storage && m[2, 1] == 17);
    m = original;
    m[i, j] = m[j, i]; // the transpose, in place
    LEVER_TEST_CHECK(m == matrix{{1, 4, 7}, {2, 5, 8}, {3, 6, 9}});
    m = original;
    m[i, k] = m[i, j] * original[j, k]; // m · m, m read along j while written along k
    matrix square(3, 3);
    square[i, k] = original[i, j] * original[j, k];
    LEVER_TEST_CHECK(m == square);
    vector v{};
    v = vector(lever::mdarray<double, lever::dims<1>>(4));
    for (std::size_t a = 0; a < 4; ++a) v[a] = static_cast<double>(a + 1);
    lever::mdarray_view<double, lever::dims<1>> const front(v.data(), 3), back(v.data() + 1, 3);
    front[i] = back[i]; // a shifted view of the same storage: 2 3 4 4
    LEVER_TEST_CHECK(v[0] == 2 && v[1] == 3 && v[2] == 4 && v[3] == 4);
}

// Temporaries, views, layouts, shapes.
void others() {
    auto [i, j, k] = lever::axis<3>();
    auto make = [] { return matrix{{1, 2}, {3, 4}}; };
    vector y(2);
    vector const x{};
    y[i] = make()[i, j] * make()[j, 0]; // owned by the expression
    LEVER_TEST_CHECK(y[0] == 7 && y[1] == 15);
    double buffer[6] = {};
    lever::mdarray_view<double, lever::dims<2>, lever::layout_left> left(buffer, 2, 3);
    matrix const a{{1, 2, 3}, {4, 5, 6}};
    left[i, j] = a[i, j] * 10;
    LEVER_TEST_CHECK(buffer[0] == 10 && buffer[1] == 40 && buffer[2] == 20 && buffer[5] == 60);
    lever::mdarray<double, lever::dims<2>, lever::layout_left> column_major(3, 2);
    column_major[j, i] = a[i, j]; // the transpose
    LEVER_TEST_CHECK(column_major[2, 1] == 6 && column_major[0, 1] == 4);
    // Dynamic extents labelled by one axis that differ: the result does not exist.
    matrix const b(4, 2);
    matrix c(2, 2);
    bool thrown = false;
    try {
        c[i, k] = a[i, j] * b[j, k];
    } catch (lever::shape_mismatch const&) {
        thrown = true;
    }
    LEVER_TEST_CHECK(thrown && x.size() == 0);
}

// Static extents: entirely constexpr.
constexpr bool constant() {
    auto [i, j, k] = lever::axis<3>();
    using m3 = lever::mdarray<int, lever::extents<std::size_t, 3, 3>>;
    m3 const a{{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
    m3 c;
    c[i, k] = a[i, j] * a[j, k];
    int const trace = a[i, i];
    m3 identity;
    identity[i, j] = lever::kronecker(i, j);
    m3 b = a;
    b[i, j] = b[j, i];
    return c[0, 0] == 30 && c[2, 2] == 150 && trace == 15 && identity[1, 1] == 1 && identity[0, 2] == 0 && b[0, 2] == 7 &&
           lever::sum[i](a[i, 0]) == 12;
}
static_assert(constant());

} // namespace

int main() {
    products<double>();
    products<lever::rational>();
    elementwise();
    fields();
    functions_and_reductions();
    order();
    aliasing();
    others();
    LEVER_TEST_CHECK(constant());
    return LEVER_TEST_RESULT();
}
