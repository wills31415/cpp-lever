// The International System of Units: its base and derived units, its prefixes, and the units accepted
// for use with it, as unit constants (design/decisions.md S9, S47).
//
// Content dated and versioned (charter §5.2 point 5): The International System of Units (SI), SI
// Brochure, 9th edition, 2019, Bureau International des Poids et Mesures (BIPM): base units in its
// table 2, coherent derived units with special names in table 4, prefixes in table 7 (yocto to yotta;
// the prefixes of 2022 wait for an edition that holds them), non-SI units accepted for use with the
// SI in table 8 (those whose value is exact: not the dalton, measured).
//
//     using namespace lever::si;
//     auto f = 2 * kilogram * metre / (second * second);   // equal to 2 * newton
//     static_assert(kilo * metre == kilometre && (hour / second).magnitude == lever::magnitude(3600));
#pragma once

#include <lever/notions/quantity/dimension.hpp>
#include <lever/notions/quantity/quantity.hpp>
#include <lever/notions/quantity/unit.hpp>

namespace lever::si {

// Edition of the SI Brochure this content follows.
inline constexpr int brochure_edition = 9;
inline constexpr int brochure_year = 2019;

namespace detail {

template <dimension D, magnitude M = magnitude(1)>
inline constexpr unit<unit_value{D, M}> make{};

} // namespace detail

// The unit one (§2.3.3: the unit of dimensionless quantities), of magnitude 1. In lever::si rather
// than lever: a name `lever::one` would hide every local variable named `one` in the library's own
// namespace (MSVC C4459, an error under /WX).
inline constexpr auto one = detail::make<dimensions::dimensionless>;

// Base units (table 2).
inline constexpr auto metre = detail::make<dimensions::length>;
inline constexpr auto kilogram = detail::make<dimensions::mass>;
inline constexpr auto second = detail::make<dimensions::time>;
inline constexpr auto ampere = detail::make<dimensions::electric_current>;
inline constexpr auto kelvin = detail::make<dimensions::temperature>;
inline constexpr auto mole = detail::make<dimensions::amount_of_substance>;
inline constexpr auto candela = detail::make<dimensions::luminous_intensity>;

// Prefixes (table 7): dimensionless units of magnitude 10^k, so that kilo * metre is the kilometre.
inline constexpr auto yotta = detail::make<dimensions::dimensionless, magnitude(1, 24)>;
inline constexpr auto zetta = detail::make<dimensions::dimensionless, magnitude(1, 21)>;
inline constexpr auto exa = detail::make<dimensions::dimensionless, magnitude(1, 18)>;
inline constexpr auto peta = detail::make<dimensions::dimensionless, magnitude(1, 15)>;
inline constexpr auto tera = detail::make<dimensions::dimensionless, magnitude(1, 12)>;
inline constexpr auto giga = detail::make<dimensions::dimensionless, magnitude(1, 9)>;
inline constexpr auto mega = detail::make<dimensions::dimensionless, magnitude(1, 6)>;
inline constexpr auto kilo = detail::make<dimensions::dimensionless, magnitude(1, 3)>;
inline constexpr auto hecto = detail::make<dimensions::dimensionless, magnitude(1, 2)>;
inline constexpr auto deca = detail::make<dimensions::dimensionless, magnitude(1, 1)>;
inline constexpr auto deci = detail::make<dimensions::dimensionless, magnitude(1, -1)>;
inline constexpr auto centi = detail::make<dimensions::dimensionless, magnitude(1, -2)>;
inline constexpr auto milli = detail::make<dimensions::dimensionless, magnitude(1, -3)>;
inline constexpr auto micro = detail::make<dimensions::dimensionless, magnitude(1, -6)>;
inline constexpr auto nano = detail::make<dimensions::dimensionless, magnitude(1, -9)>;
inline constexpr auto pico = detail::make<dimensions::dimensionless, magnitude(1, -12)>;
inline constexpr auto femto = detail::make<dimensions::dimensionless, magnitude(1, -15)>;
inline constexpr auto atto = detail::make<dimensions::dimensionless, magnitude(1, -18)>;
inline constexpr auto zepto = detail::make<dimensions::dimensionless, magnitude(1, -21)>;
inline constexpr auto yocto = detail::make<dimensions::dimensionless, magnitude(1, -24)>;

// Coherent derived units with special names (table 4), by their dimensions (each one a definition in
// base units: newton = kilogram · metre / second², tested), written directly rather than as products of
// units: a product instantiates templates, and these constants are in every includer's compile time.
namespace detail {

namespace d = dimensions;
inline constexpr dimension capacitance = d::electric_charge / d::voltage;
inline constexpr dimension conductance = d::electric_current / d::voltage;
inline constexpr dimension magnetic_flux = d::voltage * d::time;
inline constexpr dimension magnetic_flux_density = magnetic_flux / d::area;
inline constexpr dimension inductance = magnetic_flux / d::electric_current;
inline constexpr dimension absorbed_dose = d::energy / d::mass;
inline constexpr dimension catalytic_activity = d::amount_of_substance / d::time;
inline constexpr dimension illuminance = d::luminous_intensity / d::area;

} // namespace detail

inline constexpr auto radian = one;
inline constexpr auto steradian = one;
inline constexpr auto hertz = detail::make<dimensions::frequency>;
inline constexpr auto newton = detail::make<dimensions::force>;
inline constexpr auto pascal = detail::make<dimensions::pressure>;
inline constexpr auto joule = detail::make<dimensions::energy>;
inline constexpr auto watt = detail::make<dimensions::power>;
inline constexpr auto coulomb = detail::make<dimensions::electric_charge>;
inline constexpr auto volt = detail::make<dimensions::voltage>;
inline constexpr auto farad = detail::make<detail::capacitance>;
inline constexpr auto ohm = detail::make<dimensions::resistance>;
inline constexpr auto siemens = detail::make<detail::conductance>;
inline constexpr auto weber = detail::make<detail::magnetic_flux>;
inline constexpr auto tesla = detail::make<detail::magnetic_flux_density>;
inline constexpr auto henry = detail::make<detail::inductance>;
inline constexpr auto lumen = candela;                       // cd · sr, sr = 1
inline constexpr auto lux = detail::make<detail::illuminance>;
inline constexpr auto becquerel = hertz;
inline constexpr auto gray = detail::make<detail::absorbed_dose>;
inline constexpr auto sievert = gray;
inline constexpr auto katal = detail::make<detail::catalytic_activity>;

// A few prefixed units, by name.
inline constexpr auto gram = detail::make<dimensions::mass, magnitude(1, -3)>;
inline constexpr auto kilometre = detail::make<dimensions::length, magnitude(1, 3)>;
inline constexpr auto centimetre = detail::make<dimensions::length, magnitude(1, -2)>;
inline constexpr auto millimetre = detail::make<dimensions::length, magnitude(1, -3)>;
inline constexpr auto micrometre = detail::make<dimensions::length, magnitude(1, -6)>;
inline constexpr auto nanometre = detail::make<dimensions::length, magnitude(1, -9)>;
inline constexpr auto millisecond = detail::make<dimensions::time, magnitude(1, -3)>;
inline constexpr auto microsecond = detail::make<dimensions::time, magnitude(1, -6)>;
inline constexpr auto nanosecond = detail::make<dimensions::time, magnitude(1, -9)>;
inline constexpr auto kilojoule = detail::make<dimensions::energy, magnitude(1, 3)>;
inline constexpr auto kilowatt = detail::make<dimensions::power, magnitude(1, 3)>;

// Non-SI units accepted for use with the SI (table 8), exact by definition.
inline constexpr auto minute = detail::make<dimensions::time, magnitude(60)>;
inline constexpr auto hour = detail::make<dimensions::time, magnitude(3600)>;
inline constexpr auto day = detail::make<dimensions::time, magnitude(86400)>;
inline constexpr auto astronomical_unit = detail::make<dimensions::length, magnitude(149'597'870'700)>;
inline constexpr auto degree = detail::make<dimensions::dimensionless, magnitude(ratio(1, 180), 0, 1)>; // π/180 rad
inline constexpr auto arcminute = detail::make<dimensions::dimensionless, magnitude(ratio(1, 10800), 0, 1)>;
inline constexpr auto arcsecond = detail::make<dimensions::dimensionless, magnitude(ratio(1, 648000), 0, 1)>;
inline constexpr auto hectare = detail::make<dimensions::area, magnitude(1, 4)>;
inline constexpr auto litre = detail::make<dimensions::volume, magnitude(1, -3)>;
inline constexpr auto tonne = detail::make<dimensions::mass, magnitude(1, 3)>;
inline constexpr auto electronvolt = detail::make<dimensions::energy, magnitude(1'602'176'634, -28)>;

} // namespace lever::si
