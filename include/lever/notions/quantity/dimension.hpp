// Dimensions of the International System of Quantities (design/decisions.md S9): the exponents of
// the seven base quantities, exact rationals computed at compile time (charter §5.5).
//
//     using namespace lever::dimensions;
//     static_assert(force == mass * length / pow<2>(time));
//     static_assert(pow<1/2_q>(area) == length && root<2>(area) == length);
//
// A dimension is a value: L^a M^b T^c I^d Θ^e N^f J^g, written multiplicatively (the dimensions
// form a vector space over ℚ, its sum written as a product). It is a structural type, so a quantity
// takes it as a template argument: quantity<length / time, K>. Every operation is consteval: an
// exponent that leaves the range of lever::ratio is a compile error.
#pragma once

#include <lever/notions/rational/ratio.hpp> // lever: specialization (exponents in ℚ, design/decisions.md S9)

namespace lever {

// Exponents of the base quantities, in the order of the SI Brochure (9th edition, 2019, §2.3.3).
// Public members: a template argument requires it (they are its value, read and compared).
struct dimension {
    ratio length;             // L
    ratio mass;               // M
    ratio time;               // T
    ratio current;            // I, electric current
    ratio temperature;        // Θ, thermodynamic temperature
    ratio amount;             // N, amount of substance
    ratio luminous_intensity; // J

    friend constexpr bool operator==(dimension const&, dimension const&) = default;

    // Product of dimensions: exponents add.
    friend consteval dimension operator*(dimension const& a, dimension const& b) {
        return {a.length + b.length,           a.mass + b.mass,
                a.time + b.time,               a.current + b.current,
                a.temperature + b.temperature, a.amount + b.amount,
                a.luminous_intensity + b.luminous_intensity};
    }

    // Quotient of dimensions: exponents subtract.
    friend consteval dimension operator/(dimension const& a, dimension const& b) {
        return {a.length - b.length,           a.mass - b.mass,
                a.time - b.time,               a.current - b.current,
                a.temperature - b.temperature, a.amount - b.amount,
                a.luminous_intensity - b.luminous_intensity};
    }
};

namespace detail {

// d^y, under a name of its own: the overloads of pow for quantities name it in their return type.
consteval dimension dimension_power(dimension const& d, ratio y) {
    return {d.length * y,      d.mass * y,   d.time * y,
            d.current * y,     d.temperature * y,
            d.amount * y,      d.luminous_intensity * y};
}

} // namespace detail

// Products, quotients and powers of dimensions as variable templates, for template arguments in
// signatures: their initializers are always constant-evaluated, whereas a consteval call written in
// a template argument list during deduction is rejected by MSVC (CI, 2026-12-06).
template <dimension A, dimension B>
inline constexpr dimension dimension_product = A * B;
template <dimension A, dimension B>
inline constexpr dimension dimension_quotient = A / B;
template <dimension D, ratio y>
inline constexpr dimension dimension_power_v = detail::dimension_power(D, y);

// d^y for an exact rational y: exponents are multiplied by y.
template <ratio y>
consteval dimension pow(dimension const& d) {
    return detail::dimension_power(d, y);
}

// The y-th root, d^(1/y), y ≠ 0 (y = 0 is a compile error: a division by zero).
template <ratio y>
consteval dimension root(dimension const& d) {
    return pow<1 / y>(d);
}

namespace dimensions {

// Dimension one: dimensionless quantities (ratios of quantities of one dimension).
inline constexpr dimension dimensionless{0, 0, 0, 0, 0, 0, 0};

// The seven base quantities (SI Brochure, 9th edition, 2019, table 3).
inline constexpr dimension length{1, 0, 0, 0, 0, 0, 0};
inline constexpr dimension mass{0, 1, 0, 0, 0, 0, 0};
inline constexpr dimension time{0, 0, 1, 0, 0, 0, 0};
inline constexpr dimension electric_current{0, 0, 0, 1, 0, 0, 0};
inline constexpr dimension temperature{0, 0, 0, 0, 1, 0, 0};
inline constexpr dimension amount_of_substance{0, 0, 0, 0, 0, 1, 0};
inline constexpr dimension luminous_intensity{0, 0, 0, 0, 0, 0, 1};

// A few derived quantities, by their definitions.
inline constexpr dimension area = length * length;
inline constexpr dimension volume = area * length;
inline constexpr dimension frequency = dimensionless / time;
inline constexpr dimension velocity = length / time;
inline constexpr dimension acceleration = velocity / time;
inline constexpr dimension momentum = mass * velocity;
inline constexpr dimension force = mass * acceleration;
inline constexpr dimension pressure = force / area;
inline constexpr dimension energy = force * length;
inline constexpr dimension power = energy / time;
inline constexpr dimension electric_charge = electric_current * time;
inline constexpr dimension voltage = power / electric_current;
inline constexpr dimension resistance = voltage / electric_current;

} // namespace dimensions

} // namespace lever
