// Decimal writing and reading of lever::integer: a notion of <lever/integer>, as each type is written
// and read from its own library (design/decisions.md S62).
//
//     lever::to_decimal(lever::integer(-42)) == "-42";
//     lever::from_decimal("-0042") == lever::integer(-42);   // a std::optional<lever::integer>
//
// Writing: a minus sign for a negative number, then the digits, most significant first, no leading
// zero ("0" for zero). Reading (wide contract): an optional sign, `+` or `-`, then a non-empty
// string of decimal digits, leading zeros allowed, nothing else (no space, prefix or separator);
// otherwise no value. "-0" is zero. Costs, for n words: O(n²).
#pragma once

#include <lever/notions/big_integers/text.hpp>
#include <lever/notions/integer/integer.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace lever {

constexpr std::string to_decimal(integer const& n) {
    std::string text = big_integers::to_decimal(n.magnitude());
    if (sign(n) < 0) {
        text.insert(text.begin(), '-');
    }
    return text;
}

constexpr std::optional<integer> from_decimal(std::string_view text) {
    bool negative = false;
    if (!text.empty() && (text.front() == '+' || text.front() == '-')) {
        negative = text.front() == '-';
        text.remove_prefix(1);
    }
    auto magnitude = big_integers::from_decimal(text);
    if (!magnitude) {
        return std::nullopt;
    }
    integer n(std::move(*magnitude));
    if (negative) {
        n = -std::move(n);
    }
    return n;
}

} // namespace lever
