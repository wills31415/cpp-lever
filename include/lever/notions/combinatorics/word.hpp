// lever::combinatorics::word: a word, a finite sequence (w₀, …, w_{k − 1}) of natural numbers, its
// letters (design/decisions.md S77). Regular; constexpr.
//
//     namespace combin = lever::combinatorics;
//     combin::word const podium{7, 2, 9};                 // three letters: 7, then 2, then 9
//     podium.size() == 3 && podium[0] == 7;
//     combin::word{2, 7, 9} < podium;                     // the order of a dictionary
//     for (runner const& r : select(podium, runners)) …   // runners[7], runners[2], runners[9]
//
// A word is the object of several families: a map from {0, …, k − 1} to an alphabet (the words of
// length k), an arrangement (its letters differ), later a composition of an integer, a Dyck path.
// The type holds no constraint and knows no alphabet: any sequence is a word, and the class says
// which words are its own (lever::combinatorics::words, arrangements; notions/combinatorics/words.hpp).
//
// The words are ordered as in a dictionary (the lexicographic order): by the first letter that
// differs, a word that begins another one coming first. It is the order in which the classes list
// them.
//
// select(w, v) applies a word to a sequence of the user: the elements v[w₀], v[w₁], …, in the order
// of the word — a view, which copies nothing, to go through or to index. v is anything that gives
// size() and v[i]; a letter that is no index of v is outside the domain (lever::outside_domain),
// checked once, when the view is made. The view of a temporary word keeps the word; a temporary
// sequence is refused at compile time (the view would outlive it).
//
// Costs, for the length k: construction, ==, <=>, select O(k); w[i], an element of a view O(1). Every
// contract is wide except w[i] and the i-th element of a view (i < k).
#pragma once

#include <lever/notions/core/contract.hpp>
#include <lever/notions/core/detail/buffer.hpp>
#include <lever/notions/core/outside_domain.hpp>

#include <compare>
#include <concepts>
#include <cstddef>
#include <initializer_list>
#include <utility>

namespace lever::combinatorics {

namespace detail {
struct word_access; // the classes of words step from one to the next in place
}

class word {
public:
    // The empty word.
    constexpr word() noexcept = default;

    // The word of these letters, in this order.
    constexpr word(std::initializer_list<std::size_t> letters) : letters_(letters.size()) {
        std::size_t i = 0;
        for (std::size_t const letter : letters) letters_.data()[i++] = letter;
    }

    // The same from a contiguous sequence: anything that gives data() and size() (an array, a vector,
    // a span), explicitly.
    template <class C>
        requires requires(C const& c) {
            { c.data() } -> std::convertible_to<std::size_t const*>;
            { c.size() } -> std::convertible_to<std::size_t>;
        }
    constexpr explicit word(C const& letters) : letters_(static_cast<std::size_t>(letters.size())) {
        std::size_t const* const from = letters.data();
        for (std::size_t i = 0; i < size(); ++i) letters_.data()[i] = from[i];
    }

    // The length k of the word.
    constexpr std::size_t size() const noexcept { return letters_.size(); }

    // The letter wᵢ; narrow contract: i < k.
    constexpr std::size_t operator[](std::size_t i) const {
        LEVER_PRE(i < size());
        return letters_.data()[i];
    }

    // The letters w₀, …, w_{k − 1}, in this order: a contiguous sequence (data() and size()), from which
    // lever::permutation(w) makes the permutation whose images are the letters.
    constexpr std::size_t const* begin() const noexcept { return letters_.data(); }
    constexpr std::size_t const* end() const noexcept { return letters_.data() + size(); }
    constexpr std::size_t const* data() const noexcept { return letters_.data(); }

    friend constexpr bool operator==(word const& v, word const& w) noexcept {
        if (v.size() != w.size()) {
            return false;
        }
        for (std::size_t i = 0; i < v.size(); ++i) {
            if (v.letters_.data()[i] != w.letters_.data()[i]) {
                return false;
            }
        }
        return true;
    }

