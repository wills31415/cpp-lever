// Every draw as a function of the words it reads, against tools/references/random_draws.py
// (charter §2.2): the result, bit for bit, and the number of words read (its consumption, charter
// §4.9), at run time and, for a sample, in constant evaluation.
#include <lever/notions/big_integers/text.hpp>
#include <lever/random>
#include <lever/integer>

#include "../support/check.hpp"
#include "scripted.hpp"
#include "vectors.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace {

namespace vectors = lever::test::random_vectors;
namespace rnd = lever::random;
using lever::test::scripted;

constexpr bool below_holds(vectors::below_case const& c) {
    scripted g{c.words, 4, 0, false};
    return rnd::uniform_below(c.n, g) == c.result && g.read == static_cast<std::size_t>(c.consumed) && !g.overrun;
}

template <class T>
constexpr bool real_holds(vectors::real_case const& c) {
    std::uint64_t words[20] = {};
    auto const z = static_cast<std::size_t>(c.zero_words);
    words[z] = c.w1;
    words[z + 1] = c.w2;
    scripted g{words, z + 2, 0, false};
    using bits = std::conditional_t<sizeof(T) == 8, std::uint64_t, std::uint32_t>;
    T const x = rnd::uniform_real<T>(g);
    return std::bit_cast<bits>(x) == c.bits && g.read == static_cast<std::size_t>(c.consumed) && !g.overrun;
}

constexpr bool bernoulli_holds(vectors::bernoulli_case const& c) {
    scripted g{c.words, 4, 0, false};
    bool const r = rnd::bernoulli_trial(std::bit_cast<double>(c.p), g);
    return r == c.result && g.read == static_cast<std::size_t>(c.consumed) && !g.overrun;
}

template <std::size_t step, std::size_t n, class Case, class Holds>
constexpr bool sample_holds(Case const (&cases)[n], Holds holds) {
    for (std::size_t i = 0; i < n; i += step) {
        if (!holds(cases[i])) {
            return false;
        }
    }
    return true;
}

// A sample in constant evaluation (each case is cheap: a few words).
static_assert(sample_holds<7>(vectors::below_cases, below_holds));
static_assert(sample_holds<11>(vectors::real_double_cases, real_holds<double>));
static_assert(sample_holds<5>(vectors::real_float_cases, real_holds<float>));
static_assert(sample_holds<9>(vectors::bernoulli_cases, bernoulli_holds));

} // namespace

int main() {
    std::size_t rejected = 0;
    for (auto const& c : vectors::below_cases) {
        LEVER_TEST_CHECK(below_holds(c));
        rejected += c.consumed > 1 ? 1 : 0;
    }
    LEVER_TEST_CHECK(rejected > 20); // the rejection loop is reached

    std::size_t second_word = 0, zero = 0, subnormal = 0;
    for (auto const& c : vectors::real_double_cases) {
        LEVER_TEST_CHECK(real_holds<double>(c));
        second_word += c.consumed == c.zero_words + 2 ? 1 : 0;
        zero += c.bits == 0 ? 1 : 0;
        subnormal += c.bits != 0 && c.bits < 0x0010'0000'0000'0000ull ? 1 : 0;
    }
    LEVER_TEST_CHECK(second_word > 10 && zero > 5 && subnormal > 5);
    for (auto const& c : vectors::real_float_cases) {
        LEVER_TEST_CHECK(real_holds<float>(c));
    }

    std::size_t long_comparisons = 0;
    for (auto const& c : vectors::bernoulli_cases) {
        LEVER_TEST_CHECK(bernoulli_holds(c));
        long_comparisons += c.consumed > 1 ? 1 : 0;
    }
    LEVER_TEST_CHECK(long_comparisons > 10);

    for (auto const& c : vectors::big_cases) {
        auto const n = lever::big_integers::from_hex(c.n);
        auto const expected = lever::big_integers::from_hex(c.result);
        LEVER_TEST_CHECK(n.has_value() && expected.has_value());
        if (!n || !expected) {
            continue;
        }
        scripted g{c.words, static_cast<std::size_t>(c.size), 0, false};
        lever::integer const r = rnd::uniform_below(lever::integer(*n), g);
        LEVER_TEST_CHECK(r == lever::integer(*expected) && g.read == static_cast<std::size_t>(c.consumed) && !g.overrun);
    }
    return LEVER_TEST_RESULT();
}
