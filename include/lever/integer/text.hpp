// Decimal writing and reading of lever::integer. A header of its own, outside <lever/integer.hpp>:
// <string> and <optional> are a cost only the users of text should pay (design/decisions.md, S4).
//
//     lever::to_decimal(lever::integer(-42)) == "-42";
//     lever::from_decimal("-0042") == lever::integer(-42);   // a std::optional<lever::integer>
//
// Writing: a minus sign for a negative number, then the digits, most significant first, no leading
// zero ("0" for zero). Reading (wide contract): an optional sign, `+` or `-`, then a non-empty
// string of decimal digits, leading zeros allowed, nothing else (no space, prefix or separator);
// otherwise no value. "-0" is zero. Costs, for n words: O(n²).
#pragma once

#include <lever/bigint/text.hpp>
#include <lever/integer/integer.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace lever {

constexpr std::string to_decimal(integer const& n) {
    std::string text = bigint::to_decimal(n.magnitude());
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
    auto magnitude = bigint::from_decimal(text);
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
