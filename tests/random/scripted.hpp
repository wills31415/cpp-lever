// A generator that returns given words, and counts them: a draw is a function of the words it
// reads, so the tests feed it chosen words and compare its result and its consumption.
#pragma once

#include <cstddef>
#include <cstdint>

namespace lever::test {

struct scripted {
    using result_type = std::uint64_t;

    static constexpr result_type min() { return 0; }
    static constexpr result_type max() { return ~result_type{0}; }

    std::uint64_t const* words = nullptr;
    std::size_t size = 0;
    std::size_t read = 0;     // the number of words returned
    bool overrun = false;     // a word beyond the script was asked for

    constexpr result_type operator()() {
        if (read >= size) {
            overrun = true;
            ++read;
            return 0;
        }
        return words[read++];
    }
};

template <std::size_t n>
constexpr scripted script(std::uint64_t const (&words)[n]) {
    return scripted{words, n, 0, false};
}

} // namespace lever::test
