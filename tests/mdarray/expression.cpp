// Elementwise expressions (design/decisions.md S19): values against the hand-written loop, scalars,
// shapes, aliasing between the result and its operands, refusal of named expressions.
#include <lever/mdarray.hpp>
#include <lever/rational.hpp>

#include "../support/check.hpp"

#include <cstddef>
#include <type_traits>
#include <utility>

namespace {

using D2 = lever::dims<2>;
using E23 = lever::extents<std::size_t, 2, 3>;
using M = lever::mdarray<double, D2>;
using M23 = lever::mdarray<double, E23>;
using M32 = lever::mdarray<double, lever::extents<std::size_t, 3, 2>>;

template <class A, class B>
concept addable = requires(A&& a, B&& b) { static_cast<A&&>(a) + static_cast<B&&>(b); };

// Operands: arrays, views, rvalue expressions and scalars of a valid operation.
static_assert(addable<M, M> && addable<M23, M> && addable<M, double> && addable<int, M>);
static_assert(addable<M, lever::mdarray_view<double const, D2>>);
static_assert(!addable<M23, M32>, "static extents that differ: refused at compile time");
static_assert(!addable<M, lever::mdarray<double, lever::dims<3>>>, "different ranks");
static_assert(!addable<M, char const*>, "no operation on the elements");
static_assert(!addable<double, double> || std::is_same_v<decltype(1.0 + 1.0), double>);

// A named expression is an operand like a named array, borrowed, and an expression copies what it
// holds (design/decisions.md S26; S19 refused named expressions).
using E = decltype(std::declval<M const&>() + std::declval<M const&>());
static_assert(lever::detail::md::expression<E>);
static_assert(addable<E, M> && addable<E&&, double> && addable<E&, M> && addable<M, E const&>);
static_assert(std::is_constructible_v<M, E> && std::is_constructible_v<M, E&> && std::is_constructible_v<M, E const&>);
static_assert(std::is_assignable_v<M&, E> && std::is_assignable_v<M&, E&>);
template <class A>
concept summable = requires(A&& a) { lever::sum(static_cast<A&&>(a)); };
static_assert(summable<E> && summable<E&> && summable<M&>);
static_assert(std::is_copy_constructible_v<E> && !std::is_copy_assignable_v<E>);

// Only exact conversions into the result (design/decisions.md S26, F2): doubles are not ints, ints
// are doubles, int64 are not, doubles are not floats.
static_assert(!std::is_constructible_v<lever::mdarray<int, D2>, E>);
static_assert(std::is_constructible_v<lever::mdarray<double, D2>, decltype(std::declval<lever::mdarray<int, D2> const&>() + 1)>);
static_assert(!std::is_constructible_v<lever::mdarray<double, D2>,
                                       decltype(std::declval<lever::mdarray<long long, D2> const&>() + 1LL)>);
static_assert(!std::is_constructible_v<lever::mdarray<float, D2>, decltype(std::declval<M const&>() + 1.0)>);

// The deduced array: a static extent wins over a dynamic one.
static_assert(std::is_same_v<decltype(lever::mdarray(std::declval<M23 const&>() * std::declval<M const&>())), M23>);

// Computed at compile time too: static and dynamic extents.
constexpr bool constant() {
    M23 const a{{1, 2, 3}, {4, 5, 6}};
    M const b{{6, 5, 4}, {3, 2, 1}};
    lever::mdarray c = a * b - 1; // 5 9 11 / 11 9 5
    if (c[0, 0] != 5 || c[0, 2] != 11 || c[1, 1] != 9) return false;
    M d = -a / 2 + b;
    if (d[1, 1] != -2.5 + 2) return false;
    d += a;
    d *= 2;
    return d[1, 1] == 2 * (-2.5 + 2 + 5) && lever::sum(a * b) == 56;
}
static_assert(constant());

// The hand-written loop.
template <class T, class F>
lever::mdarray<T, D2> loop(std::size_t m, std::size_t n, F f) {
    lever::mdarray<T, D2> r(m, n);
    for (std::size_t i = 0; i < m; ++i)
        for (std::size_t j = 0; j < n; ++j) r[i, j] = f(i, j);
    return r;
}

template <class T>
T value(std::size_t i, std::size_t j, int k) {
    // Dyadic values with few bits: every product is exact, so a fused multiply-add (arm64's baseline,
    // contracted by Clang) gives the same bits as separate operations, whatever the expression's shape.
    return T(static_cast<int>((7 * i + 13 * j + 5 * static_cast<std::size_t>(k)) % 23) - 11) / T(1 << (k % 4 + 1));
}

template <class T>
void arithmetic() {
    std::size_t const m = 7, n = 11;
    auto const a = loop<T>(m, n, [](std::size_t i, std::size_t j) { return value<T>(i, j, 1); });
    auto const b = loop<T>(m, n, [](std::size_t i, std::size_t j) { return value<T>(i, j, 2); });
    auto const c = loop<T>(m, n, [](std::size_t i, std::size_t j) { return value<T>(i, j, 3); });
    T const s = value<T>(3, 4, 5);
    lever::mdarray<T, D2> r = a + b * c - s / 7 + (-a);
    auto const expected = loop<T>(m, n, [&](std::size_t i, std::size_t j) {
        return a[i, j] + b[i, j] * c[i, j] - s / 7 + (-a[i, j]);
    });
    LEVER_TEST_CHECK(r == expected);
    r = a / (b * b + 1) - +c;
    LEVER_TEST_CHECK(r == loop<T>(m, n, [&](std::size_t i, std::size_t j) { return a[i, j] / (b[i, j] * b[i, j] + 1) - c[i, j]; }));
    r -= a;
    r /= 3;
    LEVER_TEST_CHECK(r == loop<T>(m, n, [&](std::size_t i, std::size_t j) {
                         return (a[i, j] / (b[i, j] * b[i, j] + 1) - c[i, j] - a[i, j]) / 3;
                     }));
}

} // namespace

