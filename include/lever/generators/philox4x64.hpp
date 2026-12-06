// Philox4x64-10 (Salmon, Moraes, Dror and Shaw, "Parallel random numbers: as easy as 1, 2, 3",
// SC 2011; the Random123 library): a keyed bijection of 256-bit counters, ten rounds of 64 × 64 →
// 128-bit products. Block(key, counter) is four words; the generator returns the words of
// consecutive counters. Counter-based: the n-th word is computed directly, so seek and discard
// cost O(1), and the words of distinct (key, counter) pairs owe nothing to one another.
//
// The generator of draws indexed by the identity of the variables (charter R2):
//
//   lever::generators::philox4x64 g(seed);                 // key (seed, stream = 0)
//   x[i] = lever::random::uniform_below(6, g.substream(i)); // depends on (seed, i) only
//
// whatever the order of the i, the number of threads or nodes, and the number of words each draw
// consumes. Layout of the 256-bit counter: word 0 numbers the blocks within a substream, words 1
// to 3 are the coordinates (i, j, k) of the substream. A substream holds 2^66 words; its block
// number wraps modulo 2^64 instead of carrying into the coordinates, so substreams never overlap
// (Random123 and NumPy carry: their words differ from these after 2^64 blocks only).
#pragma once

#include <lever/bigint/word.hpp>

#include <cstddef>
#include <cstdint>

namespace lever::generators {

// The key of a Philox4x64 block: (seed, stream).
struct philox_key {
    std::uint64_t words[2] = {0, 0};

    friend constexpr bool operator==(philox_key const&, philox_key const&) = default;
};

// A 256-bit counter, least significant word first; also a block of four output words.
struct philox_counter {
    std::uint64_t words[4] = {0, 0, 0, 0};

    friend constexpr bool operator==(philox_counter const&, philox_counter const&) = default;
};

class philox4x64 {
public:
    using result_type = std::uint64_t;

    static constexpr result_type min() noexcept { return 0; }
    static constexpr result_type max() noexcept { return ~result_type{0}; }

    // Key (seed, stream), substream (0, 0, 0), position 0.
    constexpr philox4x64() noexcept = default;
    constexpr explicit philox4x64(std::uint64_t seed, std::uint64_t stream = 0) noexcept : key_{{seed, stream}} {}

    // A given key and counter: the next word is the first of block(key, counter).
    constexpr philox4x64(philox_key const& key, philox_counter const& counter) noexcept
        : key_(key), counter_(counter) {}

    // The block of a key and a counter, without state: ten rounds of Philox4x64.
    static constexpr philox_counter block(philox_key key, philox_counter counter) noexcept {
        for (int round = 0; round < 10; ++round) {
            if (round != 0) {
                key.words[0] += 0x9E3779B97F4A7C15ull; // Weyl constants of the key schedule
                key.words[1] += 0xBB67AE8584CAA73Bull;
            }
            auto const p0 = bigint::detail::multiply(0xD2E7470EE14C6C93ull, counter.words[0]);
            auto const p1 = bigint::detail::multiply(0xCA5A826395121157ull, counter.words[2]);
            counter = {{p1.high ^ counter.words[1] ^ key.words[0], p1.low, p0.high ^ counter.words[3] ^ key.words[1],
                        p0.low}};
        }
        return counter;
    }

    constexpr result_type operator()() noexcept {
        if (index_ == 4) {
            buffer_ = block(key_, counter_);
            ++counter_.words[0]; // within the substream: wraps, never carries
            index_ = 0;
        }
        return buffer_.words[index_++];
    }

    // The generator of the substream with coordinates (i, j, k), at its first word: same key,
    // counter (0, i, j, k). It does not depend on this generator's position or substream.
    constexpr philox4x64 substream(std::uint64_t i, std::uint64_t j = 0, std::uint64_t k = 0) const noexcept {
        return philox4x64(key_, philox_counter{{0, i, j, k}});
    }

    // The number of words drawn from the substream, modulo 2^64.
    constexpr std::uint64_t position() const noexcept { return 4 * counter_.words[0] + index_ - 4; }

    // Moves to the given word of the substream, in O(1).
    constexpr void seek(std::uint64_t word) noexcept {
        counter_.words[0] = word / 4;
        index_ = 4;
        if (word % 4 != 0) {
            (*this)();
            index_ = static_cast<std::size_t>(word % 4);
        }
    }

    // Skips n words, in O(1).
    constexpr void discard(std::uint64_t n) noexcept { seek(position() + n); }

    constexpr philox_key const& key() const noexcept { return key_; }

    // The counter of the next block to compute.
    constexpr philox_counter const& counter() const noexcept { return counter_; }

    // Same key, same substream, same position.
    friend constexpr bool operator==(philox4x64 const& a, philox4x64 const& b) noexcept {
        return a.key_ == b.key_ && a.counter_.words[1] == b.counter_.words[1] &&
               a.counter_.words[2] == b.counter_.words[2] && a.counter_.words[3] == b.counter_.words[3] &&
               a.position() == b.position();
    }

private:
    philox_key key_{};
    philox_counter counter_{};
    philox_counter buffer_{};
    std::size_t index_ = 4; // the next word of buffer_; 4: none left
};

} // namespace lever::generators
