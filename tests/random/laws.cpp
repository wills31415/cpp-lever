// The laws of the draws, checked exactly by enumeration (charter §2.2, rank 3): when the words are
// uniform, each outcome must have the same number of preimages among the words that are accepted.
// Lemire's method is generic in the word width, so it is enumerated on 8- and 16-bit words, every
// word for every bound; the rejection over lever::integer, Fisher and Yates' shuffle and the
// integer offsets are enumerated through their own words or choices.
#include <lever/random>
#include <lever/integer>

#include "../support/check.hpp"
#include "scripted.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <random>
#include <vector>

namespace {

namespace rnd = lever::random;
using lever::test::scripted;

// Lemire's method on w-bit words, every word x for every bound n of the list: an accepted x gives
// its high word; each of the n outcomes must have exactly ⌊2^w / n⌋ accepted preimages.
template <class W>
bool lemire_is_uniform(std::uint64_t n) {
    constexpr std::uint64_t words = std::uint64_t{1} << std::numeric_limits<W>::digits;
    std::vector<std::uint64_t> preimages(n, 0);
    for (std::uint64_t x = 0; x < words; ++x) {
        // One call reads x; a rejected x asks for a second word, which reports the rejection (and
        // is 1, accepted: its low word n is at least 2^w mod n).
        bool second = false;
        auto next = [&, first = true]() mutable {
            if (first) {
                first = false;
                return static_cast<W>(x);
            }
            second = true;
            return W{1};
        };
        W const k = rnd::detail::lemire<W>(static_cast<W>(n), next);
        if (!second) {
            ++preimages[k];
        } else {
            // Rejected: its product's low word is below 2^w mod n.
            auto const low = static_cast<W>(x * n);
            if (low >= words % n) {
                return false;
            }
        }
    }
    for (std::uint64_t const count : preimages) {
        if (count != words / n) {
            return false;
        }
    }
    return true;
}

// A generator of 6 values (not a power of two): random_bits rejects 4 and 5 and keeps 2 bits of
// the others.
struct six_values {
    using result_type = std::uint8_t;
    static constexpr result_type min() { return 0; }
    static constexpr result_type max() { return 5; }
    std::uint8_t next = 0;
    std::size_t calls = 0;
    constexpr result_type operator()() {
        ++calls;
        return static_cast<result_type>(next++ % 6);
    }
};

} // namespace