int main() {
    LEVER_TEST_CHECK(constant());
    arithmetic<double>();
    arithmetic<lever::rational>();

    // Dynamic extents that differ: the result does not exist.
    M a(2, 3), b(3, 2);
    bool thrown = false;
    try {
        M c = a + b;
        (void)c;
    } catch (lever::shape_mismatch const&) {
        thrown = true;
    }
    LEVER_TEST_CHECK(thrown);

    // Assigning an expression gives its shape, as constructing from it would.
    M c(5, 5);
    c = a * 2;
    LEVER_TEST_CHECK(c.extent(0) == 2 && c.extent(1) == 3);

    // Aliasing (charter §2.1): x read at the positions written is computed in place; a transposed
    // view of the result is detected and computed into new storage.
    M x{{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
    double const* const storage = x.data();
    x = x * 2 + x;
    LEVER_TEST_CHECK(x.data() == storage && x[2, 1] == 24);
    lever::mdarray_view<double const, D2, lever::layout_left> const t(x.data(), 3, 3);
    x = t + 0; // x becomes its transpose
    LEVER_TEST_CHECK(x == M{{3, 12, 21}, {6, 15, 24}, {9, 18, 27}});
    lever::mdarray_view<double const, D2, lever::layout_left> const u(x.data(), 3, 3);
    x += u; // x + xᵀ: symmetric
    LEVER_TEST_CHECK(x == M{{6, 18, 30}, {18, 30, 42}, {30, 42, 54}});
    // An overlapping, shifted view of the same storage.
    lever::mdarray<double, lever::dims<1>> y(6);
    for (std::size_t k = 0; k < 6; ++k) y[k] = static_cast<double>(k);
    lever::mdarray_view<double const, lever::dims<1>> const shifted(y.data() + 1, 5);
    lever::mdarray_view<double, lever::dims<1>> const front(y.data(), 5);
    lever::mdarray<double, lever::dims<1>> z = shifted * 10;
    LEVER_TEST_CHECK(z[0] == 10 && z[4] == 50 && front[0] == 0);

    // A temporary operand is owned by the expression.
    auto make = [] { return M{{1, 2}, {3, 4}}; };
    M w = make() * make() + 1;
    LEVER_TEST_CHECK(w == M{{2, 5}, {10, 17}});

    // Functions of the user, elementwise; a plain call on scalars.
    auto const clip = lever::vectorize([](double v, double hi) { return v < hi ? v : hi; });
    M const clipped = clip(w, 6.0);
    LEVER_TEST_CHECK(clipped == M{{2, 5}, {6, 6}} && clip(7.0, 6.0) == 6.0);
    M const sums = clip(w + 0, w);
    LEVER_TEST_CHECK(sums == w);
    return LEVER_TEST_RESULT();
}
