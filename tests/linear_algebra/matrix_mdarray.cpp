// Matrices and arrays without a bridge header (design/decisions.md S51): a matrix built from any family
// of rank 2 (an array, a view, std::mdspan), static extents kept or checked; a matrix seen as an array
// without copy by lever::as_mdarray, through the protocol lever::contiguous_row_major of
// <lever/notions/core/shape.hpp> — written through, read-only when const, refused for a temporary. The headers
// of linear come first here on purpose: the order of inclusion does not matter.
#include <lever/linear_algebra>
#include <lever/rational>

#include <lever/mdarray>

#include "../support/check.hpp"

#include <concepts>
#include <cstddef>
#include <type_traits>

#if __has_include(<mdspan>)
#    include <mdspan>
#endif

namespace {

using lever::rational;
using Q = rational;
using square = lever::matrix<Q, 2, 2>;
using any = lever::matrix<Q>;
using fixed_array = lever::mdarray<Q, lever::extents<std::size_t, 2, 2>>;
using dynamic_array = lever::mdarray<Q, lever::dims<2>>;

template <class X>
concept viewable = requires(X&& x) { lever::as_mdarray(static_cast<X&&>(x)); };
template <class M, class X>
concept builds = requires(X const& x) { M(x); };

// The protocol, declared by the matrix and read by the arrays; refused for a temporary.
static_assert(lever::contiguous_row_major<square> && lever::contiguous_row_major<any const>);
static_assert(viewable<square&> && viewable<square const&> && !viewable<square> && !viewable<any&&>);
static_assert(!lever::contiguous_row_major<fixed_array>); // an array declares nothing it does not promise

// Static extents kept, or refused when they differ; arrays of another rank refused.
static_assert(builds<square, fixed_array> && builds<any, fixed_array> && builds<square, dynamic_array>);
static_assert(!builds<lever::matrix<Q, 2, 3>, fixed_array> && !builds<any, lever::mdarray<Q, lever::dims<1>>>);
static_assert(!std::convertible_to<fixed_array, square>); // a copy into another type: explicit

constexpr bool at_compile_time() {
    square a{{1, 2}, {3, 4}};
    auto v = lever::as_mdarray(a);
    v[0, 1] = 7; // writes into a
    fixed_array const x{{5, 6}, {7, 8}};
    square const b(x);
    return a[0, 1] == 7 && b[1, 0] == 7 && b == square{{5, 6}, {7, 8}};
}
static_assert(at_compile_time());

} // namespace

int main() {
    // Array → matrix: the class template deduces the element type and keeps the static extents.
    fixed_array const x{{1, 2}, {3, 4}};
    lever::matrix const m(x);
    static_assert(std::same_as<decltype(m), lever::matrix<Q, 2, 2> const>);
    LEVER_TEST_CHECK(m == square{{1, 2}, {3, 4}} && det(m) == -2);
    dynamic_array const y{{1, 2, 3}, {4, 5, 6}};
    lever::matrix const n(y);
    static_assert(std::same_as<decltype(n), lever::matrix<Q> const>);
    LEVER_TEST_CHECK(n.rows() == 2 && n.columns() == 3 && rank(n) == 2);
    // A run-time extent that differs from a static one: lever::shape_mismatch.
    bool thrown = false;
    try {
        square const bad(y);
        static_cast<void>(bad);
    } catch (lever::shape_mismatch const&) {
        thrown = true;
    }
    LEVER_TEST_CHECK(thrown);

    // Matrix → array, without copy: the same storage, static extents kept.
    square a{{1, -2}, {-3, 4}};
    auto v = lever::as_mdarray(a);
    static_assert(decltype(v)::static_extent(0) == 2 && decltype(v)::static_extent(1) == 2);
    LEVER_TEST_CHECK(&v[1, 0] == &a[1, 0] && v[1, 1] == 4);
    any b{{1, 2, 3}, {4, 5, 6}};
    auto w = lever::as_mdarray(b);
    static_assert(decltype(w)::static_extent(0) == lever::dynamic_extent);
    LEVER_TEST_CHECK(w.extent(0) == 2 && w.extent(1) == 3 && w[1, 2] == 6);
    // Read-only when the matrix is const.
    square const c = a;
    static_assert(std::is_const_v<std::remove_reference_t<decltype(lever::as_mdarray(c)[0, 0])>>);

    // The pointwise algebra of arrays on the entries: the Hadamard product, a threshold in the index
    // notation written into the matrix.
    lever::mdarray const h = lever::as_mdarray(a) * lever::as_mdarray(a);
    LEVER_TEST_CHECK((h[0, 1] == 4 && h[1, 0] == 9 && square(h) == square{{1, 4}, {9, 16}}));
    auto [i, j] = lever::axis<2>();
    v[i, j] = lever::where(v[i, j] < 0, Q(0), v[i, j]);
    LEVER_TEST_CHECK((a == square{{1, 0}, {0, 4}}));

#if defined(__cpp_lib_mdspan)
    // std::mdspan, through the same interface.
    Q storage[] = {1, 0, 0, 1};
    std::mdspan<Q, std::extents<std::size_t, 2, 2>> const s(storage);
    LEVER_TEST_CHECK(square(s) == square::identity());
#endif
    return LEVER_TEST_RESULT();
}
