// Algebraic structures, by explicit opt-in (charter §4.6; design/decisions.md S2).
//
// A type adheres to a structure by declaring it, never by merely having the operators: `int` has
// `+` and `*` but overflows, so it is not a ring; `double` rounds, so it is not a field. One
// declaration per type, either in the type or, for a type one cannot edit, beside it:
//
//     struct gf7 { using lever_structure = lever::structures::field; … };
//     template <> struct lever::structure_of<other> { using type = lever::structures::field; };
//     struct plane { using lever_structure = lever::structures::vector_space<gf7>; … };
//
// Structures are ordered by inheritance: declaring the most specific one gives the others. A
// concept below is the declaration AND the syntactic requirements; the axioms are checked by the
// conformance suites (<lever/notions/algebra/conformance.hpp>), which every opt-in runs in its tests.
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

// Whether −1 is a square in the field K, for the fields that know it: no `value` means unknown. ℚ and
// ℝ: no (an ordered field); 𝔽ₚ: yes exactly when p = 2 or p ≡ 1 (mod 4). K[i] = K[X]/(X² + 1) is a
// field exactly when −1 is not a square in K (design/decisions.md S45).
template <class K>
struct minus_one_is_square {};

// K is a field in which −1 is known not to be a square.
template <class K>
concept minus_one_not_square = field<K> && requires {
    { minus_one_is_square<K>::value } -> std::convertible_to<bool>;
} && !minus_one_is_square<K>::value;

namespace structures {

// (V, +, ·) over a field K: an abelian group under +, with a scalar multiplication K × V → V such
// that (a + b)v = av + bv, a(u + v) = au + av, (ab)v = a(bv) and 1v = v. A template tag: the field
// is part of the structure (Q² and Z/7Z² are vector spaces over different fields), and a type
// declares it for one field, the one its scalars belong to.
template <lever::field K>
struct vector_space {};

} // namespace structures

// Syntax of a vector space V over K: +, −, unary −, the scalar multiplication on both sides (k * v
// and v * k), equality, and the zero vector as V(). The results may be lazy expressions.
template <class V, class K>
concept vector_space_syntax = std::regular<V> && requires(V const u, V const v, K const k) {
    { u + v } -> std::convertible_to<V>;
    { u - v } -> std::convertible_to<V>;
    { -u } -> std::convertible_to<V>;
    { k * u } -> std::convertible_to<V>;
    { u * k } -> std::convertible_to<V>;
};

// V declares itself a vector space over the field K (the tag is formed only once K is a field).
template <class V, class K>
concept vector_space = field<K> && adheres_to<V, structures::vector_space<K>> && vector_space_syntax<V, K>;

namespace structures {

// An associative unital algebra over a field K: a ring that is a vector space over K, the two
// multiplications compatible, k(ab) = (ka)b = a(kb). The square matrices Kⁿˣⁿ (design/decisions.md
// S46).
template <lever::field K>
struct algebra_over : ring, vector_space<K> {};

} // namespace structures

// A declares itself an algebra over the field K.
template <class A, class K>
concept algebra_over = ring<A> && vector_space<A, K> && adheres_to<A, structures::algebra_over<K>>;

} // namespace lever
