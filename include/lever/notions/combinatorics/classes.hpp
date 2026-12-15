// The classes of objects (design/decisions.md S77): a class is a value that stands for a finite set
// of objects of one type — the arrangements of 3 elements among 10, the permutations of 8 elements —
// of which one asks how many they are, whether an object is one of them, and all of them in order.
//
//     namespace combin = lever::combinatorics;
//     auto const podiums = combin::arrangements(10, 3);      // the words of 3 different letters below 10
//
//     cardinal<lever::integer>(podiums);                     // 720, in the ring of the user
//     podiums.size();                                        // 720, a std::uint64_t
//     podiums.contains(combin::word{7, 2, 9});               // true
//     for (combin::word const& podium : podiums) …           // all of them, in the order of the words
//
//     rank(podiums, combin::word{7, 2, 9});                  // 527: 527 podiums come before this one
//     podiums[527];                                          // the word (7, 2, 9)
//
// Two levels (the concepts below). Every class gives its cardinal, membership and its objects in
// order. A ranked class also gives the rank of an object — how many objects of the class come before
// it — and the object of a rank, without listing: which draws an object uniformly (draw a rank),
// cuts a listing in blocks of ranks, and keeps an object as a number.
//
// The order belongs to the type of the objects, not to the class: a class lists its objects in the
// order of their type (x < y), so that every class of one type agrees with the others — the
// derangements come in the order of the permutations, of which they are some.
//
// A number of objects, or a rank, has two forms:
// - the machine form — c.size(), rank(c, x), c[i], in std::uint64_t — for the classes that have fewer
//   than 2^64 objects; on a larger class it is refused (lever::outside_domain), never wrong: the class
//   knows from its construction whether its cardinal fits;
// - the form in a ring — cardinal<R>(c), rank<R>(c, x), as the numbers of
//   notions/combinatorics/counting.hpp — and c[r] for a rank r of a type that is a ring and is ordered
//   (lever::integer), for the classes of any size: the 52! orders of a pack of cards.
//
// A rank that is no rank of the class (c[i] with i ≥ c.size()), an object that is none of the class
// (rank(c, x) with x ∉ c): lever::outside_domain, always checked — the check is small beside the work.
//
// And how an object is made from choices (design/decisions.md S79): from_choices(c, choose, x) makes
// in x the object of c that a sequence of choices gives, choose(m) being a number below m (m ≥ 2),
// asked as many times as the class needs; it returns false when the choices are refused, and no
// object is made (a class with no object refuses always). A class says how — its member
// from_choices — so that every object comes from the same number of sequences of choices, all of the
// same bounds: when the choices are uniform and independent, the object is uniform in the class.
// The uniform law on the class is the image of the uniform law on the choices; no generator is
// named here, and lever::random::uniform_in gives the choices of one. A ranked class that says
// nothing is made from one choice, below its number of objects: the object of that rank.
#pragma once

#include <lever/notions/algebra/structures.hpp>
#include <lever/notions/combinatorics/counting.hpp>
#include <lever/notions/core/detail/buffer.hpp>
#include <lever/notions/core/outside_domain.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>

namespace lever::combinatorics {

namespace detail {

// The ring ℤ/2⁶⁴ℤ, which the words of the machine are with their sums and products: the protocol asks
// for cardinal<R> and rank<R> in one ring, this one, and the conformance suite compares the two forms
// of a number in it.
struct residue {
    using lever_structure = structures::commutative_ring;
    std::uint64_t value = 0;

    constexpr residue() noexcept = default;
    constexpr residue(int n) noexcept : value(n < 0 ? std::uint64_t{0} - (std::uint64_t{0} - static_cast<std::uint64_t>(n)) : static_cast<std::uint64_t>(n)) {}
    constexpr explicit residue(std::uint64_t n) noexcept : value(n) {}
    friend constexpr residue operator+(residue a, residue b) noexcept { return residue(a.value + b.value); }
    friend constexpr residue operator-(residue a, residue b) noexcept { return residue(a.value - b.value); }
    friend constexpr residue operator-(residue a) noexcept { return residue(std::uint64_t{0} - a.value); }
    friend constexpr residue operator*(residue a, residue b) noexcept { return residue(a.value * b.value); }
    friend constexpr bool operator==(residue, residue) noexcept = default;
};

// Where a listing ends.
struct last {};

// A natural number that may leave 64 bits: its value while it fits.
struct natural {
    std::uint64_t value = 1;
    bool fits = true;

