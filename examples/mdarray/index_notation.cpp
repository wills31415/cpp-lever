// Multidimensional arrays (docs/mdarray/README.md): whole-array expressions in one loop, the index
// notation with sums where the occurrences meet, reductions with their axes between brackets, named
// expressions, and arrays built from the index notation.
// Built and run as the test example.mdarray.index_notation; it returns nonzero if a result differs.

#include <lever/elementary_functions>
#include <lever/mdarray>

#include <cstddef>
#include <cstdio>

int main() {
    using matrix = lever::mdarray<double, lever::dims<2>>;
    using vector = lever::mdarray<double, lever::dims<1>>;
    auto [i, j, k] = lever::axis<3>();
    int failures = 0;

    matrix a(2, 3), b(3, 2);
    for (std::size_t r = 0; r < 2; ++r)
        for (std::size_t c = 0; c < 3; ++c) {
            a[r, c] = static_cast<double>(r + c);
            b[c, r] = static_cast<double>(r * c + 1);
        }

    // The matrix product: j appears twice, absent on the left, so it is summed.
    matrix c(2, 2);
    c[i, k] = a[i, j] * b[j, k];
    failures += c[1, 1] != 1.0 * 1 + 2.0 * 2 + 3.0 * 3;

    // Whole arrays: one fused loop, no temporary; the same as the index notation with every axis on
    // the left.
    vector x(3), y(3);
    for (std::size_t t = 0; t < 3; ++t) {
        x[t] = static_cast<double>(t);
        y[t] = 1.0;
    }
    vector z = 2.0 * x + y;
    failures += z[2] != 5.0;

    // Reductions: axes between brackets, values between parentheses.
    double const dot = lever::sum[j](x[j] * y[j]);
    failures += dot != 3.0 || lever::sum(x) != 3.0 || lever::max(x) != 2.0;
    vector row_sums = lever::make_mdarray[i](lever::sum[j](a[i, j]));
    failures += row_sums[1] != 6.0;

    // Softmax: the sum along j inside the denominator.
    vector soft(3);
    soft[i] = lever::vectorize([](double t) { return lever::exp(t); })(x[i]) /
              lever::sum[j](lever::vectorize([](double t) { return lever::exp(t); })(x[j]));
    failures += !(soft[0] < soft[1] && soft[1] < soft[2]);

    // A named expression is a live formula; in the index notation a name closes its axes.
    auto e = x + y;
    x[0] = 10.0;
    vector w = e;                                // computed now, with x[0] = 10
    failures += w[0] != 11.0;
    auto norm2 = x[j] * x[j];                    // Σ_j x_j², a scalar wherever it is used
    double const n2 = norm2;
    failures += n2 != 100.0 + 1.0 + 4.0;

    // An array from the index notation: the outer sum (x_i + y_j)_{i,j}, 3 × 3.
    auto outer = lever::make_mdarray[i, j](x[i] + y[j]);
    failures += outer.extent(0) != 3 || outer[2, 1] != 3.0;

    std::printf("c = [[%g %g] [%g %g]]\n", c[0, 0], c[0, 1], c[1, 0], c[1, 1]);
    return failures;
}
