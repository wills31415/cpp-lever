// The pit of success of the index notation measured (charter §4.5, design/decisions.md S21).
//
// Each statement written with axes against the hand-written loop that computes the same thing,
// in nanoseconds per term (a term: one multiplication and one addition of a sum, or one element
// written), best of five rounds:
//
//   matrix product   c[i, k] = a[i, j] * b[j, k]       hand: i, k, j (a sum per element, in order)
//                                                       and i, j, k (rows of b, the cache order)
//   matrix × vector  y[i] = a[i, j] * x[j]
//   dot product      double s = x[i] * y[i]
//   axpy             y[i] = alpha * x[i] + y[i]        (the target read in place)
//   field            n2[p] = g[p, i, j] * v[p, i] * v[p, j]   (3 × 3 at each point, dynamic or
//                    static extents)
//
// The hand-written loops index the arrays as a user would (m[r, c], bounds checks ignored in
// release builds). Results are compared (the same sums in another order may differ in the last
// bits: the relative difference is printed).
//
// Build (Apple Clang): clang++ -std=c++23 -O2 -DNDEBUG -Iinclude tools/mdarray/index_notation.cpp
// Run: ./a.out

#include <lever/mdarray.hpp>

#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>

namespace {

using matrix = lever::mdarray<double, lever::dims<2>>;
using vector = lever::mdarray<double, lever::dims<1>>;
using cube = lever::mdarray<double, lever::dims<3>>;

double value(std::size_t k) { return static_cast<double>((k * 7919) % 1009) / 1009.0 - 0.5; }

template <class F>
double best(F&& f, double terms) {
    double fastest = 1e300;
    for (int round = 0; round < 5; ++round) {
        auto const start = std::chrono::steady_clock::now();
        f();
        auto const stop = std::chrono::steady_clock::now();
        double const ns = std::chrono::duration<double, std::nano>(stop - start).count() / terms;
        fastest = ns < fastest ? ns : fastest;
    }
    return fastest;
}

double relative(double a, double b) { return std::fabs(a - b) / (std::fabs(b) > 0 ? std::fabs(b) : 1); }

volatile double sink = 0;

void product(std::size_t n) {
    using namespace lever::axes;
    matrix a(n, n), b(n, n), c(n, n), d(n, n), e(n, n);
    for (std::size_t r = 0; r < n; ++r)
        for (std::size_t s = 0; s < n; ++s) {
            a[r, s] = value(r * n + s);
            b[r, s] = value(r * n + s + 17);
        }
    double const terms = static_cast<double>(n) * static_cast<double>(n) * static_cast<double>(n);
    double const lever_ns = best([&] { c[i, k] = a[i, j] * b[j, k]; }, terms);
    double const hand_ikj = best(
        [&] {
            for (std::size_t r = 0; r < n; ++r)
                for (std::size_t t = 0; t < n; ++t) {
                    double s = 0;
                    for (std::size_t m = 0; m < n; ++m) s += a[r, m] * b[m, t];
                    d[r, t] = s;
                }
        },
        terms);
    double const hand_ijk = best(
        [&] {
            for (std::size_t r = 0; r < n; ++r) {
                for (std::size_t t = 0; t < n; ++t) e[r, t] = 0;
                for (std::size_t m = 0; m < n; ++m) {
                    double const factor = a[r, m];
                    for (std::size_t t = 0; t < n; ++t) e[r, t] += factor * b[m, t];
                }
            }
        },
        terms);
    sink = d[n / 2, n / 3] + e[n / 3, n / 2];
    std::printf("matrix product %4zu³    lever %6.3f   hand (i,k,j) %6.3f   hand (i,j,k) %6.3f   ratio %.2f / %.2f   diff %.1e\n",
                n, lever_ns, hand_ikj, hand_ijk, lever_ns / hand_ikj, lever_ns / hand_ijk, relative(c[n / 2, n / 3], d[n / 2, n / 3]));
}

void vectors(std::size_t n) {
    using namespace lever::axes;
    std::size_t const rows = 1000;
    matrix a(rows, n);
    vector x(n), y(n), out(rows), hand_out(rows);
    for (std::size_t r = 0; r < rows; ++r)
        for (std::size_t s = 0; s < n; ++s) a[r, s] = value(r * n + s);
    for (std::size_t s = 0; s < n; ++s) {
        x[s] = value(s + 3);
        y[s] = value(s + 5);
    }
    double const mv_terms = static_cast<double>(rows) * static_cast<double>(n);
    double const mv = best([&] { out[i] = a[i, j] * x[j]; }, mv_terms);
    double const mv_hand = best(
        [&] {
            for (std::size_t r = 0; r < rows; ++r) {
                double s = 0;
                for (std::size_t t = 0; t < n; ++t) s += a[r, t] * x[t];
                hand_out[r] = s;
            }
        },
        mv_terms);
    std::printf("matrix × vector 1000×%zu lever %6.3f   hand %6.3f   ratio %.2f   diff %.1e\n", n, mv, mv_hand, mv / mv_hand,
                relative(out[7], hand_out[7]));

    double dot = 0, dot_hand = 0;
    double const dn = best([&] { dot = x[i] * y[i]; sink = dot; }, static_cast<double>(n));
    double const dn_hand = best(
        [&] {
            double s = 0;
            for (std::size_t t = 0; t < n; ++t) s += x[t] * y[t];
            dot_hand = s;
            sink = s;
        },
        static_cast<double>(n));
    std::printf("dot product %8zu      lever %6.3f   hand %6.3f   ratio %.2f   diff %.1e\n", n, dn, dn_hand, dn / dn_hand,
                relative(dot, dot_hand));

    double const alpha = 0.5;
    vector z = y;
    double const ax = best([&] { y[i] = alpha * x[i] + y[i]; }, static_cast<double>(n));
    double const ax_hand = best(
        [&] {
            for (std::size_t t = 0; t < n; ++t) z[t] = alpha * x[t] + z[t];
        },
        static_cast<double>(n));
    sink = z[n / 2] + hand_out[3];
    std::printf("axpy %15zu      lever %6.3f   hand %6.3f   ratio %.2f\n", n, ax, ax_hand, ax / ax_hand);
}

// The field g_pij v_pi v_pj, 3 components at each point: dynamic extents (the hand-written loop
// reads the extent), then static ones (3 known at compile time, on both sides).
template <class Cube, class Matrix>
void field(std::size_t points, char const* kind) {
    using namespace lever::axes;
    Cube g(points, 3, 3);
    Matrix v(points, 3);
    vector n2(points), hand(points);
    for (std::size_t p0 = 0; p0 < points; ++p0)
        for (std::size_t r = 0; r < 3; ++r) {
            v[p0, r] = value(p0 * 3 + r);
            for (std::size_t s = 0; s < 3; ++s) g[p0, r, s] = value(p0 * 9 + r * 3 + s + 1);
        }
    double const lever_ns = best([&] { n2[p] = g[p, i, j] * v[p, i] * v[p, j]; }, static_cast<double>(points));
    double const hand_ns = best(
        [&] {
            std::size_t const components = v.extent(1);
            for (std::size_t p0 = 0; p0 < points; ++p0) {
                double s = 0;
                for (std::size_t r = 0; r < components; ++r)
                    for (std::size_t t = 0; t < components; ++t) s += g[p0, r, t] * v[p0, r] * v[p0, t];
                hand[p0] = s;
            }
        },
        static_cast<double>(points));
    sink = hand[points / 2];
    std::printf("field g v v %s %zu pts  lever %6.3f   hand %6.3f   ratio %.2f   (ns per point)   diff %.1e\n", kind, points,
                lever_ns, hand_ns, lever_ns / hand_ns, relative(n2[points / 2], hand[points / 2]));
}

} // namespace

int main() {
    for (std::size_t n : {64u, 192u, 512u}) product(n);
    for (std::size_t n : {1000u, 100000u}) vectors(n);
    field<cube, matrix>(100000, "dynamic");
    field<lever::mdarray<double, lever::extents<std::size_t, lever::dynamic_extent, 3, 3>>,
          lever::mdarray<double, lever::extents<std::size_t, lever::dynamic_extent, 3>>>(100000, "static 3");
    return 0;
}
