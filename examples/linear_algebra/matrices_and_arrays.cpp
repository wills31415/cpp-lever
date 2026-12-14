// Matrices and arrays together (docs/linear_algebra/README.md, design/decisions.md S51): a matrix read from an
// array, and the entries of a matrix seen as an array, without copy, for the pointwise operations —
// with the headers of the two libraries only. Built and run as the test
// example.linear.matrices_and_arrays; it returns nonzero if a result differs.

#include <lever/linear_algebra>
#include <lever/mdarray>
#include <lever/rational>

#include <cstdio>

int main() {
    using lever::rational;
    int failures = 0;

    // Data that arrived as an array becomes a matrix: its type and its static extents are deduced.
    lever::mdarray<rational, lever::extents<std::size_t, 2, 2>> const data{{2, 1}, {1, 3}};
    lever::matrix const a(data);
    failures += !(det(a) == 5 && a * inverse(a) == lever::matrix<rational, 2, 2>::identity());
    std::printf("det a = 5\n");

    // The entries of a matrix seen as an array: the Hadamard product a ∘ a, pointwise.
    lever::mdarray const h = lever::as_mdarray(a) * lever::as_mdarray(a);
    failures += !(lever::matrix(h) == lever::matrix<rational, 2, 2>{{4, 1}, {1, 9}});
    std::printf("a o a = ((4, 1), (1, 9))\n");

    // Written through the view: entries below 1 set to 0, in the matrix itself.
    lever::matrix<rational, 2, 2> b{{rational(1, 2), 2}, {3, rational(-1, 4)}};
    auto v = lever::as_mdarray(b);
    auto [i, j] = lever::axis<2>();
    v[i, j] = lever::where(v[i, j] < 1, rational(0), v[i, j]);
    failures += !(b == lever::matrix<rational, 2, 2>{{0, 2}, {3, 0}});
    std::printf("b thresholded at 1: ((0, 2), (3, 0))\n");

    return failures;
}
