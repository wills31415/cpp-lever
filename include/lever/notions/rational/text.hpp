// Decimal writing and reading of lever::rational: a notion of <lever/rational>, as each type is
// written and read from its own library (design/decisions.md S7, S62).
//
//     lever::to_decimal(lever::rational(-6, 4)) == "-3/2";
//     lever::to_decimal(lever::rational(4, 2)) == "2";
//     lever::from_decimal<lever::rational>("-6/4") == lever::rational(-3, 2);   // a std::optional
//
// Writing: the numerator in decimal (lever::to_decimal of an integer), then, unless the
// denominator is 1, a slash and the denominator: the normalized form, "p/q" or "p". Reading (wide
// contract): an integer as lever::from_decimal reads it (an optional sign, then digits), optionally
// followed by a slash and a non-zero denominator of digits only (no sign, no space); otherwise no
// value. The text need not be normalized: "2/4" is 1/2. `from_decimal("12")`, without a template
// argument, still reads an integer. Costs, for n words: O(n²).
#pragma once

#include <lever/notions/big_integers/text.hpp>
#include <lever/notions/integer/text.hpp>
#include <lever/notions/rational/rational.hpp>

#include <concepts>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace lever {

constexpr std::string to_decimal(rational const& x) {
    std::string text = to_decimal(x.numerator());
    if (x.denominator() != 1) {
        text += '/';
        text += to_decimal(x.denominator());
    }
    return text;
}

template <std::same_as<rational> T>
constexpr std::optional<rational> from_decimal(std::string_view text) {
    std::size_t const slash = text.find('/');
    auto p = from_decimal(text.substr(0, slash));
    if (!p) {
        return std::nullopt;
    }
    if (slash == std::string_view::npos) {
        return rational(std::move(*p));
    }
    auto q = big_integers::from_decimal(text.substr(slash + 1));
    if (!q || q->is_zero()) {
        return std::nullopt;
    }
    return rational(std::move(*p), integer(std::move(*q)));
}

} // namespace lever