    constexpr natural& operator*=(std::uint64_t factor) noexcept {
        if (factor == 0) {
            value = 0;
            fits = true;
        } else if (fits && value > ~std::uint64_t{0} / factor) {
            fits = false;
        } else if (fits) {
            value *= factor;
        }
        return *this;
    }
    friend constexpr bool operator==(natural const&, natural const&) noexcept = default;
};

// bᵉ in the ring R, by squaring: 2 log₂ e products at most.
template <ring R>
constexpr R power(std::uint64_t b, std::uint64_t e) {
    R r(1);
    R square = image<R>(b);
    for (; e != 0; e /= 2) {
        if (e % 2 != 0) {
            r = static_cast<R>(r * square);
        }
        if (e > 1) {
            square = static_cast<R>(square * square);
        }
    }
    return r;
}

// C(n, k) in 64 bits while it fits: C(n − m + t, t) for t = 1, …, m = min(k, n − k), each from the one
// before by a product and an exact division — t divides r · x, and what the gcd of r and t leaves of t
// divides x alone.
constexpr natural choose(std::uint64_t n, std::uint64_t k) noexcept {
    natural r;
    if (k > n) {
        r *= 0;
        return r;
    }
    std::uint64_t const m = k < n - k ? k : n - k;
    for (std::uint64_t t = 1; t <= m && r.fits; ++t) {
        std::uint64_t a = r.value, b = t;
        while (b != 0) {
            std::uint64_t const rest = a % b;
            a = b;
            b = rest;
        }
        r.value /= a;
        r *= (n - m + t) / (t / a);
    }
    return r;
}

// The number of objects in 64 bits, or the refusal of the machine form.
constexpr std::uint64_t machine(natural const& n) {
    if (!n.fits) {
        throw outside_domain("lever::combinatorics: the class has 2^64 objects or more; cardinal<R> and rank<R> give "
                             "their number and their ranks in a ring");
    }
    return n.value;
}

[[noreturn]] inline void no_rank() { throw outside_domain("lever::combinatorics: the rank is below the number of objects of the class"); }
[[noreturn]] inline void no_object() { throw outside_domain("lever::combinatorics: the object is one of the class"); }

// The mixed radix of bases b₀, …, b_{k − 1}: r = d₀ · b₁ ⋯ b_{k − 1} + d₁ · b₂ ⋯ b_{k − 1} + … + d_{k − 1},
// 0 ≤ dᵢ < bᵢ — the number that the digits write when they are compared as in a dictionary. `base` and
// `digit` give bᵢ and dᵢ for i < k.

// r in 64 bits, for a product of the bases that fits.
template <class Base, class Digit>
constexpr std::uint64_t written(std::size_t k, Base base, Digit digit) {
    std::uint64_t r = 0;
    for (std::size_t i = 0; i < k; ++i) r = r * base(i) + digit(i);
    return r;
}

// r in the ring R.
template <ring R, class Base, class Digit>
constexpr R written_in(std::size_t k, Base base, Digit digit) {
    R r(0);
    for (std::size_t i = 0; i < k; ++i) r = static_cast<R>(static_cast<R>(r * image<R>(base(i))) + image<R>(digit(i)));
    return r;
}

// The digits of r, a rank of 64 bits below the product of the bases.
template <class Base>
constexpr void digits(std::uint64_t r, std::size_t k, Base base, std::size_t* out) {
    for (std::size_t i = k; i-- > 0;) {
        std::uint64_t const b = base(i);
        out[i] = static_cast<std::size_t>(r % b);
        r /= b;
    }
}

// A type of ranks of any size: a ring that is ordered.
template <class I>
concept big_rank = ring<I> && std::totally_ordered<I>;

// The digits of r in an ordered ring, which compares, multiplies and subtracts but may not divide:
// dᵢ is found by bisection, dᵢ · W ≤ r < (dᵢ + 1) · W for W the weight b_{i + 1} ⋯ b_{k − 1}. False when
// r is no whole number of [0, b₀ ⋯ b_{k − 1}).
template <big_rank I, class Base>
constexpr bool digits(I r, std::size_t k, Base base, std::size_t* out) {
    buffer<I> weight(k + 1);
    weight.data()[k] = I(1);
    for (std::size_t i = k; i-- > 0;) weight.data()[i] = static_cast<I>(weight.data()[i + 1] * image<I>(base(i)));
    if (r < I(0) || !(r < weight.data()[0])) {
        return false;
    }
    for (std::size_t i = 0; i < k; ++i) {
        I const& w = weight.data()[i + 1];
        std::uint64_t low = 0, high = base(i); // low · w ≤ r < high · w
        while (high - low > 1) {
            std::uint64_t const middle = low + (high - low) / 2;
            if (r < static_cast<I>(image<I>(middle) * w)) {
                high = middle;
            } else {
                low = middle;
            }
        }
        out[i] = static_cast<std::size_t>(low);
        r = static_cast<I>(r - static_cast<I>(image<I>(low) * w));
    }
    return r == I(0);
}

// A sequence of k different letters and its code: dᵢ is the place of wᵢ among the letters that
// w₀, …, w_{i − 1} have left, dᵢ = wᵢ − #{j < i : wⱼ < wᵢ}. Two sequences of different letters compare
// as their codes do. O(k²).
constexpr void code(std::size_t const* letters, std::size_t k, std::size_t* out) {
    for (std::size_t i = 0; i < k; ++i) {
        std::size_t below = 0;
        for (std::size_t j = 0; j < i; ++j) below += letters[j] < letters[i] ? 1 : 0;
        out[i] = letters[i] - below;
    }
}

// The sequence of a code, in place: wᵢ is the dᵢ-th letter (from 0) that w₀, …, w_{i − 1} have left.
// O(k²).
constexpr void decode(std::size_t* code_then_letters, std::size_t k) {
    buffer<std::size_t> taken(k); // w₀, …, w_{i − 1}, increasing
    for (std::size_t i = 0; i < k; ++i) {
        std::size_t letter = code_then_letters[i];
        std::size_t place = 0;
        while (place < i && taken.data()[place] <= letter) {
            ++letter;
            ++place;
        }
        for (std::size_t j = i; j > place; --j) taken.data()[j] = taken.data()[j - 1];
        taken.data()[place] = letter;
        code_then_letters[i] = letter;
    }
}

// The objects of the class C in order, one at a time: the class steps from an object to the next in
// place (C::first, C::next), and the listing ends at `last`. An input iterator: the object it shows
// lives in it.
template <class C>
class listing {
public:
    using value_type = typename C::object;
    using difference_type = std::ptrdiff_t;

