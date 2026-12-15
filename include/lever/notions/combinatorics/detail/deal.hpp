// Dealing cards: the first k cards of the pack 0, 1, …, n − 1 once shuffled, the shuffle being given
// by choices (design/decisions.md S79). For i = 0, 1, …, k − 1, the card at the place i is exchanged
// with the card at the place i + choose(n − i), choose(m) a number below m: one of the n − i cards not
// dealt yet comes to the place i. No choice is asked when one card is left (m = 1). The n (n − 1) …
// (n − k + 1) sequences of choices give the arrangements of k cards among n, each once.
//
// It is Fisher and Yates' shuffle from the first element on, stopped after k steps — the one of
// lever::random::shuffle (notions/random/shuffle.hpp), on the pack of the indices.
//
// The pack is not laid out when it is much larger than the deal: only the places that an exchange
// has touched are kept, in a table. The cards dealt are the same either way.
#pragma once

#include <lever/notions/core/detail/buffer.hpp>

#include <cstddef>
#include <cstdint>

namespace lever::combinatorics::detail {

// The cards of the places that the exchanges have touched (the others hold their own index): a table
// of open addressing, with room for twice the places it will hold.
class touched_places {
public:
    constexpr explicit touched_places(std::size_t most) {
        std::size_t room = 16;
        while (room < 2 * most + 2) {
            room *= 2;
            ++bits_;
        }
        places_ = lever::detail::buffer<std::uint64_t>(room);
        cards_ = lever::detail::buffer<std::size_t>(room);
    }
    // The card at the place p.
    constexpr std::size_t at(std::uint64_t p) const noexcept {
        std::size_t const slot = find(p);
        return places_.data()[slot] == p + 1 ? cards_.data()[slot] : static_cast<std::size_t>(p);
    }
    constexpr void put(std::uint64_t p, std::size_t card) noexcept {
        std::size_t const slot = find(p);
        places_.data()[slot] = p + 1;
        cards_.data()[slot] = card;
    }

private:
    // The slot of the place p, or the free slot where it would go (a place is kept as p + 1; 0: free).
    constexpr std::size_t find(std::uint64_t p) const noexcept {
        std::size_t const mask = places_.size() - 1;
        std::size_t slot = static_cast<std::size_t>((p * 0x9E3779B97F4A7C15u) >> (64 - bits_)) & mask;
        while (places_.data()[slot] != 0 && places_.data()[slot] != p + 1) slot = (slot + 1) & mask;
        return slot;
    }

    lever::detail::buffer<std::uint64_t> places_;
    lever::detail::buffer<std::size_t> cards_;
    unsigned bits_ = 4;
};

// The first k cards (k ≤ n) of the pack 0, …, n − 1 shuffled by the choices, into out[0], …, out[k − 1].
// `refuse(i, card)`, asked as each card is dealt, stops the deal when it answers true (the
// derangements refuse a card at its own place): deal then returns false. `laid_out` tells whether the
// whole pack is laid out (by default, unless it is more than four times the deal and 64 cards).
template <class Choose, class Refuse>
constexpr bool deal(std::uint64_t n, std::size_t k, Choose&& choose, std::size_t* out, Refuse&& refuse, bool laid_out) {
    if (laid_out) {
        lever::detail::buffer<std::size_t> pack(static_cast<std::size_t>(n));
        for (std::size_t i = 0; i < pack.size(); ++i) pack.data()[i] = i;
        for (std::size_t i = 0; i < k; ++i) {
            std::uint64_t const left = n - i;
            std::size_t const j = left > 1 ? i + static_cast<std::size_t>(choose(left)) : i;
            out[i] = pack.data()[j];
            pack.data()[j] = pack.data()[i];
            if (refuse(i, out[i])) {
                return false;
            }
        }
        return true;
    }
    touched_places touched(k);
    for (std::size_t i = 0; i < k; ++i) {
        std::uint64_t const left = n - i;
        std::uint64_t const j = left > 1 ? i + choose(left) : i;
        out[i] = touched.at(j);
        if (j != i) {
            touched.put(j, touched.at(i));
        }
        if (refuse(i, out[i])) {
            return false;
        }
    }
    return true;
}

template <class Choose>
constexpr void deal(std::uint64_t n, std::size_t k, Choose&& choose, std::size_t* out) {
    (void)deal(n, k, choose, out, [](std::size_t, std::size_t) { return false; }, n / 4 <= k || n <= 64);
}

} // namespace lever::combinatorics::detail
