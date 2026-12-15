// The probability of an event, the expectation of a random variable, its variance and the covariance
// of two (design/decisions.md S84): four objects of lever::probability, named by whole words.
//
//     namespace proba = lever::probability;
//     namespace laws = proba::laws;
//     using lever::rational;
//     proba::space omega;
//     proba::variable const X(omega, laws::binomial<rational>({.trials = 10, .p = rational(1, 3)}));
//     proba::variable const Y(omega, laws::geometric<rational>({.p = rational(1, 2)}));
//     proba::probability(X > 2 && Y <= 1);                    // P(X > 2) P(Y ≤ 1), exact: a rational
//     proba::probability(lever::equal(X, 0) || !(Y < 3));     // P(A ∪ B), the same variables independent
//     proba::expectation(X);  proba::variance(X);             // 10/3 and 20/9, from the law of X
//     proba::covariance(X, Y);  proba::covariance(X, X);      // 0 (independent), and Var(X)
//     proba::probability(X > 2, g, 100000, lever::approximate);      // estimated by Monte Carlo
//     proba::expectation(X * Y, g, 100000, lever::approximate);
//
// The notation of the blackboard is one line of the user's code per object, as the alias of a
// namespace is (defined by the user, never by the library):
//
//     constexpr auto const& P = proba::probability;
//     constexpr auto const& E = proba::expectation;
//     P(X > 2 && Y <= 1);  E(X);
//
// The library keeps the whole words: P is the number type of the laws (their template parameter), and
// the user's templates name their parameters P and E.
//
// - probability(A), exact: A compares variables of exact laws (over a field such as lever::rational)
//   with constants — X < c, c <= X, lever::equal(X, c)… —, the comparisons joined by &&, || and !.
//   The variables of a space are independent (each is a new factor of Ω, S23), so P(A) is a sum of
//   products of masses of their laws. The line of each variable is cut at its constants t₀ < … < tₖ₋₁
//   into 2k + 1 pieces, the points {tₘ} and the open intervals between them, on each of which every
//   comparison of that variable keeps one truth value; P(A) sums, over the pieces of the variables taken
//   one after the other, the products of their masses (L(I), the law as a measure) where A holds. It
//   stops as soon as the pieces already chosen decide A (Kleene's three truth values: false, true,
//   unknown) and skips the pieces of mass 0. Exact, in the real type the laws share. Cost: at most
//   Π (2kⱼ + 1) products, kⱼ the number of distinct constants of the j-th variable, each with one
//   evaluation of A; 2kⱼ + 1 masses of intervals per variable. Any other event — of a law over double,
//   X < Y, X + Y > 2 — has no exact probability here: the call is refused and names the rule; it is
//   estimated with lever::approximate.
// - expectation(X) and variance(X) of a variable: the mean and the variance of its law, as the law
//   gives them (exact over an exact field; over double, the reference its header publishes, exact or
//   correctly rounded); refused for a construction of measures, which does not know them (S86). covariance(X, Y) of two variables of one space: Var(X) when they are one
//   variable, 0 otherwise (independent). Those of an expression (E[X · Y], Var(X + Y)) come with the
//   law of an expression (S23, what remains).
// - probability(A, g, n, lever::approximate) and expectation(X, g, n, lever::approximate): the Monte
//   Carlo estimate over the outcomes g.substream(0), …, g.substream(n − 1) (charter R1, R2: the same
//   bits in any order, on any number of threads), the values summed exactly and rounded once, then
//   divided by n; for an event, the frequency of A. An estimate, asked for with lever::approximate
//   (S27); its error is statistical, O(σ/√n). Narrow contract: n > 0. Cost: n evaluations.
//
// The objects are not found by argument-dependent lookup: write proba::probability, or the user's P.
// Inside namespace lever::probability they hide a local variable of the same name under GCC's -Wshadow
// and MSVC's C4459: the library names its locals otherwise.
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/core/detail/buffer.hpp>
#include <lever/notions/floating_point_arithmetic/accumulator.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/probability/law.hpp>
#include <lever/notions/probability/variable.hpp>
#include <lever/notions/sets/infinity.hpp>
#include <lever/notions/sets/interval.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability {

