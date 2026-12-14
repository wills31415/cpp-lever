// Properties of the operations (charter §2.2, rank 3), a complement to the reference vectors:
// (a + b) − b = a, (a · b) / b = a remainder 0, a = q · b + r with r < b, shifts as products by
// powers of two, on deterministic samples (counter-based: the n-th sample depends on n only).
#include <lever/big_integers>

#include "../support/check.hpp"

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace {

using lever::big_integers::natural;
using word = natural::word;

constexpr word mix(word x) { // SplitMix64 finalizer
    x += 0x9e37'79b9'7f4a'7c15;
    x = (x ^ (x >> 30)) * 0xbf58'476d'1ce4'e5b9;
    x = (x ^ (x >> 27)) * 0x94d0'49bb'1331'11eb;
    return x ^ (x >> 31);
}

// Sample number `index` of stream `stream`: up to 40 words, with runs of all-ones and zero words.
natural sample(word stream, word index) {
    word state = mix((stream << 32) ^ index);
    auto const next = [&state] { return state = mix(state); };
    std::size_t const size = next() % 41;
    lever::big_integers::word_array words(size);
    for (auto& w : words) {
        switch (next() % 4) {
        case 0: w = 0; break;
        case 1: w = ~word{0}; break;
        default: w = next(); break;
        }
    }
    return natural::from_words(std::move(words));
}

natural power_of_two(std::size_t n) { return natural(1) << n; }

} // namespace

int main() {
    for (word i = 0; i < 300; ++i) {
        natural const a = sample(1, i), b = sample(2, i);
        LEVER_TEST_CHECK((a + b) - b == a);
        LEVER_TEST_CHECK(a + b == b + a);
        LEVER_TEST_CHECK(a * b == b * a);
        if (!b.is_zero()) {
            auto const [quotient, remainder] = divide(a * b, b);
            LEVER_TEST_CHECK(quotient == a && remainder.is_zero());
            auto const division = divide(a, b);
            LEVER_TEST_CHECK(division.quotient * b + division.remainder == a);
            LEVER_TEST_CHECK(division.remainder < b);
        }
        std::size_t const n = static_cast<std::size_t>(mix(i) % 300);
        LEVER_TEST_CHECK((a << n) == a * power_of_two(n));
        LEVER_TEST_CHECK((a >> n) == a / power_of_two(n));
        natural const c = sample(3, i);
        LEVER_TEST_CHECK(a * (b + c) == a * b + a * c);
    }
    return LEVER_TEST_RESULT();
}
