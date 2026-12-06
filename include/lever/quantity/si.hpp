// The International System of Units: its coherent units, as constants (design/decisions.md S9).
//
// Content dated and versioned (charter §5.2 point 5): The International System of Units (SI),
// SI Brochure, 9th edition, 2019, Bureau International des Poids et Mesures (BIPM); base units in
// its table 2, coherent derived units with special names in its table 4.
//
//     using namespace lever::si;
//     auto f = K(2) * kilogram * metre / (second * second); // equal to K(2) * newton
#pragma once

#include <lever/quantity/dimension.hpp>
#include <lever/quantity/quantity.hpp>

namespace lever::si {

// Edition of the SI Brochure this content follows.
inline constexpr int brochure_edition = 9;
inline constexpr int brochure_year = 2019;

// Base units (table 2).
inline constexpr unit<dimensions::length> metre{};
inline constexpr unit<dimensions::mass> kilogram{};
inline constexpr unit<dimensions::time> second{};
inline constexpr unit<dimensions::electric_current> ampere{};
inline constexpr unit<dimensions::temperature> kelvin{};
inline constexpr unit<dimensions::amount_of_substance> mole{};
inline constexpr unit<dimensions::luminous_intensity> candela{};

// Coherent derived units with special names (table 4), from their definitions in base units.
inline constexpr auto hertz = unit<dimensions::dimensionless>{} / second;
inline constexpr auto newton = kilogram * metre / (second * second);
inline constexpr auto pascal = newton / (metre * metre);
inline constexpr auto joule = newton * metre;
inline constexpr auto watt = joule / second;
inline constexpr auto coulomb = ampere * second;
inline constexpr auto volt = watt / ampere;
inline constexpr auto ohm = volt / ampere;

} // namespace lever::si
