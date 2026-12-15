// Two classes of words (design/decisions.md S77; the protocol: notions/combinatorics/classes.hpp),
// both ranked:
//
//     namespace combin = lever::combinatorics;
//     combin::words(2, 3);          // the words of length 3 on the letters 0, 1: 000 001 010 011 100 101 110 111
//     combin::arrangements(3, 2);   // the words of 2 different letters below 3: (0,1) (0,2) (1,0) (1,2) (2,0) (2,1)
//
// words(n, k): the words of length k on the alphabet {0, …, n − 1} — the maps from a set of k elements
// to a set of n elements, the k-tuples. nᵏ of them (one for k = 0, the empty word; none for n = 0 < k).
// The rank of a word is the number that its letters write in base n.
//
// arrangements(n, k): those whose letters differ — the injections, the ordered choices of k elements
// among n. n (n − 1) … (n − k + 1) of them, falling_factorial(n, k) (none for k > n). For k = n they are
// the permutations of n elements, written as words.
//
// Both list their words in the order of a dictionary, the order of the type (notions/combinatorics/
// word.hpp).
//
// Costs, for words: the cardinal in a ring 2 log₂ k products; every other operation O(k) operations of
// machine or of the ring (the object of a rank given in an ordered ring: k · log₂ n products and
// comparisons); a step of the listing O(1) on average. For arrangements: membership O(k log k); the rank and the object of a rank O(k²); a step of
// the listing O(k) on average, O(k²) at most.
#pragma once

#include <lever/notions/algebra/structures.hpp>
#include <lever/notions/combinatorics/classes.hpp>
#include <lever/notions/combinatorics/counting.hpp>
#include <lever/notions/combinatorics/detail/deal.hpp>
#include <lever/notions/combinatorics/detail/sort.hpp>
#include <lever/notions/combinatorics/word.hpp>
#include <lever/notions/core/detail/buffer.hpp>

#include <cstddef>
#include <cstdint>

namespace lever::combinatorics {

namespace detail {

// Whether k numbers are all different: a copy is sorted, O(k log k).
constexpr bool all_different(std::size_t const* numbers, std::size_t k) {
    buffer<std::size_t> sorted(k);
    for (std::size_t i = 0; i < k; ++i) sorted.data()[i] = numbers[i];
    sort(sorted.data(), k);
    for (std::size_t i = 1; i < k; ++i) {
        if (sorted.data()[i - 1] == sorted.data()[i]) {
            return false;
        }
    }
    return true;
}

} // namespace detail

// The words of length k on the alphabet {0, …, n − 1}.
class words {
public:
    using object = word;

    // The class of the empty word alone.
    constexpr words() noexcept = default;
    constexpr words(std::uint64_t n, std::uint64_t k) noexcept : letters_(n), length_(k) {
        if (n == 0 && k != 0) {
            size_ *= 0;
        }
        for (std::uint64_t i = 0; i < k && n > 1 && size_.fits; ++i) size_ *= n; // at most 64 steps
    }

    // nᵏ, by squaring: 2 log₂ k products at most.
    template <ring R>
    constexpr R cardinal() const {
        return detail::power<R>(letters_, length_);
    }
    constexpr std::uint64_t size() const { return detail::machine(size_); }

    constexpr bool contains(word const& w) const noexcept {
        if (w.size() != length_) {
            return false;
        }
        for (std::size_t const letter : w) {
            if (letter >= letters_) {
                return false;
            }
        }
        return true;
    }

    constexpr detail::listing<words> begin() const { return detail::listing<words>(*this); }
    constexpr detail::last end() const noexcept { return {}; }

    constexpr std::uint64_t rank(word const& w) const {
        (void)size(); // refuses a class of 2^64 words or more
        if (!contains(w)) {
            detail::no_object();
        }
        return detail::written(w.size(), [this](std::size_t) { return letters_; }, [&w](std::size_t i) { return w.begin()[i]; });
    }
    template <ring R>
    constexpr R rank(word const& w) const {
        if (!contains(w)) {
            detail::no_object();
        }
        return detail::written_in<R>(w.size(), [this](std::size_t) { return letters_; }, [&w](std::size_t i) { return w.begin()[i]; });
    }

    // The word of rank i, in 64 bits …
    constexpr word operator[](std::uint64_t i) const {
        if (i >= size()) {
            detail::no_rank();
        }
        word w = detail::word_access::zeros(static_cast<std::size_t>(length_));
        detail::digits(i, w.size(), [this](std::size_t) { return letters_; }, detail::word_access::letters(w));
        return w;
    }
    // … and of rank r in an ordered ring.
    template <detail::big_rank I>
    constexpr word operator[](I const& r) const {
        word w = detail::word_access::zeros(static_cast<std::size_t>(length_));
        if (!detail::digits(r, w.size(), [this](std::size_t) { return letters_; }, detail::word_access::letters(w))) {
            detail::no_rank();
        }
        return w;
    }

    // The word of k choices below n, its letters in the order of the choices (none asked for n = 1).
    template <class Choose>
    constexpr bool from_choices(Choose&& choose, word& w) const {
        if (!first(w)) {
            return false;
        }
        for (std::size_t i = 0; i < w.size() && letters_ > 1; ++i) {
            detail::word_access::letters(w)[i] = static_cast<std::size_t>(choose(letters_));
        }
        return true;
    }

    friend constexpr bool operator==(words const&, words const&) noexcept = default;

private:
    friend class detail::listing<words>;

