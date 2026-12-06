// Physical quantities, parameterized by the number type (charter §5.2 point 5; design/decisions.md S9).
//
//     using namespace lever::si;
//     auto v = K(3) * metre / second;          // quantity<dimensions::velocity, K>
//     auto e = K(1) / K(2) * m * pow<2>(v);    // kinetic energy, quantity<dimensions::energy, K>
//     K n = (d / metre).value();               // a value only through a unit
//
// quantity<D, K> is a value of the number type K in the coherent SI unit of the dimension D. K is a
// field (exact arithmetic: lever::rational, Z/pZ); a floating-point type is no field (charter
// §2.1) and waits for the approximate structures of `fpa`. Every operation is exact relative to the
// arithmetic of K (charter §4.6), constexpr, and costs O(1) operations of K. Quantities of one
// dimension form a vector space of dimension 1 over K, by explicit opt-in.
#pragma once

#include <lever/algebra/structures.hpp>
#include <lever/quantity/dimension.hpp>
#include <lever/rational/ratio.hpp> // lever: specialization (exponents in ℚ, design/decisions.md S9)

#include <concepts>
#include <cstdint>
#include <type_traits>

namespace lever {

// The coherent SI unit of dimension D: the unit in which a quantity of dimension D holds its value.
// An empty constant; units multiply and divide like their dimensions (lever::si names them).
template <dimension D>
struct unit {
    friend constexpr bool operator==(unit, unit) = default;
};

template <dimension D, field K>
class quantity;

namespace detail {

// The only way in and out of a quantity's value, for the operations below.
struct quantity_access {
    template <dimension D, class K>
    static constexpr quantity<D, K> make(K const& value) {
        return quantity<D, K>(value);
    }
    template <dimension D, class K>
    static constexpr K const& value(quantity<D, K> const& q) noexcept {
        return q.value_;
    }
};

// x^n for n ≥ 0, by squaring: O(log n) operations of K.
template <class K>
constexpr K power(K x, std::uint64_t n) {
    K result(1);
    while (n != 0) {
        if (n & 1) result = result * x;
        n >>= 1;
        if (n != 0) x = x * x;
    }
    return result;
}

} // namespace detail

// Two quantities can be added, subtracted or compared only if they have the same dimension.
template <dimension A, dimension B>
concept same_dimension = A == B;

template <dimension D, field K>
class quantity {
public:
    using lever_structure = structures::vector_space<K>; // one dimension: a line over K
    using scalar_type = K;

    // Zero.
    constexpr quantity() : value_(0) {}

    // The value, for a dimensionless quantity only: any other one is read through a unit,
    // (d / si::metre).value().
    constexpr K const& value() const noexcept
        requires(D == dimensions::dimensionless)
    {
        return value_;
    }

    friend constexpr bool operator==(quantity const&, quantity const&) = default;

    // Order within one dimension, when K has one (Z/pZ has none).
    friend constexpr bool operator<(quantity const& a, quantity const& b)
        requires std::totally_ordered<K>
    {
        return a.value_ < b.value_;
    }
    friend constexpr bool operator>(quantity const& a, quantity const& b)
        requires std::totally_ordered<K>
    {
        return b.value_ < a.value_;
    }
    friend constexpr bool operator<=(quantity const& a, quantity const& b)
        requires std::totally_ordered<K>
    {
        return !(b.value_ < a.value_);
    }
    friend constexpr bool operator>=(quantity const& a, quantity const& b)
        requires std::totally_ordered<K>
    {
        return !(a.value_ < b.value_);
    }

private:
    friend struct detail::quantity_access;
    constexpr explicit quantity(K const& value) : value_(value) {}

