// Decimal and hexadecimal writing of lever::big_integers::natural: a notion of <lever/big_integers>, as each type
// is written and read from its own library (design/decisions.md S5, S62; <string> is paid by the
// includers of the public header, not by the libraries that include the other notions).
//
// Writing: digits only, most significant first, no leading zero ("0" for zero); hexadecimal in
// lower case. Reading (wide contract): a non-empty string of digits, leading zeros allowed,
// hexadecimal in either case, nothing else (no sign, prefix or separator); otherwise no value.
// Costs, for n words: decimal O(n²) (by 10^19 per step), hexadecimal O(n).
#pragma once

#include <lever/notions/big_integers/natural.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace lever::big_integers {

constexpr std::string to_decimal(natural const& n) {
    if (n.is_zero()) {
        return "0";
    }
    using word = natural::word;
    word const chunk = 10'000'000'000'000'000'000u; // 10^19, the largest power of ten in a word
    word_array digits = n.words();
    std::string reversed;
    while (!digits.empty()) {
        word r = detail::divide_in_place(digits, chunk);
        while (!digits.empty() && digits.back() == 0) {
            digits.pop_back();
        }
        for (int k = 0; k < 19 && (r != 0 || !digits.empty()); ++k) {
            reversed.push_back(static_cast<char>('0' + r % 10));
            r /= 10;
        }
    }
    return {reversed.rbegin(), reversed.rend()};
}

constexpr std::string to_hex(natural const& n) {
    if (n.is_zero()) {
        return "0";
    }
    char const symbols[] = "0123456789abcdef";
    auto const& words = n.words();
    std::string text;
    text.reserve(16 * words.size());
    for (std::size_t i = words.size(); i-- > 0;) {
        for (int shift = 60; shift >= 0; shift -= 4) {
            char const symbol = symbols[(words[i] >> shift) & 0xf];
            if (!text.empty() || symbol != '0') {
                text.push_back(symbol);
            }
        }
    }
    return text;
}

constexpr std::optional<natural> from_decimal(std::string_view text) {
    if (text.empty()) {
        return std::nullopt;
    }
    using word = natural::word;
    word_array digits;
    // Groups of up to 19 digits: n ← n · 10^k + group.
    for (std::size_t start = 0; start < text.size();) {
        std::size_t const length = text.size() - start < 19 ? text.size() - start : 19;
        word group = 0, scale = 1;
        for (std::size_t i = start; i < start + length; ++i) {
            char const c = text[i];
            if (c < '0' || c > '9') {
                return std::nullopt;
            }
            group = 10 * group + static_cast<word>(c - '0');
            scale *= 10;
        }
        detail::multiply_add_in_place(digits, scale, group);
        start += length;
    }
    return natural::from_words(std::move(digits));
}

constexpr std::optional<natural> from_hex(std::string_view text) {
    if (text.empty()) {
        return std::nullopt;
    }
    using word = natural::word;
    word_array digits((text.size() + 15) / 16, 0);
    for (std::size_t i = 0; i < text.size(); ++i) {
        char const c = text[text.size() - 1 - i]; // weight 16^i
        word value = 0;
        if (c >= '0' && c <= '9') {
            value = static_cast<word>(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            value = static_cast<word>(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'F') {
            value = static_cast<word>(c - 'A' + 10);
        } else {
            return std::nullopt;
        }
        digits[i / 16] |= value << (4 * (i % 16));
    }
    return natural::from_words(std::move(digits));
}

} // namespace lever::big_integers