    constexpr explicit listing(C const& c) : class_(c), shown_(), live_(class_.first(shown_)) {}

    constexpr value_type const& operator*() const noexcept { return shown_; }
    constexpr value_type const* operator->() const noexcept { return &shown_; }
    constexpr listing& operator++() {
        live_ = class_.next(shown_);
        return *this;
    }
    constexpr void operator++(int) { ++*this; }
    friend constexpr bool operator==(listing const& l, last) noexcept { return !l.live_; }

private:
    C class_;
    value_type shown_;
    bool live_;
};

} // namespace detail

// A class of objects: a regular value C, of objects of the type C::object, that gives its number of
// objects in a ring (c.cardinal<R>()) and in 64 bits (c.size()), membership (c.contains(x)), and its
// objects in the order of their type (c.begin(), c.end()).
template <class C>
concept combinatorial_class = std::regular<C> && std::totally_ordered<typename C::object> &&
                              requires(C const& c, typename C::object const& x) {
                                  { c.template cardinal<detail::residue>() } -> std::same_as<detail::residue>;
                                  { c.size() } -> std::same_as<std::uint64_t>;
                                  { c.contains(x) } -> std::same_as<bool>;
                                  { *c.begin() } -> std::same_as<typename C::object const&>;
                                  { c.begin() == c.end() } -> std::convertible_to<bool>;
                              };

// A ranked class: it also gives the rank of an object, in a ring and in 64 bits, and the object of a
// rank of 64 bits (c[i]) — and of a rank of an ordered ring (c[r]), which a concept cannot ask of
// every such ring.
template <class C>
concept ranked_class = combinatorial_class<C> && requires(C const& c, typename C::object const& x, std::uint64_t i) {
    { c.template rank<detail::residue>(x) } -> std::same_as<detail::residue>;
    { c.rank(x) } -> std::same_as<std::uint64_t>;
    { c[i] } -> std::same_as<typename C::object>;
};

// The number of objects of the class c, in the ring R: the image of the natural number, as the
// numbers of notions/combinatorics/counting.hpp.
template <ring R, class C>
    requires requires(C const& c) {
        { c.template cardinal<R>() } -> std::same_as<R>;
    }
constexpr R cardinal(C const& c) {
    return c.template cardinal<R>();
}

// The object of c that the choices give, in x; false when they are refused (see the head of this
// file). By the class's own member …
template <class C, class Choose>
    requires requires(C const& c, Choose& choose, typename C::object& x) {
        { c.from_choices(choose, x) } -> std::same_as<bool>;
    }
constexpr bool from_choices(C const& c, Choose&& choose, typename C::object& x) {
    return c.from_choices(choose, x);
}

// … or, for a ranked class that has none, from one choice below its number of objects (none when it
// has one object): the object of that rank. The class has fewer than 2^64 objects
// (lever::outside_domain otherwise).
template <ranked_class C, class Choose>
    requires(!requires(C const& c, Choose& choose, typename C::object& x) { c.from_choices(choose, x); })
constexpr bool from_choices(C const& c, Choose&& choose, typename C::object& x) {
    std::uint64_t const objects = c.size();
    if (objects == 0) {
        return false;
    }
    x = c[objects == 1 ? 0 : static_cast<std::uint64_t>(choose(objects))];
    return true;
}

// The rank of x in the ranked class c: the number of objects of c that come before x. In 64 bits, for
// a class of fewer than 2^64 objects (lever::outside_domain otherwise) …
template <class C>
    requires requires(C const& c, typename C::object const& x) {
        { c.rank(x) } -> std::same_as<std::uint64_t>;
    }
constexpr std::uint64_t rank(C const& c, typename C::object const& x) {
    return c.rank(x);
}

// … and in the ring R, for a class of any size. x is an object of c (lever::outside_domain otherwise).
template <ring R, class C>
    requires requires(C const& c, typename C::object const& x) {
        { c.template rank<R>(x) } -> std::same_as<R>;
    }
constexpr R rank(C const& c, typename C::object const& x) {
    return c.template rank<R>(x);
}

} // namespace lever::combinatorics