    K value_;
};

// k · unit: the quantity of value k in that unit. K is the type of k: an `int` is no field, so
// 3 * si::metre is refused; write K(3) * si::metre (design/decisions.md S9).
template <field K, dimension D>
constexpr quantity<D, K> operator*(K const& k, unit<D>) {
    return detail::quantity_access::make<D>(k);
}

template <field K, dimension D>
constexpr quantity<dimension_quotient<dimensions::dimensionless, D>, K> operator/(K const& k, unit<D>) {
    return detail::quantity_access::make<dimension_quotient<dimensions::dimensionless, D>>(k);
}

template <dimension A, dimension B>
constexpr unit<dimension_product<A, B>> operator*(unit<A>, unit<B>) {
    return {};
}

template <dimension A, dimension B>
constexpr unit<dimension_quotient<A, B>> operator/(unit<A>, unit<B>) {
    return {};
}

// Sum and difference: only within one dimension.
template <dimension A, dimension B, field K>
    requires same_dimension<A, B>
constexpr quantity<A, K> operator+(quantity<A, K> const& a, quantity<B, K> const& b) {
    using access = detail::quantity_access;
    return access::make<A>(K(access::value(a) + access::value(b)));
}

template <dimension A, dimension B, field K>
    requires same_dimension<A, B>
constexpr quantity<A, K> operator-(quantity<A, K> const& a, quantity<B, K> const& b) {
    using access = detail::quantity_access;
    return access::make<A>(K(access::value(a) - access::value(b)));
}

template <dimension D, field K>
constexpr quantity<D, K> operator-(quantity<D, K> const& a) {
    using access = detail::quantity_access;
    return access::make<D>(K(-access::value(a)));
}

// Product and quotient: dimensions multiply and divide.
template <dimension A, dimension B, field K>
constexpr quantity<dimension_product<A, B>, K> operator*(quantity<A, K> const& a, quantity<B, K> const& b) {
    using access = detail::quantity_access;
    return access::make<dimension_product<A, B>>(K(access::value(a) * access::value(b)));
}

// Division by a quantity of value zero violates the precondition of K's division.
template <dimension A, dimension B, field K>
constexpr quantity<dimension_quotient<A, B>, K> operator/(quantity<A, K> const& a, quantity<B, K> const& b) {
    using access = detail::quantity_access;
    return access::make<dimension_quotient<A, B>>(K(access::value(a) / access::value(b)));
}

// Scalar multiplication (the vector space over K); the scalar converts to K, as in K.
template <dimension D, field K>
constexpr quantity<D, K> operator*(std::type_identity_t<K> const& k, quantity<D, K> const& q) {
    using access = detail::quantity_access;
    return access::make<D>(K(k * access::value(q)));
}

template <dimension D, field K>
constexpr quantity<D, K> operator*(quantity<D, K> const& q, std::type_identity_t<K> const& k) {
    using access = detail::quantity_access;
    return access::make<D>(K(access::value(q) * k));
}

template <dimension D, field K>
constexpr quantity<D, K> operator/(quantity<D, K> const& q, std::type_identity_t<K> const& k) {
    using access = detail::quantity_access;
    return access::make<D>(K(access::value(q) / k));
}

template <dimension D, field K>
constexpr quantity<dimension_quotient<dimensions::dimensionless, D>, K> operator/(std::type_identity_t<K> const& k,
                                                              quantity<D, K> const& q) {
    using access = detail::quantity_access;
    return access::make<dimension_quotient<dimensions::dimensionless, D>>(K(k / access::value(q)));
}

// A quantity in a unit: q * u and q / u (so q / si::metre is dimensionless for a length q).
template <dimension D, field K, dimension E>
constexpr quantity<dimension_product<D, E>, K> operator*(quantity<D, K> const& q, unit<E>) {
    return detail::quantity_access::make<dimension_product<D, E>>(detail::quantity_access::value(q));
}

template <dimension D, field K, dimension E>
constexpr quantity<dimension_quotient<D, E>, K> operator/(quantity<D, K> const& q, unit<E>) {
    return detail::quantity_access::make<dimension_quotient<D, E>>(detail::quantity_access::value(q));
}

// q^y for an exact exponent known at compile time (charter §5.5): the dimension is D^y, and the
// value x^y must lie in K. For an integer y it does (x^y, or 1 / x^|y| for x ≠ 0: dividing by zero
// violates the precondition of K's division); for any other y it does not in general (√2 ∉ ℚ), so
// it is refused at compile time until a number type offers roots (design/decisions.md S9). The
// dimension of a root is computed on dimensions themselves: pow<1/2_q>(dimensions::area).
template <ratio y, dimension D, field K>
    requires(y.is_integer())
constexpr quantity<dimension_power_v<D, y>, K> pow(quantity<D, K> const& q) {
    using access = detail::quantity_access;
    K const& x = access::value(q);
    if constexpr (y.num >= 0) {
        return access::make<dimension_power_v<D, y>>(detail::power(x, static_cast<std::uint64_t>(y.num)));
    } else {
        return access::make<dimension_power_v<D, y>>(K(K(1) / detail::power(x, static_cast<std::uint64_t>(-y.num))));
    }
}

} // namespace lever
