// Comparisons and masks, in both worlds (design/decisions.md S22):
//
//     lever::mdarray m = a < b;                 // a mask: the set {a < b}, an array of bool
//     bool same = a == b;                       // the equality of two arrays (a regular type)
//     lever::mdarray e = lever::equal(a, b);    // elementwise equality, a mask
//     c = lever::where(a > 0, a, 0.0);  c = lever::max(a, 0.0);  c = lever::min(a, b);
//     bool ok = lever::all(a <= b);  auto n = lever::count(a > 0);  auto p = lever::argmax(a);
//
//     using namespace lever::axes;              // the index notation (S21)
//     m[i] = x[i] < y[i];                       y[i] = lever::where(x[i] > 0, x[i], 0.0);
//     L[i, j] = lever::where(i >= j, a[i, j], 0.0);                    // the lower triangle
//     double s = (x[i] > 0) * x[i];             // an Iverson bracket: Σ of the positive terms
//     r[i] = lever::argmax(j)(a[i, j]);         auto n = lever::count(i)(x[i] == y[i]);
//
// Whole arrays: `a < b`, `<=`, `>`, `>=` give a mask, as {f < g} in measure theory is the set of the
// points where f < g; `==` and `!=` keep the meaning of a regular type, the equality of two arrays
// (a bool), and the elementwise ones are named, lever::equal and lever::not_equal (the names of
// NumPy's elementwise functions). `&&`, `||`, `!` combine masks elementwise, both operands always
// evaluated. A mask is not one truth value: `if (a < b)` is refused; lever::all, any and count
// reduce it. In the index notation, every comparison, `==` included, is the family of truth values
// at each position (x[i] == y[i]: (xᵢ = yᵢ)ᵢ), never the equality of two arrays.
//
// Rules: a truth value is not a number — all, any, count, where's condition and the connectives
// take truth values (bool), a sum or a product of truth values is refused (count them), a truth
// value compares only with a truth value; in a numeric operation a truth value is an Iverson
// bracket, (x > 0) * x. Integers are compared on their values (−1 < 0u is true). where, min and
// max give the common type of their values, refused when it would lose values (integers of
// different signedness in an unsigned type). Floating-point values follow IEEE 754: a comparison
// with a NaN is false, except ≠; min, max, argmin and argmax let a NaN win (the first one), as the
// reductions min and max do (S19). argmin and argmax give the first position, in row-major order,
// of the least or greatest value (charter §2.3: deterministic, whatever the layout); narrow
// contract: at least one element.
#pragma once

#include <lever/core/contract.hpp>
#include <lever/mdarray/detail/base.hpp>
#include <lever/mdarray/expression.hpp>
#include <lever/mdarray/indexed.hpp>
#include <lever/mdarray/position.hpp>
#include <lever/mdarray/reduce.hpp>

#include <cstddef>
#include <type_traits>

