// The protocol of complex numbers (design/decisions.md S53): a type that declares
// `using lever_complex_parts = K;`, offers z.real() and z.imag() (values of K) and is built from two
// parts, Z(re, im), is a complex number over K for the functions of the library — lever::exp(z,
// lever::approximate) of <lever/elementary_functions> — without the domain of the functions including the
// type's. An honest opt-in (charter §4.6): lever::complex<K> declares it; std::complex declares
// nothing.
#pragma once

#include <concepts>
#include <type_traits>

namespace lever {

// The type of the parts of a complex number of the protocol.
template <class Z>
using complex_parts_t = typename std::remove_cvref_t<Z>::lever_complex_parts;

template <class Z>
concept complex_number = requires(Z const& z) {
    typename complex_parts_t<Z>;
    { z.real() } -> std::convertible_to<complex_parts_t<Z>>;
    { z.imag() } -> std::convertible_to<complex_parts_t<Z>>;
} && std::constructible_from<std::remove_cvref_t<Z>, complex_parts_t<Z>, complex_parts_t<Z>>;

// A complex number whose parts are K.
template <class Z, class K>
concept complex_number_over = complex_number<Z> && std::same_as<complex_parts_t<Z>, K>;

} // namespace lever