int main() {
    // Lemire's method: every bound on 8-bit words, a spread of bounds on 16-bit words.
    for (std::uint64_t n = 1; n < 256; ++n) {
        LEVER_TEST_CHECK(lemire_is_uniform<std::uint8_t>(n));
    }
    for (std::uint64_t n = 1; n < 65536; n += n < 400 ? 1 : 997) {
        LEVER_TEST_CHECK(lemire_is_uniform<std::uint16_t>(n));
    }

    // random_bits: a 32-bit generator gives two words, the first most significant; a generator of
    // 6 values: 0, 1, 2, 3 kept as 2 bits each, 4 and 5 rejected, 32 values kept in 46 calls.
    {
        std::mt19937 a(5), b(5);
        std::uint64_t const high = b(), low = b();
        LEVER_TEST_CHECK(rnd::random_bits(a) == ((high << 32) | low));
        six_values g;
        std::uint64_t const bits = rnd::random_bits(g);
        std::uint64_t expected = 0;
        for (int i = 0; i < 32; ++i) {
            expected = (expected << 2) | static_cast<std::uint64_t>(i % 4);
        }
        LEVER_TEST_CHECK(bits == expected && g.calls == 8 * 6 - 2);
    }

    // uniform_int: [−128, 127] is uniform_below(256), the top byte of the word, offset by −128:
    // each value exactly once among the 256 top bytes; the full 64-bit range is the word itself.
    {
        std::vector<int> seen(256, 0);
        for (std::uint64_t top = 0; top < 256; ++top) {
            std::uint64_t const words[] = {(top << 56) | 0x1234};
            scripted g = lever::test::script(words);
            auto const v = rnd::uniform_int<std::int8_t>(-128, 127, g);
            ++seen[static_cast<std::size_t>(v + 128)];
            LEVER_TEST_CHECK(g.read == 1 && v == static_cast<int>(top) - 128);
        }
        for (int const count : seen) {
            LEVER_TEST_CHECK(count == 1);
        }
        std::uint64_t const words[] = {0x8000'0000'0000'0005ull};
        scripted g = lever::test::script(words);
        LEVER_TEST_CHECK(rnd::uniform_int(INT64_MIN, INT64_MAX, g) == 5 && g.read == 1);
        scripted h = lever::test::script(words);
        LEVER_TEST_CHECK(rnd::uniform_int(42u, 42u, h) == 42u && h.read == 1);
    }

    // uniform_dyadic: the leading 53 (24) bits of one word, exactly scaled.
    {
        std::uint64_t const words[] = {0xFFFF'FFFF'FFFF'FFFFull};
        scripted g = lever::test::script(words);
        LEVER_TEST_CHECK(rnd::uniform_dyadic<double>(g) == 1.0 - 0x1p-53 && g.read == 1);
        scripted h = lever::test::script(words);
        LEVER_TEST_CHECK(rnd::uniform_dyadic<float>(h) == 1.0f - 0x1p-24f && h.read == 1);
        std::uint64_t const one_bit[] = {0x0000'0000'0000'0800ull};
        scripted k = lever::test::script(one_bit);
        LEVER_TEST_CHECK(rnd::uniform_dyadic<double>(k) == 0x1p-53);
    }

    // uniform_below over lever::integer: for n < 2^12, every candidate v of k bits, under random
    // high bits that must be masked: accepted iff v < n, and then the result is v.
    {
        lever::generators::splitmix64 garbage(7);
        for (std::uint64_t n = 1; n < 4096; n += n < 300 ? 1 : 61) {
            lever::integer const bound(n);
            auto const k = bound.bit_length();
            for (std::uint64_t v = 0; v < (std::uint64_t{1} << k); ++v) {
                std::uint64_t const words[] = {(garbage() << k) | v, 0};
                scripted g = lever::test::script(words);
                lever::integer const r = rnd::uniform_below(bound, g);
                bool const accepted = g.read == 1;
                LEVER_TEST_CHECK(accepted == (v < n));
                if (accepted) {
                    LEVER_TEST_CHECK(r == lever::integer(v));
                }
            }
        }
    }

    // Fisher and Yates, from the first element on: the n! sequences of choices (of bounds n, n − 1, …, 2,
    // in this order) give the n! permutations, each exactly once.
    for (std::uint64_t n = 1; n <= 6; ++n) {
        std::uint64_t factorial = 1;
        for (std::uint64_t i = 2; i <= n; ++i) {
            factorial *= i;
        }
        std::vector<int> seen(factorial, 0);
        for (std::uint64_t code = 0; code < factorial; ++code) {
            int items[6] = {0, 1, 2, 3, 4, 5};
            std::uint64_t rest = code;
            rnd::detail::fisher_yates(items + 0, n, [&rest](std::uint64_t i) {
                std::uint64_t const j = rest % i;
                rest /= i;
                return j;
            });
            // The rank of the permutation in the factorial number system (Lehmer code).
            std::uint64_t rank = 0;
            for (std::uint64_t i = 0; i < n; ++i) {
                std::uint64_t smaller = 0;
                for (std::uint64_t j = i + 1; j < n; ++j) {
                    smaller += items[j] < items[i] ? 1 : 0;
                }
                rank = rank * (n - i) + smaller;
            }
            ++seen[rank];
        }
        for (int const count : seen) {
            LEVER_TEST_CHECK(count == 1);
        }
    }
    return LEVER_TEST_RESULT();
}
