// Algebraic structures, by explicit opt-in (charter §4.6; design/decisions.md S2).
//
// A type adheres to a structure by declaring it, never by merely having the operators: `int` has
// `+` and `*` but overflows, so it is not a ring; `double` rounds, so it is not a field. One
// declaration per type, either in the type or, for a type one cannot edit, beside it:
//
//     struct gf7 { using lever_structure = lever::structures::field; … };
//     template <> struct lever::structure_of<other> { using type = lever::structures::field; };
//
// Structures are ordered by inheritance: declaring the most specific one gives the others. A
// concept below is the declaration AND the syntactic requirements; the axioms are checked by the
// conformance suites (<lever/algebra/conformance.hpp>), which every opt-in runs in its tests.
#pragma once

#include <concepts>
#include <type_traits>

namespace lever {

namespace structures {

// (R, +, ·): an abelian group under +, a monoid under · (with identity 1), · distributes over +.
struct ring {};
// A ring whose multiplication is commutative.
struct commutative_ring : ring {};
// A commutative ring where 0 ≠ 1 and every nonzero element has a multiplicative inverse.
struct field : commutative_ring {};

} // namespace structures

// The structure a type declares, for types that cannot carry the member alias. No `type` member:
// nothing declared.
template <class T>
struct structure_of {};

namespace detail {

template <class T>
concept declares_by_specialization = requires { typename structure_of<T>::type; };

template <class T>
concept declares_by_member = requires { typename T::lever_structure; };

template <class T>
struct declared_structure {
    using type = void;
};

template <class T>
    requires declares_by_specialization<T>
struct declared_structure<T> {
    using type = typename structure_of<T>::type;
};

template <class T>
    requires(!declares_by_specialization<T> && declares_by_member<T>)
struct declared_structure<T> {
    using type = typename T::lever_structure;
};

} // namespace detail

// The structure T declares (void: none). A specialization of structure_of wins over the member.
template <class T>
using declared_structure_t = typename detail::declared_structure<std::remove_cvref_t<T>>::type;

// T declares structure S or a more specific one.
template <class T, class S>
concept adheres_to = std::derived_from<declared_structure_t<T>, S>;

// Syntax of a ring on T: +, −, unary −, ·, equality, and the identities as T(0) and T(1). The
// results may be lazy expressions: they convert to T (charter §4.2).
template <class T>
concept ring_syntax = std::regular<T> && std::constructible_from<T, int> && requires(T const a, T const b) {
    { a + b } -> std::convertible_to<T>;
    { a - b } -> std::convertible_to<T>;
    { -a } -> std::convertible_to<T>;
    { a * b } -> std::convertible_to<T>;
};

template <class T>
concept ring = adheres_to<T, structures::ring> && ring_syntax<T>;

template <class T>
concept commutative_ring = adheres_to<T, structures::commutative_ring> && ring<T>;

// Division by a nonzero element (dividing by zero is a precondition violation of the type).
template <class T>
concept field = adheres_to<T, structures::field> && commutative_ring<T> && requires(T const a, T const b) {
    { a / b } -> std::convertible_to<T>;
};

} // namespace lever