    // The order of a dictionary; a word that begins another one comes first.
    friend constexpr std::strong_ordering operator<=>(word const& v, word const& w) noexcept {
        std::size_t const shorter = v.size() < w.size() ? v.size() : w.size();
        for (std::size_t i = 0; i < shorter; ++i) {
            if (v.letters_.data()[i] != w.letters_.data()[i]) {
                return v.letters_.data()[i] <=> w.letters_.data()[i];
            }
        }
        return v.size() <=> w.size();
    }

private:
    friend struct detail::word_access;

    lever::detail::buffer<std::size_t> letters_;
};

namespace detail {

struct word_access {
    // The word of k letters 0.
    static constexpr word zeros(std::size_t k) {
        word w;
        w.letters_ = lever::detail::buffer<std::size_t>(k);
        return w;
    }
    static constexpr std::size_t* letters(word& w) noexcept { return w.letters_.data(); }
};

// What a view keeps of the object that designates: the object itself when it was a temporary, its
// address otherwise.
template <class X, bool kept>
struct designator;
template <class X>
struct designator<X, true> {
    X object;
    constexpr X const& get() const noexcept { return object; }
};
template <class X>
struct designator<X, false> {
    X const* address;
    constexpr X const& get() const noexcept { return *address; }
};

// The elements of the sequence v that the object x designates, in the order of x: v[x[0]], v[x[1]], …
template <class X, bool kept, class V>
class selection {
public:
    constexpr selection(designator<X, kept> x, V const& v) : designator_(static_cast<designator<X, kept>&&>(x)), sequence_(&v) {
        std::size_t const length = static_cast<std::size_t>(v.size());
        for (std::size_t const index : designator_.get()) {
            if (index >= length) {
                throw outside_domain("lever::combinatorics::select: what designates is made of indices of the sequence");
            }
        }
    }

    constexpr std::size_t size() const noexcept { return designator_.get().size(); }

    // The i-th element designated; narrow contract: i < size().
    constexpr decltype(auto) operator[](std::size_t i) const {
        LEVER_PRE(i < size());
        return (*sequence_)[designator_.get().begin()[i]];
    }

    class iterator {
    public:
        using difference_type = std::ptrdiff_t;
        using value_type = std::remove_cvref_t<decltype(std::declval<V const&>()[std::size_t()])>;

        constexpr iterator() noexcept = default;
        constexpr iterator(selection const& view, std::size_t position) noexcept : view_(&view), position_(position) {}
        constexpr decltype(auto) operator*() const { return (*view_->sequence_)[view_->designator_.get().begin()[position_]]; }
        constexpr iterator& operator++() noexcept {
            ++position_;
            return *this;
        }
        constexpr iterator operator++(int) noexcept {
            iterator const before = *this;
            ++position_;
            return before;
        }
        friend constexpr bool operator==(iterator const& a, iterator const& b) noexcept { return a.position_ == b.position_; }

    private:
        selection const* view_ = nullptr;
        std::size_t position_ = 0;
    };

    constexpr iterator begin() const noexcept { return iterator(*this, 0); }
    constexpr iterator end() const noexcept { return iterator(*this, size()); }

private:
    designator<X, kept> designator_;
    V const* sequence_;
};

template <class V>
concept indexed_sequence = requires(V const& v, std::size_t i) {
    { v.size() } -> std::convertible_to<std::size_t>;
    v[i];
};

} // namespace detail

// The elements of v at the letters of w, in the order of w: a view (see the head of this file).
template <detail::indexed_sequence V>
constexpr detail::selection<word, false, V> select(word const& w, V const& v) {
    return {detail::designator<word, false>{&w}, v};
}
template <detail::indexed_sequence V>
constexpr detail::selection<word, true, V> select(word&& w, V const& v) {
    return {detail::designator<word, true>{static_cast<word&&>(w)}, v};
}
// A temporary sequence would not live as long as the view.
template <class X, detail::indexed_sequence V>
void select(X&&, V const&&) = delete;

} // namespace lever::combinatorics
