// Index sets and layouts (design/decisions.md S19): the meaning of std::extents and of the layouts
// of <mdspan>, checked against their formulas, at compile time and at run time.
#include <lever/notions/mdarray/extents.hpp>
#include <lever/notions/mdarray/layout.hpp>

#include "../support/check.hpp"

#include <cstddef>
#include <type_traits>

namespace {

using lever::dynamic_extent;
using E34 = lever::extents<std::size_t, 3, 4>;
using E3d = lever::extents<std::size_t, 3, dynamic_extent>;
using D2 = lever::dims<2>;

// Ranks, static and dynamic extents.
static_assert(E34::rank() == 2 && E34::rank_dynamic() == 0);
static_assert(E3d::rank() == 2 && E3d::rank_dynamic() == 1);
static_assert(lever::extents<int>::rank() == 0 && lever::extents<int>().size() == 1);
static_assert(E3d::static_extent(0) == 3 && E3d::static_extent(1) == dynamic_extent);
static_assert(std::is_same_v<D2, lever::extents<std::size_t, dynamic_extent, dynamic_extent>>);
static_assert(std::is_same_v<lever::dims<1, int>, lever::extents<int, dynamic_extent>>);
static_assert(std::is_same_v<decltype(lever::extents(2, 5)), D2>);
static_assert(E3d(4).extent(1) == 4 && E3d(3, 4).extent(1) == 4 && E3d(4).size() == 12);
static_assert(D2().extent(0) == 0 && D2().size() == 0);

// Constructions follow std::extents: dynamic extents alone or every extent; implicit from a
// built-in array of the dynamic extents only; a static extent from a dynamic one is explicit.
static_assert(std::is_constructible_v<E3d, int> && !std::is_convertible_v<int, E3d>);
static_assert(std::is_constructible_v<E3d, int, int> && !std::is_constructible_v<E3d, int, int, int>);
static_assert(!std::is_constructible_v<E3d, double> && !std::is_constructible_v<E3d, bool>);
static_assert(std::is_convertible_v<int const (&)[1], E3d> && !std::is_convertible_v<int const (&)[2], E3d>);
static_assert(std::is_constructible_v<E3d, int const (&)[2]>);
static_assert(std::is_convertible_v<E34, E3d> && !std::is_convertible_v<E3d, E34> && std::is_constructible_v<E34, E3d>);
static_assert(!std::is_constructible_v<lever::extents<std::size_t, 3, 5>, E34>);
static_assert(E34(E3d(4)) == E34() && E3d(E34()) == E34());

// Equality: same rank, same values; contains: always checked, any integer type.
static_assert(E3d(4) == D2(3, 4) && !(E3d(5) == D2(3, 4)) && !(E34() == lever::extents<std::size_t, 3>()));
static_assert(E34().contains(2, 3) && !E34().contains(3, 0) && !E34().contains(-1, 0) && !E34().contains(0, 4u));
static_assert(lever::extents<int>().contains());

// layout_right: row-major, the last index contiguous.
constexpr bool right() {
    lever::layout_right::mapping<E34> const m{E34()};
    if (m.required_span_size() != 12 || m.stride(0) != 4 || m.stride(1) != 1) return false;
    for (std::size_t i = 0; i < 3; ++i)
        for (std::size_t j = 0; j < 4; ++j)
            if (m(i, j) != i * 4 + j) return false;
    return m.is_exhaustive() && m.is_unique() && lever::layout_right::mapping<E34>::is_always_exhaustive();
}
static_assert(right());

// layout_left: column-major, the first index contiguous.
constexpr bool left() {
    lever::layout_left::mapping<lever::dims<3>> const m{lever::dims<3>(2, 3, 4)};
    if (m.required_span_size() != 24 || m.stride(0) != 1 || m.stride(1) != 2 || m.stride(2) != 6) return false;
    for (std::size_t i = 0; i < 2; ++i)
        for (std::size_t j = 0; j < 3; ++j)
            for (std::size_t k = 0; k < 4; ++k)
                if (m(i, j, k) != i + 2 * j + 6 * k) return false;
    return true;
}
static_assert(left());

// layout_stride: Σ i_r s_r; the span is 1 + Σ (n_r − 1) s_r.
constexpr bool stride() {
    std::size_t const s[2] = {1, 5}; // a 3 × 4 block of a column-major 5 × 4 matrix
    lever::layout_stride::mapping<E34> const m(E34(), s);
    if (m.required_span_size() != 1 + 2 * 1 + 3 * 5 || m.is_exhaustive()) return false;
    for (std::size_t i = 0; i < 3; ++i)
        for (std::size_t j = 0; j < 4; ++j)
            if (m(i, j) != i + 5 * j) return false;
    // From the mapping of another layout: the same places.
    lever::layout_stride::mapping<E34> const r(lever::layout_right::mapping<E34>{E34()});
    if (!r.is_exhaustive() || r.stride(0) != 4 || r(2, 3) != 11) return false;
    std::size_t const t[2] = {4, 1};
    return r == lever::layout_stride::mapping<E34>(E34(), t) && !(r == m);
}
static_assert(stride());

// A rank-0 index set has one position, at place 0.
static_assert(lever::layout_right::mapping<lever::extents<int>>().required_span_size() == 1);
static_assert(lever::layout_right::mapping<lever::extents<int>>()() == 0);

// Empty index sets.
static_assert(lever::layout_right::mapping<D2>{D2(0, 5)}.required_span_size() == 0);
static_assert(lever::layout_stride::mapping<D2>(lever::layout_left::mapping<D2>{D2(3, 0)}).required_span_size() == 0);

} // namespace

int main() {
    // The same at run time, with extents unknown to the compiler.
    volatile int three = 3;
    D2 const e(three, 4);
    LEVER_TEST_CHECK(e == E34() && e.size() == 12 && e.contains(2, 3) && !e.contains(3, 3));
    lever::layout_left::mapping<D2> const m{e};
    LEVER_TEST_CHECK(m(2, 3) == 2 + 3 * 3 && m.stride(1) == 3);
    LEVER_TEST_CHECK(right() && left() && stride());
    return LEVER_TEST_RESULT();
}
