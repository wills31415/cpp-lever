// What a source of random bits is: the concept read by every draw of lever::random.
#pragma once

#include <concepts>
#include <type_traits>

namespace lever::generators {

// A source of words, each meant to be uniform on [G::min(), G::max()] and independent of the
// others: an unsigned result type, a call operator, and the bounds as constant expressions,
// min() < max(). These are the requirements of the standard's uniform_random_bit_generator,
// written without <random> (a heavy header): the engines of the standard library satisfy it too.
// That the words are independent and uniform is the generator's claim, which no concept checks.
template <class G>
concept bit_generator =
    std::invocable<G&> && std::unsigned_integral<std::invoke_result_t<G&>> && requires {
        { G::min() } -> std::same_as<std::invoke_result_t<G&>>;
        { G::max() } -> std::same_as<std::invoke_result_t<G&>>;
        requires std::bool_constant<(G::min() < G::max())>::value;
    };

} // namespace lever::generators