namespace detail {

// A comparison of a variable X with a constant c, read X r c: c < X is X > c.
enum class relation : unsigned char { less, less_equal, greater, greater_equal, equal, not_equal };

template <class Op>
concept comparison = std::same_as<Op, op_less> || std::same_as<Op, op_less_equal> || std::same_as<Op, op_greater> ||
                     std::same_as<Op, op_greater_equal> || std::same_as<Op, op_equal> || std::same_as<Op, op_not_equal>;

template <comparison Op>
constexpr relation relation_of() noexcept {
    if constexpr (std::same_as<Op, op_less>) {
        return relation::less;
    } else if constexpr (std::same_as<Op, op_less_equal>) {
        return relation::less_equal;
    } else if constexpr (std::same_as<Op, op_greater>) {
        return relation::greater;
    } else if constexpr (std::same_as<Op, op_greater_equal>) {
        return relation::greater_equal;
    } else if constexpr (std::same_as<Op, op_equal>) {
        return relation::equal;
    } else {
        return relation::not_equal;
    }
}

// c r X is X r' c.
constexpr relation mirrored(relation r) noexcept {
    switch (r) {
    case relation::less: return relation::greater;
    case relation::less_equal: return relation::greater_equal;
    case relation::greater: return relation::less;
    case relation::greater_equal: return relation::less_equal;
    default: return r; // = and ≠ are symmetric
    }
}

// The pieces of a line cut at t₀ < … < tₖ₋₁, numbered in the order of the line: 2m the open interval
// below tₘ (above tₘ₋₁), 2m + 1 the point {tₘ}, 2k the open interval above tₖ₋₁. So X r tₘ holds on the
// piece c exactly when c r 2m + 1.
constexpr bool holds(relation r, std::size_t piece, std::size_t point) noexcept {
    switch (r) {
    case relation::less: return piece < point;
    case relation::less_equal: return piece <= point;
    case relation::greater: return piece > point;
    case relation::greater_equal: return piece >= point;
    case relation::equal: return piece == point;
    default: return piece != point;
    }
}

// The events whose probability is exact: comparisons of a variable of an exact law with a constant,
// joined by &&, || and !, the laws sharing their real type. `comparisons` counts the comparisons.
template <class A>
struct exact_event_traits {
    static constexpr bool value = false;
};

template <class Op, class L, class T>
    requires(comparison<Op> && exact_law<L>)
struct exact_event_traits<expression<Op, variable<L>, constant<T>>> {
    static constexpr bool value = true;
    using real_type = typename law_types<L>::real_type;
    static constexpr std::size_t comparisons = 1;
};

template <class Op, class L, class T>
    requires(comparison<Op> && exact_law<L>)
struct exact_event_traits<expression<Op, constant<T>, variable<L>>> {
    static constexpr bool value = true;
    using real_type = typename law_types<L>::real_type;
    static constexpr std::size_t comparisons = 1;
};

template <class A, class B>
concept joinable_events = exact_event_traits<A>::value && exact_event_traits<B>::value &&
                          std::same_as<typename exact_event_traits<A>::real_type, typename exact_event_traits<B>::real_type>;

template <class Op, class A, class B>
    requires((std::same_as<Op, op_and> || std::same_as<Op, op_or>) && joinable_events<A, B>)
struct exact_event_traits<expression<Op, A, B>> {
    static constexpr bool value = true;
    using real_type = typename exact_event_traits<A>::real_type;
    static constexpr std::size_t comparisons = exact_event_traits<A>::comparisons + exact_event_traits<B>::comparisons;
};

template <class A>
    requires(exact_event_traits<A>::value)
struct exact_event_traits<expression<op_not, A>> {
    static constexpr bool value = true;
    using real_type = typename exact_event_traits<A>::real_type;
    static constexpr std::size_t comparisons = exact_event_traits<A>::comparisons;
};

template <class A>
concept exact_event = exact_event_traits<std::remove_cvref_t<A>>::value;

// f(X, r, c) for each comparison X r c of an exact event, from left to right.
template <class Op, class A, class B, class F>
    requires(std::same_as<Op, op_and> || std::same_as<Op, op_or>)
constexpr void for_each_comparison(expression<Op, A, B> const& a, F& f) {
    for_each_comparison(a.first(), f);
    for_each_comparison(a.second(), f);
}
template <class A, class F>
constexpr void for_each_comparison(expression<op_not, A> const& a, F& f) {
    for_each_comparison(a.first(), f);
}
template <comparison Op, class L, class T, class F>
constexpr void for_each_comparison(expression<Op, variable<L>, constant<T>> const& a, F& f) {
    f(a.first(), relation_of<Op>(), a.second().value);
}
template <comparison Op, class L, class T, class F>
constexpr void for_each_comparison(expression<Op, constant<T>, variable<L>> const& a, F& f) {
    f(a.second(), mirrored(relation_of<Op>()), a.first().value);
}

// The lines of the variables of an event, cut at their constants, and the pieces chosen so far. The
// variables are numbered in the order of their first comparison; the comparisons in their order.
template <class K>
struct cut_lines {
    lever::detail::buffer<std::size_t> variable_of; // per comparison: the number of its variable
    lever::detail::buffer<relation> relations;      // per comparison: X r c
    lever::detail::buffer<std::size_t> point_of;    // per comparison: the piece {c} of its line
    lever::detail::buffer<std::size_t> first_piece; // the pieces of the variable j: first_piece[j], …, first_piece[j + 1] − 1
    lever::detail::buffer<K> masses;                // the mass of each piece, by the law of its variable
    lever::detail::buffer<std::size_t> chosen;      // per variable: the piece chosen, in its line
    std::size_t variables = 0;
    std::size_t decided = 0; // the variables 0, …, decided − 1 have a piece chosen
    std::size_t next = 0;    // the comparison an evaluation reads next
};

// Kleene's three truth values: A is decided by the pieces chosen, or not yet.
enum class truth : unsigned char { no, yes, unknown };

template <class A, class B, class K>
constexpr truth evaluate(expression<op_and, A, B> const& a, cut_lines<K>& lines) {
    truth const left = evaluate(a.first(), lines);
    truth const right = evaluate(a.second(), lines); // read even when left decides: the comparisons are read in order
    if (left == truth::no || right == truth::no) {
        return truth::no;
    }
    return left == truth::yes && right == truth::yes ? truth::yes : truth::unknown;
}
template <class A, class B, class K>
constexpr truth evaluate(expression<op_or, A, B> const& a, cut_lines<K>& lines) {
    truth const left = evaluate(a.first(), lines);
    truth const right = evaluate(a.second(), lines);
    if (left == truth::yes || right == truth::yes) {
        return truth::yes;
    }
    return left == truth::no && right == truth::no ? truth::no : truth::unknown;
}
template <class A, class K>
constexpr truth evaluate(expression<op_not, A> const& a, cut_lines<K>& lines) {
    truth const operand = evaluate(a.first(), lines);
    return operand == truth::unknown ? truth::unknown : operand == truth::yes ? truth::no : truth::yes;
}
template <comparison Op, class X, class Y, class K>
constexpr truth evaluate(expression<Op, X, Y> const&, cut_lines<K>& lines) {
    std::size_t const c = lines.next++;
    std::size_t const j = lines.variable_of.data()[c];
    if (j >= lines.decided) {
        return truth::unknown;
    }
    return holds(lines.relations.data()[c], lines.chosen.data()[j], lines.point_of.data()[c]) ? truth::yes : truth::no;
}

// P(A | the pieces of the variables 0, …, j − 1): over the pieces of the variable j, of positive mass.
template <class K, class A>
constexpr K conditional_probability(A const& a, cut_lines<K>& lines, std::size_t j) {
    lines.decided = j;
    lines.next = 0;
    truth const decided = evaluate(a, lines);
    if (decided != truth::unknown) {
        return decided == truth::yes ? K(1) : K(0);
    }
    K total(0);
    std::size_t const first = lines.first_piece.data()[j];
    for (std::size_t piece = first; piece < lines.first_piece.data()[j + 1]; ++piece) {
        K const& mass = lines.masses.data()[piece];
        if (mass == K(0)) {
            continue;
        }
        lines.chosen.data()[j] = piece - first;
        total = total + mass * conditional_probability(a, lines, j + 1);
    }
    return total;
}

template <class A>
constexpr typename exact_event_traits<A>::real_type exact_probability(A const& a) {
    using K = typename exact_event_traits<A>::real_type;
    constexpr std::size_t comparisons = exact_event_traits<A>::comparisons;
    cut_lines<K> lines;
    lines.variable_of = lever::detail::buffer<std::size_t>(comparisons);
    lines.relations = lever::detail::buffer<relation>(comparisons);
    lines.point_of = lever::detail::buffer<std::size_t>(comparisons);

    // The variables, numbered in the order of their first comparison.
    lever::detail::buffer<std::uint64_t> identities(comparisons);
    std::size_t c = 0;
    auto number = [&](auto const& x, relation r, auto const&) {
        std::size_t j = 0;
        while (j < lines.variables && identities.data()[j] != x.identity()) {
            ++j;
        }
        if (j == lines.variables) {
            identities.data()[lines.variables++] = x.identity();
        }
        lines.variable_of.data()[c] = j;
        lines.relations.data()[c] = r;
        ++c;
    };
    for_each_comparison(a, number);

    // The line of each variable, at its first comparison: its constants sorted, the masses of its
    // pieces, and the piece of each of its constants. At most 2 per comparison and 1 per variable.
    lines.first_piece = lever::detail::buffer<std::size_t>(lines.variables + 1);
    lines.masses = lever::detail::buffer<K>(2 * comparisons + lines.variables);
    lines.chosen = lever::detail::buffer<std::size_t>(lines.variables);
    std::size_t seen = 0;
    c = 0;
    auto cut = [&](auto const& x, relation, auto const& t) {
        using T = std::remove_cvref_t<decltype(t)>;
        std::size_t const j = lines.variable_of.data()[c++];
        if (j != seen) {
            return; // not the first comparison of its variable
        }
        ++seen;
        // The distinct constants of X, sorted: insertion into the prefix of the buffer.
        lever::detail::buffer<T> points(comparisons);
        std::size_t distinct = 0, other = 0;
        auto insert = [&](auto const&, relation, auto const& u) {
            if constexpr (std::same_as<std::remove_cvref_t<decltype(u)>, T>) { // one variable: one value type
                if (lines.variable_of.data()[other] == j) {
                    std::size_t place = 0;
                    while (place < distinct && points.data()[place] < u) {
                        ++place;
                    }
                    if (place == distinct || !(points.data()[place] == u)) {
                        for (std::size_t later = distinct; later > place; --later) {
                            points.data()[later] = points.data()[later - 1];
                        }
                        points.data()[place] = u;
                        ++distinct;
                    }
                }
            }
            ++other;
        };
        for_each_comparison(a, insert);
        // The masses of the 2k + 1 pieces.
        std::size_t const first = lines.first_piece.data()[j];
        for (std::size_t m = 0; m <= distinct; ++m) {
            sets::interval<T> gap; // distinct > 0: the variable has a comparison
            if (m == 0) {
                gap = sets::interval<T>(-sets::infinity, sets::open(points.data()[0]));
            } else if (m == distinct) {
                gap = sets::interval<T>(sets::open(points.data()[m - 1]), sets::infinity);
            } else {
                gap = sets::interval<T>(sets::open(points.data()[m - 1]), sets::open(points.data()[m]));
            }
            lines.masses.data()[first + 2 * m] = x.law()(gap).value();
            if (m < distinct) {
                lines.masses.data()[first + 2 * m + 1] = x.law()(sets::interval<T>(points.data()[m])).value();
            }
        }
        lines.first_piece.data()[j + 1] = first + 2 * distinct + 1;
        // The piece {c} of each constant of X.
        other = 0;
        auto locate = [&](auto const&, relation, auto const& u) {
            if constexpr (std::same_as<std::remove_cvref_t<decltype(u)>, T>) {
                if (lines.variable_of.data()[other] == j) {
                    std::size_t m = 0;
                    while (!(points.data()[m] == u)) {
                        ++m;
                    }
                    lines.point_of.data()[other] = 2 * m + 1;
                }
            }
            ++other;
        };
        for_each_comparison(a, locate);
    };
    for_each_comparison(a, cut);
    return conditional_probability(a, lines, 0);
}

// The Monte Carlo estimate of E[X] over n outcomes of g.
template <class X, class G>
double monte_carlo(X const& x, G const& g, std::uint64_t n) {
    LEVER_PRE(n > 0);
    floating_point_arithmetic::detail::long_accumulator total;
    for (std::uint64_t i = 0; i < n; ++i) {
        auto stream = g.substream(i);
        if constexpr (requires { x(stream); }) {
            total.add(static_cast<double>(x(stream)));
        } else {
            total.add(static_cast<double>(x(stream, approximate)));
        }
    }
    return total.rounded() / static_cast<double>(n);
}

template <class X>
concept averaged = random_variable<X> && (std::floating_point<typename std::remove_cvref_t<X>::value_type> ||
                                          std::integral<typename std::remove_cvref_t<X>::value_type>);

template <class G>
concept substreams = requires(G const& g, std::uint64_t i) { g.substream(i); };

struct probability_function {
    // P(A), exact.
    template <class A>
        requires exact_event<A>
    constexpr typename exact_event_traits<std::remove_cvref_t<A>>::real_type operator()(A const& a) const {
        return exact_probability(a);
    }
    // Another event: estimated, P(A, g, n, lever::approximate).
    template <class A, class an_exact_probability_needs_variables_of_exact_laws_compared_with_constants = void>
        requires(event<A> && !exact_event<A>)
    void operator()(A const&) const = delete;

