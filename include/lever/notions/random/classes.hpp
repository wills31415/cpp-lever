// A uniform draw in a class of objects of lever::combinatorics: an object of the class, each with the
// same probability exactly (design/decisions.md S79).
//
//     namespace rnd = lever::random;
//     namespace combin = lever::combinatorics;
//     lever::generators::philox4x64 g(2026);
//     auto const hand  = rnd::uniform_in(combin::combinations(52, 5), g);   // a hand of 5 cards among 52
//     auto const order = rnd::uniform_in(combin::permutations(52), g);      // an order of the pack
//     select(rnd::uniform_in(combin::words(n, n), g), data);                // a bootstrap resample of data
//
// The class says how an object is made from choices (from_choices, notions/combinatorics/
// classes.hpp), and the choices are drawn here: choose(m) is uniform_below(m, g). The uniform law on
// the class is the image of the uniform law on the choices.
//
// The draws are one experiment seen several ways — a pack of cards shuffled, dealt, a hand looked
// at. On the same words of the generator:
//
//   permutations(n)       the pack shuffled: s(i) is the card that comes to the place i, and
//                         shuffle(v, g) puts at the place i the element s(i) of v          n − 1 draws: n, n − 1, …, 2
//   arrangements(n, k)    the k first cards dealt, in order: s(0), …, s(k − 1)             the first k of these draws
//   combinations(n, k)    the set of these k cards                                         the same
//   derangements(n)       the shuffle, started again as soon as a card comes to its own
//                         place                                                            about 1.7 n draws on average
//   words(n, k)           k letters, each uniform_below(n, g)                              k draws below n
//   subsets(n)            each of 0, …, n − 1 kept when uniform_below(2, g) is 1: the
//                         places of the letters 1 of the word of words(2, n)               n draws below 2
//
// the draws being those of uniform_below with the bounds given, in that order; none is made of a
// bound 1 (a pack of one card, an alphabet of one letter). With select, they are the samplings of
// statistics: without replacement (a combination), the same in order (an arrangement), with
// replacement (a word).
//
// Any other ranked class of fewer than 2^64 objects is drawn by its rank: one draw below its number of
// objects, then the object of that rank.
//
// A class that has no object has no uniform law: lever::outside_domain, always checked. Costs: the
// draws above, and the work of the class to make the object (O(k) for k cards, and a memory in k
// whatever n; a sort more for a combination).
#pragma once

#include <lever/notions/combinatorics/classes.hpp>
#include <lever/notions/core/outside_domain.hpp>
#include <lever/notions/random/uniform.hpp>

#include <cstdint>

namespace lever::random {

// An object of the class c, uniform: each with the probability 1 / (the number of objects of c),
// exactly, when the words of g are uniform and independent. The class is not empty
// (lever::outside_domain otherwise).
template <class C, source G>
    requires combinatorics::combinatorial_class<C> && requires(C const& c, typename C::object& x) {
        combinatorics::from_choices(c, [](std::uint64_t) { return std::uint64_t{0}; }, x);
    }
constexpr typename C::object uniform_in(C const& c, G&& g) {
    if (c.begin() == c.end()) {
        throw outside_domain("lever::random::uniform_in: the class has no object");
    }
    auto choose = [&g](std::uint64_t m) { return uniform_below(m, g); };
    typename C::object x{};
    while (!combinatorics::from_choices(c, choose, x)) {
    }
    return x;
}

} // namespace lever::random
