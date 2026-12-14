// Axes (design/decisions.md S21): a name for all the positions of a dimension, the index of the
// index notation.
//
//     using namespace lever::axes;              // i, j, k, l, m, n, p, q, r, s: predefined
//     c[i, k] = a[i, j] * b[j, k];              // <lever/notions/mdarray/indexed.hpp>
//     auto [mu, nu] = lever::axis<2>();         // two new axes
//     auto t = lever::axis();                   // one new axis
//
// An axis has no value, only an identity, its type: the compiler knows the whole structure of an
// index expression. Each call of lever::axis creates distinct axes (a lambda as the default
// template argument of a function template); an axis is neither copied nor moved, so two names
// never denote the same axis, and `auto i = axis(), j = axis();` is refused by the rule of auto
// (two types). At namespace scope in a header, give the identity explicitly
// (`inline constexpr lever::mdaxis<struct mu_tag> mu;`): there, the lambda is not reliable.
#pragma once

#include <lever/notions/mdarray/detail/base.hpp>

#include <cstddef>
#include <type_traits>

namespace lever {

// An axis: an object without value whose identity is its type Id. Operators find the index
// notation by argument-dependent lookup (an axis is also a value: its positions, `1.0 / (i + 1)`).
template <class Id>
class mdaxis : public detail::mdops::operand {
public:
    using id_type = Id;

    constexpr mdaxis() noexcept = default;
    mdaxis(mdaxis const&) = delete;
    mdaxis& operator=(mdaxis const&) = delete;
};

namespace detail::md {

template <class T>
inline constexpr bool is_axis = false;
template <class Id>
inline constexpr bool is_axis<lever::mdaxis<Id>> = true;

template <class T>
concept axis_like = is_axis<std::remove_cvref_t<T>>;

template <class Id, std::size_t K>
struct numbered {};

// A group of N axes, unpacked by a structured binding (an aggregate: no <tuple>).
template <class Id, std::size_t N>
struct axis_group;
template <class Id>
struct axis_group<Id, 1> {
    mdaxis<numbered<Id, 0>> a0;
};
template <class Id>
struct axis_group<Id, 2> {
    mdaxis<numbered<Id, 0>> a0;
    mdaxis<numbered<Id, 1>> a1;
};
template <class Id>
struct axis_group<Id, 3> {
    mdaxis<numbered<Id, 0>> a0;
    mdaxis<numbered<Id, 1>> a1;
    mdaxis<numbered<Id, 2>> a2;
};
template <class Id>
struct axis_group<Id, 4> {
    mdaxis<numbered<Id, 0>> a0;
    mdaxis<numbered<Id, 1>> a1;
    mdaxis<numbered<Id, 2>> a2;
    mdaxis<numbered<Id, 3>> a3;
};
template <class Id>
struct axis_group<Id, 5> {
    mdaxis<numbered<Id, 0>> a0;
    mdaxis<numbered<Id, 1>> a1;
    mdaxis<numbered<Id, 2>> a2;
    mdaxis<numbered<Id, 3>> a3;
    mdaxis<numbered<Id, 4>> a4;
};
template <class Id>
struct axis_group<Id, 6> {
    mdaxis<numbered<Id, 0>> a0;
    mdaxis<numbered<Id, 1>> a1;
    mdaxis<numbered<Id, 2>> a2;
    mdaxis<numbered<Id, 3>> a3;
    mdaxis<numbered<Id, 4>> a4;
    mdaxis<numbered<Id, 5>> a5;
};

} // namespace detail::md

// lever::axis(): a new axis at each call.
template <class Id = decltype([] {})>
constexpr mdaxis<Id> axis() noexcept {
    return {};
}

// lever::axis<N>(): N new axes, to unpack: auto [i, j, k] = lever::axis<3>();
template <std::size_t N, class Id = decltype([] {})>
    requires(N >= 1 && N <= 6)
constexpr detail::md::axis_group<Id, N> axis() noexcept {
    return {};
}

// Predefined axes: using namespace lever::axes; (in a function: a using-directive at namespace
// scope would bring single letters into every scope of the file).
namespace axes {
namespace tags {
struct i {};
struct j {};
struct k {};
struct l {};
struct m {};
struct n {};
struct p {};
struct q {};
struct r {};
struct s {};
} // namespace tags

inline constexpr mdaxis<tags::i> i{};
inline constexpr mdaxis<tags::j> j{};
inline constexpr mdaxis<tags::k> k{};
inline constexpr mdaxis<tags::l> l{};
inline constexpr mdaxis<tags::m> m{};
inline constexpr mdaxis<tags::n> n{};
inline constexpr mdaxis<tags::p> p{};
inline constexpr mdaxis<tags::q> q{};
inline constexpr mdaxis<tags::r> r{};
inline constexpr mdaxis<tags::s> s{};
} // namespace axes

} // namespace lever
