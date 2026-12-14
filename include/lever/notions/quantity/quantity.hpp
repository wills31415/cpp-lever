// Physical quantities: a value of a number type T in a unit U known at compile time, the number type
// first, as std::chrono::duration<Rep, Period> (charter §5.2 point 5; design/decisions.md S9, S36,
// S47).
//
//     using namespace lever::si;
//     lever::quantity<int, kilometre> a = 3 * kilometre;
//     lever::quantity<int, metre> b = a;               // × 1000, exact: implicit
//     auto d = a + 500 * metre;                        // the common unit: quantity<int, metre>, 3500
//     auto v = 3.0 * metre / second;                   // over double
//     auto e = 0.5 * (2.0 * kilogram) * pow<2>(v);     // ½ m v² = 9 J, a quantity<double, joule>
//     b.value() == 3000 && b.in(kilometre) == 3;       // the number of units; in another unit (exact)
//     lever::cast<kilometre>(1500 * metre);            // 1 km: an explicit conversion, truncated
//
// T is any number type, or a module (`quantity<vector<double, 3>, metre / second>`: the unit applies
// to the whole vector, S36); a quantity is never inside another type (vector<quantity>, refused by
// vector's field requirement). The value is in the unit of the type; the dimension follows from the
// unit, and only quantities of one dimension add, subtract and compare.
//
// Conversions between units of one dimension (S47): implicit when exact — an integer factor for an
// integer type (km → m); any rational factor for a field (rational); for float and double a factor
// that is an integer or the inverse of one, applied by one correctly rounded multiplication or
// division (the reference, S27); never a factor with π (degree → radian) except by lever::cast.
// lever::cast<U>(q) converts explicitly: truncated toward zero for an integer type (exactly computed
// first), and for float and double with any factor, lever::cast<U>(q, lever::approximate) — within 2
// units in the last place (the factor computed in double-double arithmetic, rounded once, then one
// multiplication).
//
// Costs: O(1) operations of T; a conversion one multiplication or division of T.
#pragma once

#include <lever/notions/algebra/structures.hpp>
#include <lever/notions/core/approximate.hpp>
#include <lever/notions/quantity/dimension.hpp>
#include <lever/notions/quantity/unit.hpp>
#include <lever/notions/rational/ratio.hpp> // lever: specialization (exponents and factors in ℚ, design/decisions.md S9)

#include <climits>
#include <compare>
#include <concepts>
#include <cstdint>
#include <type_traits>