    // The first word, 0 … 0; false when the class is empty.
    constexpr bool first(word& w) const {
        if (letters_ == 0 && length_ != 0) {
            return false;
        }
        w = detail::word_access::zeros(static_cast<std::size_t>(length_));
        return true;
    }
    // The next word, as a counter in base n; false after the last one.
    constexpr bool next(word& w) const noexcept {
        std::size_t* const a = detail::word_access::letters(w);
        for (std::size_t i = w.size(); i-- > 0;) {
            if (a[i] + 1 < letters_) {
                ++a[i];
                return true;
            }
            a[i] = 0;
        }
        return false;
    }

    std::uint64_t letters_ = 0, length_ = 0;
    detail::natural size_{};
};

// The words of k different letters of {0, …, n − 1}: the arrangements of k elements among n.
class arrangements {
public:
    using object = word;

    // The class of the empty word alone.
    constexpr arrangements() noexcept = default;
    constexpr arrangements(std::uint64_t n, std::uint64_t k) noexcept : letters_(n), length_(k) {
        if (k > n) {
            size_ *= 0;
        }
        for (std::uint64_t i = 0; i < k && k <= n && size_.fits; ++i) size_ *= n - i;
    }

    template <ring R>
    constexpr R cardinal() const {
        return falling_factorial<R>(letters_, length_);
    }
    constexpr std::uint64_t size() const { return detail::machine(size_); }

    constexpr bool contains(word const& w) const {
        if (w.size() != length_) {
            return false;
        }
        for (std::size_t const letter : w) {
            if (letter >= letters_) {
                return false;
            }
        }
        return detail::all_different(w.begin(), w.size());
    }

    constexpr detail::listing<arrangements> begin() const { return detail::listing<arrangements>(*this); }
    constexpr detail::last end() const noexcept { return {}; }

    constexpr std::uint64_t rank(word const& w) const {
        (void)size(); // refuses a class of 2^64 words or more
        if (!contains(w)) {
            detail::no_object();
        }
        lever::detail::buffer<std::size_t> digits(w.size());
        detail::code(w.begin(), w.size(), digits.data());
        return detail::written(w.size(), [this](std::size_t i) { return letters_ - i; }, [&digits](std::size_t i) { return digits.data()[i]; });
    }
    template <ring R>
    constexpr R rank(word const& w) const {
        if (!contains(w)) {
            detail::no_object();
        }
        lever::detail::buffer<std::size_t> digits(w.size());
        detail::code(w.begin(), w.size(), digits.data());
        return detail::written_in<R>(w.size(), [this](std::size_t i) { return letters_ - i; },
                                     [&digits](std::size_t i) { return digits.data()[i]; });
    }

    // The word of rank i, in 64 bits …
    constexpr word operator[](std::uint64_t i) const {
        if (i >= size()) {
            detail::no_rank();
        }
        word w = detail::word_access::zeros(static_cast<std::size_t>(length_));
        detail::digits(i, w.size(), [this](std::size_t j) { return letters_ - j; }, detail::word_access::letters(w));
        detail::decode(detail::word_access::letters(w), w.size());
        return w;
    }
    // … and of rank r in an ordered ring.
    template <detail::big_rank I>
    constexpr word operator[](I const& r) const {
        if (length_ > letters_) {
            detail::no_rank();
        }
        word w = detail::word_access::zeros(static_cast<std::size_t>(length_));
        if (!detail::digits(r, w.size(), [this](std::size_t j) { return letters_ - j; }, detail::word_access::letters(w))) {
            detail::no_rank();
        }
        detail::decode(detail::word_access::letters(w), w.size());
        return w;
    }

    // The first k cards of the pack 0, …, n − 1 shuffled by the choices, of bounds n, n − 1, …
    // (notions/combinatorics/detail/deal.hpp): the beginning of the permutation that the same choices
    // give to lever::combinatorics::permutations(n).
    template <class Choose>
    constexpr bool from_choices(Choose&& choose, word& w) const {
        if (length_ > letters_) {
            return false;
        }
        w = detail::word_access::zeros(static_cast<std::size_t>(length_));
        detail::deal(letters_, w.size(), choose, detail::word_access::letters(w));
        return true;
    }

    friend constexpr bool operator==(arrangements const&, arrangements const&) noexcept = default;

private:
    friend class detail::listing<arrangements>;

    // The first word, (0, 1, …, k − 1); false when the class is empty.
    constexpr bool first(word& w) const {
        if (length_ > letters_) {
            return false;
        }
        w = detail::word_access::zeros(static_cast<std::size_t>(length_));
        for (std::size_t i = 0; i < w.size(); ++i) detail::word_access::letters(w)[i] = i;
        return true;
    }
    // The next word: the last letter that can grow takes the least larger letter that the letters
    // before it have left, and the letters after it the least ones left, increasing. False after the
    // last word.
    constexpr bool next(word& w) const noexcept {
        std::size_t* const a = detail::word_access::letters(w);
        std::size_t const k = w.size();
        auto const taken = [a](std::size_t before, std::size_t letter) {
            for (std::size_t j = 0; j < before; ++j) {
                if (a[j] == letter) {
                    return true;
                }
            }
            return false;
        };
        for (std::size_t i = k; i-- > 0;) {
            std::size_t letter = a[i] + 1;
            while (letter < letters_ && taken(i, letter)) ++letter;
            if (letter < letters_) {
                a[i] = letter;
                std::size_t least = 0;
                for (std::size_t j = i + 1; j < k; ++j) {
                    while (taken(j, least)) ++least;
                    a[j] = least++;
                }
                return true;
            }
        }
        return false;
    }

    std::uint64_t letters_ = 0, length_ = 0;
    detail::natural size_{};
};

} // namespace lever::combinatorics
