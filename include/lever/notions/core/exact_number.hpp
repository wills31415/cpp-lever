// The protocols of exact numbers (design/decisions.md S60): what a library may read of an unbounded
// integer or an exact fraction without including the type's domain (charter §5.2, no bridge header).
//
// An unbounded integer declares the type of its magnitude, `using lever_unbounded_integer = M;` (M a
// natural number type: `M::from_words(words)` builds one from its digits in base 2^64, least
// significant first, `m.words()` gives them back, `<` orders them), and offers n.magnitude() (an M),
// n.bit_length(), a construction from an M (the non-negative value) and from an int, and +, − and <.
// lever::integer declares it, M = lever::big_integers::natural.
//
// An exact fraction declares the type of its numerator and denominator, `using lever_exact_fraction =
// N;` (N an unbounded integer), and offers p.numerator() and p.denominator(), the fraction in lowest
// terms with a positive denominator. lever::rational declares it, N = lever::integer.
//
// The draws of lever::random read them (uniform_below, uniform_int, bernoulli_trial): with the headers
// of the two libraries, in any order. A type of the user declares them too (an honest opt-in, §4.6: the
// declaration states what the type is).
#pragma once

#include <concepts>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace lever {

template <class N>
using unbounded_integer_magnitude_t = typename std::remove_cvref_t<N>::lever_unbounded_integer;

template <class N>
concept unbounded_integer = requires { typename unbounded_integer_magnitude_t<N>; } &&
    requires(std::remove_cvref_t<N> const& n, unbounded_integer_magnitude_t<N> const& m) {
        { n.magnitude() } -> std::convertible_to<unbounded_integer_magnitude_t<N> const&>;
        { n.bit_length() } -> std::convertible_to<std::size_t>;
        { unbounded_integer_magnitude_t<N>::from_words(m.words()) } -> std::same_as<unbounded_integer_magnitude_t<N>>;
        { m < m } -> std::convertible_to<bool>;
        { n < n } -> std::convertible_to<bool>;
        { n + n } -> std::convertible_to<std::remove_cvref_t<N>>;
        { n - n } -> std::convertible_to<std::remove_cvref_t<N>>;
    } && std::constructible_from<std::remove_cvref_t<N>, unbounded_integer_magnitude_t<N>> &&
    std::constructible_from<std::remove_cvref_t<N>, int>;

template <class P>
using exact_fraction_integer_t = typename std::remove_cvref_t<P>::lever_exact_fraction;

template <class P>
concept exact_fraction = requires { typename exact_fraction_integer_t<P>; } && unbounded_integer<exact_fraction_integer_t<P>> &&
    requires(std::remove_cvref_t<P> const& p) {
        { p.numerator() } -> std::convertible_to<exact_fraction_integer_t<P> const&>;
        { p.denominator() } -> std::convertible_to<exact_fraction_integer_t<P> const&>;
    };

} // namespace lever
