// The conformance suites of the classes of objects (charter §4.6, §7.3; design/decisions.md S77): a
// class is gone through, and what it says of its objects is compared with what the listing shows.
//
//     auto const report = lever::conformance::check_ranked_class(lever::combinatorics::arrangements(6, 3));
//     // report.passed; report.axiom: the first law that failed; report.counterexample: where.
//
// The laws of a class c, for the objects x₀, x₁, … that it lists (the first `cases` of them):
//
//     xᵢ ∈ c                                        every listed object is one of the class
//     x₀ < x₁ < …                                   the listing follows the order of the type
//     the listing has c.size() objects              when it was gone through to its end
//     cardinal<R>(c) = c.size() in ℤ/2⁶⁴ℤ           the two forms of the number of objects agree
//
// and of a ranked class:
//
//     rank(c, xᵢ) = i                               the rank is the place in the listing
//     c[i] = xᵢ                                     the object of a rank is the one listed there
//     rank<R>(c, xᵢ) = rank(c, xᵢ) in ℤ/2⁶⁴ℤ        the two forms of a rank agree
//     rank(c, c[r]) = r                             for ranks r drawn in the whole class
//
// The laws on c.size() and on the ranks of 64 bits are for the classes of fewer than 2^64 objects;
// on a larger one the suite checks that the machine form is refused, and the laws that remain.
//
// And for the ranks given in an ordered ring I, which a concept cannot ask of a class for every such
// ring — check_ranks_in<I>(c), on the first objects listed and on the last ranks of the class:
//
//     c[i · 1] = xᵢ and rank<I>(c, xᵢ) = i · 1      the object and the rank, for the place i taken in I
//     rank<I>(c, c[r]) = r                          for r = N − 1, N − 2, …, N the cardinal in I
//     c[N] and c[−1] are refused                    no rank of the class
#pragma once

#include <lever/notions/combinatorics/classes.hpp>
#include <lever/notions/core/conformance.hpp>
#include <lever/notions/core/mix.hpp>
#include <lever/notions/core/outside_domain.hpp>

#include <cstddef>
#include <cstdint>

namespace lever::conformance {

namespace detail {

// Whether the class gives its number of objects in 64 bits: the refusal is an exception.
template <class C>
bool has_machine_size(C const& c) {
    try {
        (void)c.size();
    } catch (outside_domain const&) {
        return false;
    }
    return true;
}

inline report broken(report r, char const* axiom, char const* what, std::uint64_t where) {
    r.passed = false;
    r.axiom = axiom;
    r.counterexample = {{{what, {where}, 1}}};
    return r;
}

template <class C, bool ranked>
report check_class(C const& c, options const& opts) {
    using residue = combinatorics::detail::residue;
    report r;
    bool const sized = has_machine_size(c);
    std::uint64_t place = 0;
    bool ended = true;
    typename C::object previous{};
    for (auto const& x : c) {
        if (place >= opts.cases) {
            ended = false;
            break;
        }
        ++r.cases;
        if (!c.contains(x)) return broken(r, "every listed object is one of the class", "the object listed at the place", place);
        if (place > 0 && !(previous < x)) return broken(r, "the listing follows the order of the type", "the object listed at the place", place);
        if constexpr (ranked) {
            if (sized) {
                if (c.rank(x) != place) return broken(r, "the rank of an object is its place in the listing", "the object listed at the place", place);
                if (!(c[place] == x)) return broken(r, "the object of a rank is the one listed there", "the object listed at the place", place);
                if (!(c.template rank<residue>(x) == residue(place))) {
                    return broken(r, "the rank in a ring is the image of the rank", "the object listed at the place", place);
                }
            } else if (!(c.template rank<residue>(x) == residue(place))) {
                return broken(r, "the rank in a ring is the image of the place in the listing", "the object listed at the place", place);
            }
        }
        previous = x;
        ++place;
    }
    if (sized) {
        if (ended && c.size() != place) return broken(r, "the listing has c.size() objects", "the number of objects listed", place);
        if (!(c.template cardinal<residue>() == residue(c.size()))) {
            return broken(r, "the cardinal in a ring is the image of c.size()", "the number of objects listed", place);
        }
        if constexpr (ranked) {
            for (std::size_t i = 0; i < opts.cases && c.size() != 0; ++i) {
                std::uint64_t const drawn = lever::mix(opts.seed, i) % c.size();
                ++r.cases;
                if (!c.contains(c[drawn])) return broken(r, "the object of a rank is one of the class", "the rank", drawn);
                if (c.rank(c[drawn]) != drawn) return broken(r, "the rank of the object of a rank is this rank", "the rank", drawn);
            }
        }
    }
    return r;
}

} // namespace detail

// The laws of a class of objects, on the first `cases` objects that c lists.
template <combinatorics::combinatorial_class C>
report check_combinatorial_class(C const& c, options const& opts = {}) {
    return detail::check_class<C, false>(c, opts);
}

// The same and the laws of the ranks, on these objects and on `cases` ranks drawn in the class.
template <combinatorics::ranked_class C>
report check_ranked_class(C const& c, options const& opts = {}) {
    return detail::check_class<C, true>(c, opts);
}

// The laws of the ranks given in the ordered ring I (lever::integer), on the first `cases` objects
// that c lists and on its last ranks.
template <class I, combinatorics::ranked_class C>
    requires combinatorics::detail::big_rank<I>
report check_ranks_in(C const& c, options const& opts = {}) {
    report r;
    auto const refused = [&c](I const& rank) {
        try {
            (void)c[rank];
        } catch (outside_domain const&) {
            return true;
        }
        return false;
    };
    std::uint64_t place = 0;
    for (auto const& x : c) {
        if (place >= opts.cases) {
            break;
        }
        ++r.cases;
        I const i = combinatorics::detail::image<I>(place);
        if (!(c[i] == x)) return detail::broken(r, "the object of a rank given in an ordered ring is the one listed there", "the object listed at the place", place);
        if (!(c.template rank<I>(x) == i)) return detail::broken(r, "the rank in an ordered ring is the place in the listing", "the object listed at the place", place);
        ++place;
    }
    I const number = c.template cardinal<I>();
    if (!refused(number) || !refused(I(-1))) return detail::broken(r, "the cardinal and −1 are no ranks of the class", "the number of objects listed", place);
    I rank = number;
    for (std::uint64_t back = 0; back < 8 && back < place; ++back) { // the last ranks: N − 1, N − 2, …
        rank = static_cast<I>(rank - I(1));
        ++r.cases;
        auto const x = c[rank];
        if (!c.contains(x)) return detail::broken(r, "the object of a rank is one of the class", "the rank, counted from the last one", back);
        if (!(c.template rank<I>(x) == rank)) return detail::broken(r, "the rank of the object of a rank is this rank", "the rank, counted from the last one", back);
    }
    return r;
}

} // namespace lever::conformance
