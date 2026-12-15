// A uniform random permutation in place: Fisher and Yates' shuffle, from the first element on.
// design/decisions.md S16, S79.
//
// The shuffle settles the element 0, then the element 1, and so on — as cards are dealt: after k
// steps the first k elements are settled, k elements of the sequence drawn without replacement, in
// the order of their draws. The usual form (Durstenfeld's; Knuth, TAOCP vol. 2, §3.4.2, algorithm P;
// the shuffles of Python and of NumPy) settles the last element first: the same law, the same draws
// of uniform_below in the same order, another permutation for the same words of the generator.
#pragma once

#include <lever/notions/random/uniform.hpp>

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace lever::random {

namespace detail {

// A sequence the shuffle reads: a built-in array, or a range whose member begin() and end() are
// random-access iterators to its elements themselves (an iterator minus another gives the size, an
// iterator indexed by an integer an lvalue; proxies such as std::vector<bool>'s are refused, as
// exchanging through them would lose an element).
template <class R>
concept shufflable = std::is_array_v<R> || requires(R& r) {
    r.end() - r.begin();
    requires std::is_lvalue_reference_v<decltype(r.begin()[r.end() - r.begin()])>;
};

template <class R>
constexpr auto first_of(R& r) {
    if constexpr (std::is_array_v<R>) {
        return r + 0;
    } else {
        return r.begin();
    }
}

template <class R>
constexpr std::uint64_t size_of(R& r) {
    if constexpr (std::is_array_v<R>) {
        return std::extent_v<R>;
    } else {
        return static_cast<std::uint64_t>(r.end() - r.begin());
    }
}

// For i from 0 to n − 2, the element i is exchanged (by moves) with the element i + choose(n − i),
// choose(m) uniform on [0, m): one of the n − i elements not settled yet comes to the place i. The n!
// sequences of choices give the n! permutations, each once: the law is uniform when the choices are.
template <class I, class Choose>
constexpr void fisher_yates(I first, std::uint64_t n, Choose&& choose) {
    for (std::uint64_t i = 0; i + 1 < n; ++i) {
        std::uint64_t const j = i + choose(n - i);
        auto&& a = first[static_cast<std::ptrdiff_t>(i)];
        auto&& b = first[static_cast<std::ptrdiff_t>(j)];
        using value = std::remove_cvref_t<decltype(a)>;
        value t = static_cast<value&&>(a);
        a = static_cast<value&&>(b);
        b = static_cast<value&&>(t);
    }
}

} // namespace detail

// Permutes the elements of `sequence` uniformly at random: each of the n! orders with probability
// exactly 1/n!. Fisher and Yates' shuffle, the element i exchanged with the element
// i + uniform_below(n − i, g), for i from 0 to n − 2: n − 1 draws of uniform_below (none for n < 2), of
// bounds n, n − 1, …, 2 in that order. The elements are moved. Wide contract.
template <class R, source G>
    requires detail::shufflable<std::remove_reference_t<R>>
constexpr void shuffle(R&& sequence, G&& g) {
    auto& s = sequence;
    detail::fisher_yates(detail::first_of(s), detail::size_of(s), [&g](std::uint64_t i) { return uniform_below(i, g); });
}

} // namespace lever::random