    // P(A) estimated by Monte Carlo: the frequency of A over n outcomes of g.
    template <class A, substreams G>
        requires event<A>
    double operator()(A const& a, G const& g, std::uint64_t n, approximate_t) const {
        return monte_carlo(a, g, n);
    }
};

// A law that gives its moments: the laws of laws::, not the constructions of measures (S86).
template <class L>
concept with_moments = requires(L const& law) {
    law.mean();
    law.variance();
};

struct expectation_function {
    // E[X], the mean of the law of X.
    template <class L>
        requires with_moments<L>
    constexpr auto operator()(variable<L> const& x) const {
        return x.law().mean();
    }
    template <class L, class the_moments_of_a_construction_of_measures_are_not_known_estimate_them_with_lever_approximate = void>
        requires(!with_moments<L>)
    void operator()(variable<L> const&) const = delete;
    // E[X] estimated by Monte Carlo over n outcomes of g.
    template <class X, substreams G>
        requires averaged<X>
    double operator()(X const& x, G const& g, std::uint64_t n, approximate_t) const {
        return monte_carlo(x, g, n);
    }
};

struct variance_function {
    // Var(X), the variance of the law of X.
    template <class L>
        requires with_moments<L>
    constexpr auto operator()(variable<L> const& x) const {
        return x.law().variance();
    }
    template <class L, class the_moments_of_a_construction_of_measures_are_not_known = void>
        requires(!with_moments<L>)
    void operator()(variable<L> const&) const = delete;
};

struct covariance_function {
    // Cov(X, Y) of two variables of one space: Var(X) when they are one variable, 0 otherwise.
    template <class L, class M>
        requires(with_moments<L> && with_moments<M> &&
                 std::same_as<typename law_types<L>::real_type, typename law_types<M>::real_type>)
    constexpr typename law_types<L>::real_type operator()(variable<L> const& x, variable<M> const& y) const {
        LEVER_PRE(x.of() == y.of());
        if constexpr (std::same_as<L, M>) {
            if (x == y) {
                return x.law().variance();
            }
        }
        return typename law_types<L>::real_type(0);
    }
};

} // namespace detail

inline constexpr detail::probability_function probability{};
inline constexpr detail::expectation_function expectation{};
inline constexpr detail::variance_function variance{};
inline constexpr detail::covariance_function covariance{};

} // namespace lever::probability

LEVER_FPA_PROTECTED_END