namespace lever {

namespace detail::md {

// The operands of a function of the index notation (where, min, max): at least one unnamed
// expression of the notation or an axis, the others scalars.
template <class... T>
concept indexed_call = indexed_operands<T...>;

// A whole-array operation whose operand is one truth value instead of a mask (where(a == b, …):
// a == b is the equality of two arrays).
template <class Truth, class... T>
concept one_truth_value_for_a_mask =
    std::is_same_v<std::remove_cvref_t<Truth>, bool> && ((array_operand<T> || named_expression<T>) || ...);

// The rank, in row-major order, of the first least (Least) or greatest value; of the first NaN if
// there is one.
template <bool Least, class Source>
constexpr std::size_t arg_extremum(Source const& source) {
    row_major<Source> const x(source);
    std::size_t const n = x.size();
    LEVER_PRE(n > 0);
    using value_alias = std::remove_cvref_t<decltype(x(0))>;
    std::size_t best = 0;
    value_alias extreme = x(0);
    for (std::size_t t = 1; t < n && !is_nan_value(extreme); ++t) {
        value_alias const candidate = x(t);
        bool better = is_nan_value(candidate);
        if constexpr (Least) {
            better = better || candidate < extreme;
        } else {
            better = better || extreme < candidate;
        }
        if (better) {
            best = t;
            extreme = candidate;
        }
    }
    return best;
}

// The position of rank t in row-major order.
template <class Extents>
constexpr auto row_major_position(Extents const& e, std::size_t t) {
    using index_alias = typename Extents::index_type;
    constexpr std::size_t rank = Extents::rank();
    if constexpr (rank == 0) {
        static_cast<void>(e);
        static_cast<void>(t);
        return mdposition<0, index_alias>{};
    } else {
        index_alias components[rank]{};
        for (std::size_t d = rank; d-- > 0;) {
            auto const length = static_cast<std::size_t>(e.extent_unchecked(d));
            components[d] = static_cast<index_alias>(t % length);
            t /= length;
        }
        return mdposition<rank, index_alias>(components);
    }
}

template <class A>
concept ordered_reduction = reducible<A> && requires(reduction_value_t<A> const& x) { x < x; };

} // namespace detail::md

// --- Elementwise equality, of whole arrays ---------------------------------------------------------

// equal(a, b): the mask {a = b}; not_equal(a, b): {a ≠ b} (a == b is one bool, the equality of the
// arrays).
template <class A, class B>
    requires detail::md::elementwise_operands<detail::md::equal_op, A, B>
constexpr auto equal(A&& a, B&& b) {
    return detail::md::make_elementwise(detail::md::equal_op{}, detail::md::forward<A>(a), detail::md::forward<B>(b));
}
template <class A, class B>
    requires detail::md::elementwise_operands<detail::md::not_equal_op, A, B>
constexpr auto not_equal(A&& a, B&& b) {
    return detail::md::make_elementwise(detail::md::not_equal_op{}, detail::md::forward<A>(a), detail::md::forward<B>(b));
}
template <class A, class B, class a_named_expression_is_refused_name_the_array_mdarray_c_equals_expression = void>
    requires detail::md::refused_operands<A, B>
void equal(A&&, B&&) = delete;
template <class A, class B, class a_named_expression_is_refused_name_the_array_mdarray_c_equals_expression = void>
    requires detail::md::refused_operands<A, B>
void not_equal(A&&, B&&) = delete;

// --- where, min, max: in both worlds ---------------------------------------------------------------

// where(c, x, y): x where the mask c holds, y elsewhere; x and y arrays, views, expressions or
// scalars, of a common value.
template <class Truth, class A, class B>
    requires(detail::md::array_operand<Truth> && detail::md::elementwise_operands<detail::md::where_op, Truth, A, B>)
constexpr auto where(Truth&& c, A&& a, B&& b) {
    return detail::md::make_elementwise(detail::md::where_op{}, detail::md::forward<Truth>(c), detail::md::forward<A>(a),
                                        detail::md::forward<B>(b));
}
// where(x[i] > 0, x[i], 0.0), where(i >= j, a[i, j], 0.0): at each position of the statement.
template <class Truth, class A, class B>
    requires(detail::md::indexed_operand<Truth> && detail::md::indexed_call<Truth, A, B> &&
             detail::md::indexed_applies<detail::md::where_op, Truth, A, B>)
constexpr auto where(Truth&& c, A&& a, B&& b) {
    return detail::md::make_indexed_node(detail::md::where_op{}, detail::md::forward<Truth>(c), detail::md::forward<A>(a),
                                         detail::md::forward<B>(b));
}

// min(a, b), max(a, b) elementwise: arrays, views, expressions and scalars (max(x, 0.0)), or the
// index notation (max(x[i], 0.0)); a NaN wins. min(i, j) with two axes is the reduction along them
// (S21): compare the positions with where(i < j, i, j).
template <class A, class B>
    requires detail::md::elementwise_operands<detail::md::lesser_op, A, B>
constexpr auto min(A&& a, B&& b) {
    return detail::md::make_elementwise(detail::md::lesser_op{}, detail::md::forward<A>(a), detail::md::forward<B>(b));
}
template <class A, class B>
    requires detail::md::elementwise_operands<detail::md::greater_of_op, A, B>
constexpr auto max(A&& a, B&& b) {
    return detail::md::make_elementwise(detail::md::greater_of_op{}, detail::md::forward<A>(a), detail::md::forward<B>(b));
}
template <class A, class B>
    requires(detail::md::indexed_call<A, B> && !(detail::md::axis_like<A> && detail::md::axis_like<B>) &&
             detail::md::indexed_applies<detail::md::lesser_op, A, B>)
constexpr auto min(A&& a, B&& b) {
    return detail::md::make_indexed_node(detail::md::lesser_op{}, detail::md::forward<A>(a), detail::md::forward<B>(b));
}
template <class A, class B>
    requires(detail::md::indexed_call<A, B> && !(detail::md::axis_like<A> && detail::md::axis_like<B>) &&
             detail::md::indexed_applies<detail::md::greater_of_op, A, B>)
constexpr auto max(A&& a, B&& b) {
    return detail::md::make_indexed_node(detail::md::greater_of_op{}, detail::md::forward<A>(a), detail::md::forward<B>(b));
}

// Refused, each with its reason: a named expression (S19), the two worlds mixed (S21), one truth
// value where a mask is expected.
template <class Truth, class A, class B, class a_named_expression_is_refused_write_the_expression_where_it_is_used = void>
    requires(detail::md::refused_operands<Truth, A, B> || detail::md::refused_indexed_operands<Truth, A, B>)
void where(Truth&&, A&&, B&&) = delete;
template <class Truth, class A, class B, class a_whole_array_does_not_mix_with_the_index_notation_index_it_a_i_j = void>
    requires detail::md::mixed_worlds<Truth, A, B>
void where(Truth&&, A&&, B&&) = delete;
template <class A, class B, class a_named_expression_is_refused_write_the_expression_where_it_is_used = void>
    requires(detail::md::refused_operands<A, B> || detail::md::refused_indexed_operands<A, B>)
void min(A&&, B&&) = delete;
template <class A, class B, class a_whole_array_does_not_mix_with_the_index_notation_index_it_a_i_j = void>
    requires detail::md::mixed_worlds<A, B>
void min(A&&, B&&) = delete;
template <class A, class B, class a_named_expression_is_refused_write_the_expression_where_it_is_used = void>
    requires(detail::md::refused_operands<A, B> || detail::md::refused_indexed_operands<A, B>)
void max(A&&, B&&) = delete;
template <class A, class B, class a_whole_array_does_not_mix_with_the_index_notation_index_it_a_i_j = void>
    requires detail::md::mixed_worlds<A, B>
void max(A&&, B&&) = delete;
template <class Truth, class A, class B, class the_condition_of_where_is_a_mask_not_one_truth_value = void>
    requires detail::md::one_truth_value_for_a_mask<Truth, A, B>
void where(Truth&&, A&&, B&&) = delete;

// --- Reductions of masks and positions of extrema, of whole arrays ---------------------------------

// all(m): every element holds (true when empty); any(m): some element holds (false when empty);
// count(m): how many hold, of the signed type of the index (0 when empty). The elements are truth
// values (bool): compare first, lever::count(a > 0).
template <class A>
    requires detail::md::truth_reduction<A>
constexpr bool all(A&& a) {
    auto const source = detail::md::make_operand(detail::md::forward<A>(a));
    detail::md::row_major<decltype(source)> const x(source);
    bool every = true;
    for (std::size_t t = 0; t < x.size() && every; ++t) every = x(t);
    return every;
}
template <class A>
    requires detail::md::truth_reduction<A>
constexpr bool any(A&& a) {
    auto const source = detail::md::make_operand(detail::md::forward<A>(a));
    detail::md::row_major<decltype(source)> const x(source);
    bool some = false;
    for (std::size_t t = 0; t < x.size() && !some; ++t) some = x(t);
    return some;
}
template <class A>
    requires detail::md::truth_reduction<A>
constexpr auto count(A&& a) {
    auto const source = detail::md::make_operand(detail::md::forward<A>(a));
    detail::md::row_major<decltype(source)> const x(source);
    using count_type = std::make_signed_t<typename std::remove_cvref_t<decltype(source)>::extents_type::index_type>;
    count_type holding = 0;
    for (std::size_t t = 0; t < x.size(); ++t) {
        if (x(t)) ++holding;
    }
    return holding;
}

// argmin(a), argmax(a): the position (a lever::mdposition) of the least or greatest element, the
// first in row-major order when several are equal, the first NaN if there is one (narrow contract:
// not empty); a[lever::argmax(a)] is lever::max(a).
template <class A>
    requires detail::md::ordered_reduction<A>
constexpr auto argmin(A&& a) {
    auto const source = detail::md::make_operand(detail::md::forward<A>(a));
    return detail::md::row_major_position(source.extents(), detail::md::arg_extremum<true>(source));
}
template <class A>
    requires detail::md::ordered_reduction<A>
constexpr auto argmax(A&& a) {
    auto const source = detail::md::make_operand(detail::md::forward<A>(a));
    return detail::md::row_major_position(source.extents(), detail::md::arg_extremum<false>(source));
}

// A named expression is refused (S19); all, any and count of values that are not truth values too.
#define LEVER_MDARRAY_REFUSED_REDUCTION(name)                                                                       \
    template <class A, class a_named_expression_is_refused_reduce_the_expression_where_it_is_written = void>        \
        requires detail::md::refused_reduction<A>                                                                   \
    void name(A&&) = delete;
LEVER_MDARRAY_REFUSED_REDUCTION(all)
LEVER_MDARRAY_REFUSED_REDUCTION(any)
LEVER_MDARRAY_REFUSED_REDUCTION(count)
LEVER_MDARRAY_REFUSED_REDUCTION(argmin)
LEVER_MDARRAY_REFUSED_REDUCTION(argmax)
#undef LEVER_MDARRAY_REFUSED_REDUCTION

#define LEVER_MDARRAY_TRUTH_REDUCTION(name)                                                                         \
    template <class A, class all_any_and_count_take_truth_values_compare_the_elements_first = void>                 \
        requires(detail::md::reducible<A> && !detail::md::truth_reduction<A>)                                      \
    void name(A&&) = delete;
LEVER_MDARRAY_TRUTH_REDUCTION(all)
LEVER_MDARRAY_TRUTH_REDUCTION(any)
LEVER_MDARRAY_TRUTH_REDUCTION(count)
#undef LEVER_MDARRAY_TRUTH_REDUCTION

} // namespace lever