namespace lever {

template <class T, auto U>
    requires unit_constant<decltype(U)>
class quantity;

namespace detail {

template <class Q>
inline constexpr bool is_quantity = false;
template <class T, auto U>
inline constexpr bool is_quantity<quantity<T, U>> = true;

} // namespace detail

// Any quantity of dimension D, whatever its unit and its number type: the parameter of a function that
// takes, say, any length (design/decisions.md S47, the review).
//
//     auto duration(lever::quantity_of<lever::dimensions::length> auto d,
//                   lever::quantity_of<lever::dimensions::velocity> auto v) { return d / v; }
//     duration(3 * si::kilometre, 1.5 * si::metre / si::second).in(si::second);   // 2000.0
template <class Q, dimension D>
concept quantity_of = detail::is_quantity<std::remove_cvref_t<Q>> && std::remove_cvref_t<Q>::dim == D;

// What a quantity holds: a copyable value that adds and subtracts, never a quantity (one form, S36).
template <class T>
concept quantity_value = std::copyable<T> && !detail::is_quantity<T> && !unit_constant<T> && requires(T const a, T const b) {
    { a + b } -> std::convertible_to<T>;
    { a - b } -> std::convertible_to<T>;
};

namespace detail::quantities {

template <class T>
concept integral = std::integral<T> && !std::same_as<T, bool>;

template <class T>
concept floating = std::same_as<T, float> || std::same_as<T, double>;

// The number types for which the library applies a factor: machine integers, floating-point types,
// and the fields of algebra.
template <class T>
concept scalar = integral<T> || floating<T> || field<T>;

// A value of From converts to To without loss: the exact rule of design/decisions.md S29 between
// machine numbers (an integer into an integer type whose range holds its own, or into a floating-point
// type whose significand holds it; a floating-point type into one that holds all its values), and for
// any other type an implicit conversion that braces accept.
// The significant bits of a machine number, and its sign (without <limits>: 86 M instructions of
// compile time).
template <class T>
consteval int digits() {
    if constexpr (std::same_as<T, float>) {
        return 24;
    } else if constexpr (std::same_as<T, double>) {
        return 53;
    } else {
        return static_cast<int>(sizeof(T) * CHAR_BIT) - (std::is_signed_v<T> ? 1 : 0);
    }
}

template <class From, class To>
consteval bool widening() {
    if constexpr (std::same_as<From, To>) {
        return true;
    } else if constexpr (integral<From> && integral<To>) {
        return std::is_signed_v<From> == std::is_signed_v<To> ? digits<From>() <= digits<To>()
                                                              : !std::is_signed_v<From> && digits<From>() < digits<To>();
    } else if constexpr (integral<From> && floating<To>) {
        return digits<From>() <= digits<To>();
    } else if constexpr (floating<From> && floating<To>) {
        return digits<From>() <= digits<To>(); // float into double
    } else if constexpr (std::is_arithmetic_v<From> && std::is_arithmetic_v<To>) {
        return false;
    } else {
        return requires(From const& x) { To{x}; };
    }
}

template <class From, class To>
concept widens = widening<From, To>();

// Whether the factor f (the magnitude of the source unit over the target's) applies exactly to T.
template <class T, magnitude f>
consteval bool exact_factor() {
    if constexpr (f == magnitude(1)) {
        return true;
    } else if constexpr (f.pi != 0) {
        return false; // π is in no exact type
    } else if constexpr (integral<T>) {
        return f.is_integer();
    } else if constexpr (floating<T>) {
        // An integer or the inverse of one, exactly representable: one correctly rounded operation.
        constexpr magnitude inverse = magnitude(1) / f;
        if constexpr (f.is_integer()) {
            return f.integer() <= (std::int64_t{1} << 53);
        } else if constexpr (inverse.is_integer()) {
            return inverse.integer() <= (std::int64_t{1} << 53);
        } else {
            return false;
        }
    } else {
        return field<T>; // any rational factor; other types: the same magnitude only
    }
}

// The integer n in a field T. A field promises T(int) and nothing wider (lever::ring): a type of
// the user may take an int only, and an int64 given to it would be narrowed in silence — one
// astronomical unit times one hour is 538 552 334 520 000 m·s. So n is given whole where braces
// accept it, and is otherwise rebuilt from digits of 15 bits with the operations of the field.
template <class T>
constexpr T field_integer(std::int64_t n) {
    if constexpr (requires { T{n}; }) {
        return T{n};
    } else {
        std::uint64_t const size = n < 0 ? std::uint64_t{0} - static_cast<std::uint64_t>(n) : static_cast<std::uint64_t>(n);
        T const base(1 << 15);
        T r(0);
        for (int shift = 60; shift >= 0; shift -= 15) {
            r = static_cast<T>(static_cast<T>(r * base) + T(static_cast<int>((size >> shift) & 0x7fff)));
        }
        return n < 0 ? static_cast<T>(-r) : r;
    }
}

// x · f, f exact for T (exact_factor).
template <class T, magnitude f>
constexpr T apply(T const& x) {
    if constexpr (f == magnitude(1)) {
        return x;
    } else if constexpr (integral<T>) {
        return static_cast<T>(x * static_cast<T>(f.integer()));
    } else if constexpr (floating<T>) {
        constexpr magnitude inverse = magnitude(1) / f;
        if constexpr (f.is_integer()) {
            return x * static_cast<T>(f.integer());
        } else {
            return x / static_cast<T>(inverse.integer());
        }
    } else {
        // A field: x · p · 10^e / q.
        T r = x;
        T const ten(10);
        r = static_cast<T>(r * field_integer<T>(f.coefficient.num));
        for (int i = 0; i < f.ten; ++i) r = static_cast<T>(r * ten);
        for (int i = 0; i < -f.ten; ++i) r = static_cast<T>(r / ten);
        return static_cast<T>(r / field_integer<T>(f.coefficient.den));
    }
}

template <class T>
consteval auto structure() {
    if constexpr (field<T>) {
        return structures::vector_space<T>{};
    } else {
        return;
    }
}

// An lvalue of type T, in unevaluated operands only (std::declval without <utility>).
template <class T>
T const& lvalue() noexcept;

// The unit in which two units of one dimension (and one power of π) are both integers: the gcd of
// their magnitudes.
template <unit_value A, unit_value B>
inline constexpr unit_value common_unit = {A.dim, magnitude_gcd(A.magnitude, B.magnitude)};

// A double-double value (hi + lo), for the factor of an approximate cast: two_sum, and products by
// Veltkamp's splitting (no fma, constant evaluation).
struct double_double {
    double hi, lo;
};

consteval double_double two_sum(double a, double b) {
    double const s = a + b;
    double const v = s - a;
    return {s, (a - (s - v)) + (b - v)};
}

consteval double_double two_product(double a, double b) {
    auto const split = [](double x) {
        double const t = 134217729.0 * x; // 2^27 + 1
        double const high = t - (t - x);
        return double_double{high, x - high};
    };
    double const p = a * b;
    auto const [ah, al] = split(a);
    auto const [bh, bl] = split(b);
    return {p, ((ah * bh - p) + ah * bl + al * bh) + al * bl};
}

consteval double_double multiply(double_double a, double_double b) {
    double_double const p = two_product(a.hi, b.hi);
    double const lo = p.lo + (a.hi * b.lo + a.lo * b.hi);
    return two_sum(p.hi, lo);
}

consteval double_double divide(double_double a, double_double b) {
    double const q1 = a.hi / b.hi;
    double_double const r = multiply(b, {q1, 0});
    double_double const d = two_sum(a.hi - r.hi, a.lo - r.lo);
    double const q2 = (d.hi + d.lo) / b.hi;
    return two_sum(q1, q2);
}

consteval double_double from_integer(std::int64_t n) {
    double const hi = static_cast<double>(n);
    return {hi, static_cast<double>(n - static_cast<std::int64_t>(hi))};
}

// f = c · 10^e · π^k in double-double arithmetic (relative error far below 2^-100), rounded once.
template <magnitude f>
consteval double factor() {
    constexpr double_double pi = {0x1.921fb54442d18p+1, 0x1.1a62633145c07p-53};
    double_double r = divide(from_integer(f.coefficient.num), from_integer(f.coefficient.den));
    for (int i = 0; i < f.ten; ++i) r = multiply(r, {10, 0});
    for (int i = 0; i < -f.ten; ++i) r = divide(r, {10, 0});
    for (int i = 0; i < f.pi; ++i) r = multiply(r, pi);
    for (int i = 0; i < -f.pi; ++i) r = divide(r, pi);
    return r.hi + r.lo;
}

// ⌊|x · p · 10^e / q|⌋ with the sign of the product, for an integer type: exact before truncation.
template <class T, magnitude f>
constexpr T truncate(T const& x) {
    // Multiply first by the integer part of the scale, divide last: x · num · 10^max(e,0) / (den · 10^max(−e,0)).
    T r = static_cast<T>(x * static_cast<T>(f.coefficient.num));
    for (int i = 0; i < f.ten; ++i) r = static_cast<T>(r * 10);
    T divisor = static_cast<T>(f.coefficient.den);
    for (int i = 0; i < -f.ten; ++i) divisor = static_cast<T>(divisor * 10);
    return static_cast<T>(r / divisor); // C++ division truncates toward zero
}

} // namespace detail::quantities

template <class T, auto U>
    requires unit_constant<decltype(U)>
class quantity {
    static_assert(quantity_value<T>, "a quantity holds a number or a module, never a quantity (S36)");

public:
    // Quantities of one unit over a field K form a line over K (a vector space of dimension 1, S9).
    using lever_structure = decltype(detail::quantities::structure<T>());
    using value_type = T;
    using unit_type = decltype(U);
    static constexpr unit_value unit_of = unit_type::value;
    static constexpr dimension dim = unit_of.dim;

    // Zero.
    constexpr quantity() : value_{} {}

    // x units: explicit, the unit is the type's.
    constexpr explicit quantity(T const& x) : value_(x) {}

    // From a quantity of the same dimension in another unit or type: implicit when the conversion is
    // exact (S47); lever::cast otherwise.
    template <class T2, auto U2>
        requires(!std::same_as<quantity<T2, U2>, quantity> && decltype(U2)::dim == dim &&
                 detail::quantities::widens<T2, T> &&
                 detail::quantities::exact_factor<T, decltype(U2)::magnitude / unit_of.magnitude>())
    constexpr quantity(quantity<T2, U2> const& q)
        : value_(detail::quantities::apply<T, decltype(U2)::magnitude / unit_of.magnitude>(T(q.value()))) {}

    // The number of units.
    constexpr T const& value() const noexcept { return value_; }

    // The number of units of u (of the same dimension), exactly.
    template <unit_constant V>
        requires(V::dim == dim && detail::quantities::exact_factor<T, unit_of.magnitude / V::magnitude>())
    constexpr T in(V) const {
        return detail::quantities::apply<T, unit_of.magnitude / V::magnitude>(value_);
    }

private:
    T value_;
};

// x · u: x units of u; x is a number or a module, never a unit or a quantity.
template <quantity_value T, unit_value V>
constexpr quantity<T, unit<V>{}> operator*(T const& x, unit<V>) {
    return quantity<T, unit<V>{}>(x);
}
// x / u: x units of 1/u.
template <quantity_value T, unit_value V>
constexpr quantity<T, unit<detail::unit_quotient<unit_value{dimensions::dimensionless, magnitude(1)}, V>>{}>
operator/(T const& x, unit<V>) {
    return quantity<T, unit<detail::unit_quotient<unit_value{dimensions::dimensionless, magnitude(1)}, V>>{}>(x);
}

// q · u and q / u: the same number in the product or quotient unit.
template <class T, auto U, unit_value V>
constexpr quantity<T, unit<detail::unit_product<decltype(U)::value, V>>{}> operator*(quantity<T, U> const& q, unit<V>) {
    return quantity<T, unit<detail::unit_product<decltype(U)::value, V>>{}>(q.value());
}
template <class T, auto U, unit_value V>
constexpr quantity<T, unit<detail::unit_quotient<decltype(U)::value, V>>{}> operator/(quantity<T, U> const& q, unit<V>) {
    return quantity<T, unit<detail::unit_quotient<decltype(U)::value, V>>{}>(q.value());
}

namespace detail::quantities {

// The common quantity of two of one dimension: the common type of the values, the common unit.
template <class T1, auto U1, class T2, auto U2>
using common = quantity<std::remove_cvref_t<decltype(lvalue<T1>() + lvalue<T2>())>,
                        unit<common_unit<decltype(U1)::value, decltype(U2)::value>>{}>;

template <class T1, auto U1, class T2, auto U2>
concept addable = decltype(U1)::dim == decltype(U2)::dim && decltype(U1)::magnitude.pi == decltype(U2)::magnitude.pi &&
                  std::convertible_to<quantity<T1, U1>, common<T1, U1, T2, U2>> &&
                  std::convertible_to<quantity<T2, U2>, common<T1, U1, T2, U2>>;

} // namespace detail::quantities

// Two quantities can be added, subtracted or compared only if they have the same dimension; in
// different units, in their common unit (the gcd of the magnitudes: km + m is in metres).
template <class T1, auto U1, class T2, auto U2>
    requires detail::quantities::addable<T1, U1, T2, U2>
constexpr auto operator+(quantity<T1, U1> const& a, quantity<T2, U2> const& b) {
    using C = detail::quantities::common<T1, U1, T2, U2>;
    return C(static_cast<typename C::value_type>(C(a).value() + C(b).value()));
}

template <class T1, auto U1, class T2, auto U2>
    requires detail::quantities::addable<T1, U1, T2, U2>
constexpr auto operator-(quantity<T1, U1> const& a, quantity<T2, U2> const& b) {
    using C = detail::quantities::common<T1, U1, T2, U2>;
    return C(static_cast<typename C::value_type>(C(a).value() - C(b).value()));
}

template <class T, auto U>
    requires requires(T const x) { -x; }
constexpr quantity<T, U> operator-(quantity<T, U> const& a) {
    return quantity<T, U>(static_cast<T>(-a.value()));
}
template <class T, auto U>
constexpr quantity<T, U> operator+(quantity<T, U> const& a) {
    return a;
}

template <class T1, auto U1, class T2, auto U2>
    requires detail::quantities::addable<T1, U1, T2, U2>
constexpr bool operator==(quantity<T1, U1> const& a, quantity<T2, U2> const& b) {
    using C = detail::quantities::common<T1, U1, T2, U2>;
    return C(a).value() == C(b).value();
}

// The order, where the common value type has one: the order of the values in the common unit, of the
// value type's category (std::partial_ordering over double, std::strong_ordering over integers).
template <class T1, auto U1, class T2, auto U2>
    requires detail::quantities::addable<T1, U1, T2, U2> &&
             std::three_way_comparable<typename detail::quantities::common<T1, U1, T2, U2>::value_type>
constexpr auto operator<=>(quantity<T1, U1> const& a, quantity<T2, U2> const& b) {
    using C = detail::quantities::common<T1, U1, T2, U2>;
    return C(a).value() <=> C(b).value();
}

// Products and quotients: units (dimensions and magnitudes) multiply and divide; the values as T's.
template <class T1, auto U1, class T2, auto U2>
    requires requires(T1 const x, T2 const y) { x * y; }
constexpr auto operator*(quantity<T1, U1> const& a, quantity<T2, U2> const& b) {
    using T = std::remove_cvref_t<decltype(a.value() * b.value())>;
    return quantity<T, unit<detail::unit_product<decltype(U1)::value, decltype(U2)::value>>{}>(a.value() * b.value());
}

template <class T1, auto U1, class T2, auto U2>
    requires requires(T1 const x, T2 const y) { x / y; }
constexpr auto operator/(quantity<T1, U1> const& a, quantity<T2, U2> const& b) {
    using T = std::remove_cvref_t<decltype(a.value() / b.value())>;
    return quantity<T, unit<detail::unit_quotient<decltype(U1)::value, decltype(U2)::value>>{}>(a.value() / b.value());
}

// Scalar multiplication: a number (never a quantity or a unit) times a quantity.
template <class S, class T, auto U>
    requires(!detail::is_quantity<S> && !unit_constant<S> && requires(S const s, T const x) { s * x; })
constexpr auto operator*(S const& s, quantity<T, U> const& q) {
    using R = std::remove_cvref_t<decltype(s * q.value())>;
    return quantity<R, U>(s * q.value());
}
template <class S, class T, auto U>
    requires(!detail::is_quantity<S> && !unit_constant<S> && requires(S const s, T const x) { x * s; })
constexpr auto operator*(quantity<T, U> const& q, S const& s) {
    using R = std::remove_cvref_t<decltype(q.value() * s)>;
    return quantity<R, U>(q.value() * s);
}
template <class S, class T, auto U>
    requires(!detail::is_quantity<S> && !unit_constant<S> && requires(S const s, T const x) { x / s; })
constexpr auto operator/(quantity<T, U> const& q, S const& s) {
    using R = std::remove_cvref_t<decltype(q.value() / s)>;
    return quantity<R, U>(q.value() / s);
}
template <class S, class T, auto U>
    requires(!detail::is_quantity<S> && !unit_constant<S> && requires(S const s, T const x) { s / x; })
constexpr auto operator/(S const& s, quantity<T, U> const& q) {
    using R = std::remove_cvref_t<decltype(s / q.value())>;
    return quantity<R, unit<detail::unit_quotient<unit_value{dimensions::dimensionless, magnitude(1)}, decltype(U)::value>>{}>(
        s / q.value());
}

// q^k for an integer k known at compile time: the unit to the power k, the value x^k (k < 0: 1/x^|k|,
// with T's division and its rule for zero). A non-integer power is refused: √2 ∉ ℚ (S9).
template <ratio y, class T, auto U>
    requires(y.is_integer() && requires(T const x) { x * x; })
constexpr auto pow(quantity<T, U> const& q) {
    constexpr int k = static_cast<int>(y.num);
    using R = std::remove_cvref_t<decltype(q.value() * q.value())>;
    R result = static_cast<R>(T(1));
    R base = static_cast<R>(q.value());
    for (int e = k >= 0 ? k : -k; e != 0; e >>= 1) {
        if ((e & 1) != 0) result = static_cast<R>(result * base);
        if (e > 1) base = static_cast<R>(base * base);
    }
    if constexpr (k < 0) {
        result = static_cast<R>(R(1) / result);
    }
    return quantity<R, unit<detail::unit_power<decltype(U)::value, static_cast<int>(y.num)>>{}>(result);
}

// An explicit conversion to the unit V, of the same dimension. Integer types: the exact value x · f
// truncated toward zero; floating-point types: when the conversion is exact (an integer factor or the
// inverse of one), the same as the implicit conversion; with any other factor, ask for
// lever::approximate. Fields: exact (no π).
template <auto V, class T, auto U>
    requires(unit_constant<decltype(V)> && decltype(V)::dim == decltype(U)::dim)
constexpr quantity<T, V> cast(quantity<T, U> const& q) {
    constexpr magnitude f = decltype(U)::magnitude / decltype(V)::magnitude;
    if constexpr (detail::quantities::exact_factor<T, f>()) {
        return quantity<T, V>(detail::quantities::apply<T, f>(q.value()));
    } else if constexpr (detail::quantities::integral<T>) {
        static_assert(f.pi == 0, "a factor with π applies to no integer type: convert a floating-point quantity");
        return quantity<T, V>(detail::quantities::truncate<T, f>(q.value()));
    } else {
        static_assert(detail::quantities::exact_factor<T, f>(),
                      "this conversion is not exact for the type: ask for lever::cast<U>(q, lever::approximate)");
        return quantity<T, V>(q.value());
    }
}

// The approximate conversion of a floating-point quantity: x times the factor rounded once (within 2
// units in the last place of the exact x · f).
template <auto V, class T, auto U>
    requires(unit_constant<decltype(V)> && decltype(V)::dim == decltype(U)::dim && detail::quantities::floating<T>)
constexpr quantity<T, V> cast(quantity<T, U> const& q, approximate_t) {
    constexpr magnitude f = decltype(U)::magnitude / decltype(V)::magnitude;
    constexpr T c = static_cast<T>(detail::quantities::factor<f>());
    return quantity<T, V>(q.value() * c);
}

} // namespace lever
