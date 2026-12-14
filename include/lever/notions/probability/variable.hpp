// Random variables on a probability space (design/decisions.md S23; the old decisions 72 and 77). A
// random variable is a measurable map X : Ω → E: it has a value at each outcome ω, an identity
// (X − X = 0), and a law, P ∘ X⁻¹. Only variables are drawn: X(ω) is the value of X at the outcome
// ω, and X(g) its value at a new outcome drawn from the generator g.
//
//   namespace proba = lever::probability;
//   proba::space omega;                                            // (Ω, F, P)
//   proba::variable const X(omega, proba::laws::binomial({.trials = 10, .p = 0.3}));
//   proba::variable const Y(omega, proba::laws::binomial({.trials = 5, .p = 0.5}));
//   lever::generators::philox4x64 g(2026);
//   auto const w = proba::outcome(omega, g);                     // ω, from two words of g
//   X(w); (X + Y)(w); (X - X)(w) == 0;                           // one value of X at ω
//   for (std::uint64_t i = 0; i < n; ++i)                         // Monte Carlo, in any order, on
//       sum += (X * Y)(g.substream(i));                           // any number of threads
//
// - The space. Ω is a product of independent factors, one per variable created on it: a variable is
//   created with a law, and is independent of the variables created before it. A space numbers its
//   variables in the order of their creation (their identity): no global state (charter §4.8), the
//   identities depend on the program's order only (R1). A space is neither copied nor moved (two
//   copies would number distinct variables alike).
// - An outcome ω reads two words of the generator, its key; the variable of identity i takes its value
//   from its own stream at ω, the substream i of philox4x64 keyed by the outcome's key, by the
//   algorithm of its law: X(ω) exactly, X(ω, lever::approximate) by its approximate algorithm when it
//   has no exact one (X(ω) of such a law does not compile: design/decisions.md S27). Its value is a function of (ω, i)
//   alone: the same at every occurrence of X in an expression, whatever the order of evaluation or
//   the other variables (charter R2: variables indexed by their identity, counter-based streams); an
//   outcome of g.substream(i) depends on (seed, i) only.
// - Expressions: X + Y, X − Y, X · Y, −X, and the same with a constant of the value type (2 * X + 1),
//   on variables of one space and one value type; X / Y and X / c for floating-point values only (ℤ is
//   not closed under division). Evaluated at an outcome by the operations of the value type, on the
//   values of the variables: exact for integers (narrow contract: no overflow), rounded once per
//   operation for floating-point values, products unfused (charter §4.1), so that an expression of
//   exactly drawn variables has the same bits everywhere (R3). The law of an expression is not
//   computed (it is the law of a function of the variables; its moments by linearity, the closed
//   families and convolutions come later: design/decisions.md S23, what remains).
//
// Contracts: a variable is evaluated at an outcome of its own space, and the operands of an expression
// belong to one space (narrow, LEVER_PRE, never noexcept). Costs: an outcome, two words; X(ω), the
// draw of the law of X from its stream; an expression, the draws of its variables (a variable that
// occurs twice is drawn twice, from the same stream: the same value).
#pragma once

#include <lever/notions/core/approximate.hpp>
#include <lever/notions/core/contract.hpp>
#include <lever/notions/floating_point_arithmetic/accumulator.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>
#include <lever/notions/generators/philox4x64.hpp>
#include <lever/notions/probability/law.hpp>
#include <lever/notions/random/uniform.hpp>

#include <concepts>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <utility>

LEVER_FPA_PROTECTED_BEGIN

namespace lever::probability {

template <class L>
class variable;

// A probability space Ω, a product of independent factors: one per variable created on it.
class space {
public:
    constexpr space() noexcept = default;
    space(space const&) = delete;
    space& operator=(space const&) = delete;

    // The number of variables created on Ω.
    constexpr std::uint64_t size() const noexcept { return size_; }

private:
    template <class L>
    friend class variable;

    constexpr std::uint64_t new_identity() noexcept { return size_++; }

    std::uint64_t size_ = 0;
};

// An outcome ω of a space: two words of a generator, the key of the streams of its variables.
class outcome {
public:
    template <random::source G>
    constexpr outcome(space const& omega, G&& g) : space_(&omega), key_{random::random_bits(g), 0} {
        key_[1] = random::random_bits(g);
    }

    // The stream of the variable of identity i at ω: the substream i of philox4x64 keyed by ω.
    constexpr generators::philox4x64 stream(std::uint64_t identity) const noexcept {
        return generators::philox4x64(key_[0], key_[1]).substream(identity);
    }

    constexpr space const* of() const noexcept { return space_; }

    friend constexpr bool operator==(outcome const&, outcome const&) = default;

private:
    space const* space_;
    std::uint64_t key_[2];
};

namespace detail {

template <class T>
struct is_random_variable : std::false_type {};

template <class T>
concept random_variable = is_random_variable<std::remove_cvref_t<T>>::value;

} // namespace detail

// A random variable of law L on a space Ω: a new independent factor of Ω.
template <class L>
class variable {
    static_assert(probability_law<L>, "a variable has a law: lever::probability::probability_law");
    static_assert(detail::law_access::approximately_drawable<L, generators::philox4x64>,
                  "this law has no draw (a law over an exact field with real values: not yet, design/decisions.md S23)");

public:
    using law_type = L;
    using value_type = typename L::value_type;

    constexpr variable(space& omega, L distribution)
        : law_(static_cast<L&&>(distribution)), identity_(omega.new_identity()), space_(&omega) {}

    // The law of X, P ∘ X⁻¹.
    constexpr L const& law() const noexcept { return law_; }
    // Its identity in its space: the order of its creation.
    constexpr std::uint64_t identity() const noexcept { return identity_; }
    constexpr space const* of() const noexcept { return space_; }

    // X(ω): drawn exactly; X(ω, lever::approximate): by the law's approximate algorithm, or exactly.
    constexpr value_type operator()(outcome const& w) const
        requires detail::law_access::drawable<L, generators::philox4x64>
    {
        LEVER_PRE(w.of() == space_);
        auto stream = w.stream(identity_);
        return detail::law_access::draw(law_, stream);
    }
    constexpr value_type operator()(outcome const& w, approximate_t) const {
        LEVER_PRE(w.of() == space_);
        auto stream = w.stream(identity_);
        return detail::law_access::draw(law_, stream, approximate);
    }
    // A law without an exact draw is drawn only when asked with lever::approximate (S27).
    template <class W, class this_law_has_no_exact_draw_ask_for_lever_approximate = void>
        requires(std::is_same_v<std::remove_cvref_t<W>, outcome> &&
                 !detail::law_access::drawable<L, generators::philox4x64>)
    value_type operator()(W const&) const = delete;

    // X at a new outcome of g: X(outcome(Ω, g)), two words of g.
    template <random::source G>
        requires detail::law_access::drawable<L, generators::philox4x64>
    constexpr value_type operator()(G&& g) const {
        return (*this)(outcome(*space_, g));
    }
    template <random::source G>
    constexpr value_type operator()(G&& g, approximate_t) const {
        return (*this)(outcome(*space_, g), approximate);
    }
    template <random::source G, class this_law_has_no_exact_draw_ask_for_lever_approximate = void>
        requires(!detail::law_access::drawable<L, generators::philox4x64>)
    value_type operator()(G&&) const = delete;

    // The same map Ω → E: the same space and the same identity (then the same law).
    friend constexpr bool operator==(variable const& a, variable const& b) noexcept {
        return a.space_ == b.space_ && a.identity_ == b.identity_;
    }

private:
    L law_;
    std::uint64_t identity_;
    space const* space_;
};

template <class L>
variable(space&, L) -> variable<L>;

template <class L>
struct detail::is_random_variable<variable<L>> : std::true_type {};

namespace detail {
namespace fpa = floating_point_arithmetic;

// The operations of expressions.
struct op_plus {
    template <class T>
    static constexpr T apply(T a, T b) {
        if constexpr (std::integral<T>) {
            LEVER_PRE(b >= 0 ? a <= largest_of<T>() - b : a >= smallest_of<T>() - b);
        }
        return static_cast<T>(a + b);
    }
    template <class T>
    static constexpr T largest_of() noexcept {
        return static_cast<T>(~static_cast<std::make_unsigned_t<T>>(0) >> 1);
    }
    template <class T>
    static constexpr T smallest_of() noexcept {
        return static_cast<T>(-largest_of<T>() - 1);
    }
};

struct op_minus {
    template <class T>
    static constexpr T apply(T a, T b) {
        if constexpr (std::integral<T>) {
            LEVER_PRE(b >= 0 ? a >= op_plus::smallest_of<T>() + b : a <= op_plus::largest_of<T>() + b);
        }
        return static_cast<T>(a - b);
    }
};

struct op_times {
    template <class T>
    static constexpr T apply(T a, T b) {
        if constexpr (std::integral<T>) {
            // |a b| ≤ max, and not min · (−1).
            LEVER_PRE(product_fits(a, b));
            return static_cast<T>(a * b);
        } else {
            return fpa::detail::unfused_mul(a, b);
        }
    }
    template <class T>
    static constexpr bool product_fits(T a, T b) noexcept {
        using U = std::make_unsigned_t<T>;
        if (a == 0 || b == 0) {
            return true;
        }
        U const ua = a < 0 ? static_cast<U>(U(0) - static_cast<U>(a)) : static_cast<U>(a);
        U const ub = b < 0 ? static_cast<U>(U(0) - static_cast<U>(b)) : static_cast<U>(b);
        auto const limit = static_cast<U>(static_cast<U>(op_plus::largest_of<T>()) + static_cast<U>((a < 0) != (b < 0) ? 1 : 0));
        return ua <= static_cast<U>(limit / ub);
    }
};

struct op_divides {
    template <class T>
    static constexpr T apply(T a, T b) {
        return a / b;
    }
};

struct op_negate {
    template <class T>
    static constexpr T apply(T a) {
        if constexpr (std::integral<T>) {
            LEVER_PRE(a != op_plus::smallest_of<T>());
        }
        return static_cast<T>(-a);
    }
};

// Comparisons: an event, a variable whose values are truth values (design/decisions.md S48).
#define LEVER_PROBABILITY_COMPARISON(name, op)                                                          \
    struct name {                                                                                        \
        template <class T>                                                                               \
        static constexpr bool apply(T a, T b) {                                                          \
            return a op b;                                                                               \
        }                                                                                                \
    };
LEVER_PROBABILITY_COMPARISON(op_less, <)
LEVER_PROBABILITY_COMPARISON(op_less_equal, <=)
LEVER_PROBABILITY_COMPARISON(op_greater, >)
LEVER_PROBABILITY_COMPARISON(op_greater_equal, >=)
LEVER_PROBABILITY_COMPARISON(op_equal, ==)     // the events of lever::equal and lever::not_equal
LEVER_PROBABILITY_COMPARISON(op_not_equal, !=) // (<lever/notions/probability/functions.hpp>)
#undef LEVER_PROBABILITY_COMPARISON

// The operations of events: A ∩ B, A ∪ B, the complement.
struct op_and {
    static constexpr bool apply(bool a, bool b) noexcept { return a && b; }
};
struct op_or {
    static constexpr bool apply(bool a, bool b) noexcept { return a || b; }
};
struct op_not {
    static constexpr bool apply(bool a) noexcept { return !a; }
};

// static_cast<T> of the value (lever::cast<T>(X)).
template <class T>
struct op_cast {
    template <class V>
    static constexpr T apply(V v) {
        return static_cast<T>(v);
    }
};

// A function F of the library applied to the value (lever::exp(X)), or of two values.
template <class F>
struct op_call {
    template <class... V>
    static constexpr auto apply(V... v) {
        return F{}(v...);
    }
};

// A constant of an expression.
template <class T>
struct constant {
    using value_type = T;
    T value;

    constexpr T operator()(outcome const&) const noexcept { return value; }
    constexpr T operator()(outcome const&, approximate_t) const noexcept { return value; }
};

template <class Op, class A, class B = void>
class expression;

template <class Op, class A, class B>
class expression {
public:
    using value_type = decltype(Op::apply(std::declval<typename A::value_type>(), std::declval<typename B::value_type>()));

    constexpr expression(A a, B b, space const* omega) : a_(static_cast<A&&>(a)), b_(static_cast<B&&>(b)), space_(omega) {}

    constexpr value_type operator()(outcome const& w) const
        requires requires(A const& a, B const& b) { a(w); b(w); }
    {
        LEVER_PRE(w.of() == space_);
        return Op::apply(a_(w), b_(w));
    }
    constexpr value_type operator()(outcome const& w, approximate_t) const {
        LEVER_PRE(w.of() == space_);
        return Op::apply(a_(w, approximate), b_(w, approximate));
    }
    template <random::source G>
        requires requires(expression const& e, outcome const& w) { e(w); }
    constexpr value_type operator()(G&& g) const {
        return (*this)(outcome(*space_, g));
    }
    template <random::source G>
    constexpr value_type operator()(G&& g, approximate_t) const {
        return (*this)(outcome(*space_, g), approximate);
    }
    constexpr space const* of() const noexcept { return space_; }

private:
    A a_;
    B b_;
    space const* space_;
};

template <class Op, class A>
class expression<Op, A, void> {
public:
    using value_type = decltype(Op::apply(std::declval<typename A::value_type>()));

    constexpr expression(A a, space const* omega) : a_(static_cast<A&&>(a)), space_(omega) {}

    constexpr value_type operator()(outcome const& w) const
        requires requires(A const& a) { a(w); }
    {
        LEVER_PRE(w.of() == space_);
        return Op::apply(a_(w));
    }
    constexpr value_type operator()(outcome const& w, approximate_t) const {
        LEVER_PRE(w.of() == space_);
        return Op::apply(a_(w, approximate));
    }
    template <random::source G>
        requires requires(expression const& e, outcome const& w) { e(w); }
    constexpr value_type operator()(G&& g) const {
        return (*this)(outcome(*space_, g));
    }
    template <random::source G>
    constexpr value_type operator()(G&& g, approximate_t) const {
        return (*this)(outcome(*space_, g), approximate);
    }
    constexpr space const* of() const noexcept { return space_; }

private:
    A a_;
    space const* space_;
};

template <class Op, class A, class B>
struct is_random_variable<expression<Op, A, B>> : std::true_type {};

// The value types an expression computes in: machine integers and floating-point types.
template <class T>
concept expression_value = (std::integral<T> && std::is_signed_v<T>) || std::floating_point<T>;

template <class X, class Y>
concept same_values = random_variable<X> && random_variable<Y> &&
                      std::same_as<typename std::remove_cvref_t<X>::value_type, typename std::remove_cvref_t<Y>::value_type> &&
                      expression_value<typename std::remove_cvref_t<X>::value_type>;

// A constant for an expression of value type T: an integer for an integer T, a floating-point value
// of at most T's width or an integer for a floating-point T; its value must be one of T (narrow
// contract: 2 * X for X of std::int64_t, 0.5 * X and 2 * X for X of double).
template <class C, class T>
concept constant_of = expression_value<T> && std::is_arithmetic_v<C> && !std::same_as<C, bool> &&
                      (std::integral<C> || (std::floating_point<T> && sizeof(C) <= sizeof(T)));

template <class X, class C>
concept constant_for = random_variable<X> && constant_of<std::remove_cvref_t<C>, typename std::remove_cvref_t<X>::value_type>;

template <class T, class C>
constexpr T constant_value(C c) {
    if constexpr (std::integral<T> && std::integral<C>) {
        LEVER_PRE(std::cmp_greater_equal(c, op_plus::smallest_of<T>()) && std::cmp_less_equal(c, op_plus::largest_of<T>()));
    } else if constexpr (std::integral<C>) { // |c| ≤ 2^p, p the precision of T: exact in T
        constexpr auto limit = std::uintmax_t{1} << std::numeric_limits<T>::digits;
        LEVER_PRE(std::cmp_less_equal(c, limit) && std::cmp_greater_equal(c, -static_cast<std::intmax_t>(limit)));
    }
    return static_cast<T>(c);
}

template <class Op, class X, class Y>
constexpr auto combine(X const& x, Y const& y) {
    LEVER_PRE(x.of() == y.of());
    return expression<Op, X, Y>(x, y, x.of());
}

template <class Op, class X, class C>
constexpr auto with_constant(X const& x, C c) {
    using T = typename X::value_type;
    return expression<Op, X, constant<T>>(x, constant<T>{constant_value<T>(c)}, x.of());
}

template <class Op, class C, class X>
constexpr auto constant_with(C c, X const& x) {
    using T = typename X::value_type;
    return expression<Op, constant<T>, X>(constant<T>{constant_value<T>(c)}, x, x.of());
}

} // namespace detail

// Expressions of random variables of one space and one value type.
template <class X, class Y>
    requires detail::same_values<X, Y>
constexpr auto operator+(X const& x, Y const& y) {
    return detail::combine<detail::op_plus>(x, y);
}
template <class X, class Y>
    requires detail::same_values<X, Y>
constexpr auto operator-(X const& x, Y const& y) {
    return detail::combine<detail::op_minus>(x, y);
}
template <class X, class Y>
    requires detail::same_values<X, Y>
constexpr auto operator*(X const& x, Y const& y) {
    return detail::combine<detail::op_times>(x, y);
}
template <class X, class Y>
    requires detail::same_values<X, Y> && std::floating_point<typename X::value_type>
constexpr auto operator/(X const& x, Y const& y) {
    return detail::combine<detail::op_divides>(x, y);
}
template <class X>
    requires detail::random_variable<X> && detail::expression_value<typename X::value_type>
constexpr auto operator-(X const& x) {
    return detail::expression<detail::op_negate, X>(x, x.of());
}

// With a constant of the value type, on either side.
template <class X, class C>
    requires detail::constant_for<X, C>
constexpr auto operator+(X const& x, C c) {
    return detail::with_constant<detail::op_plus>(x, c);
}
template <class C, class X>
    requires detail::constant_for<X, C>
constexpr auto operator+(C c, X const& x) {
    return detail::constant_with<detail::op_plus>(c, x);
}
template <class X, class C>
    requires detail::constant_for<X, C>
constexpr auto operator-(X const& x, C c) {
    return detail::with_constant<detail::op_minus>(x, c);
}
template <class C, class X>
    requires detail::constant_for<X, C>
constexpr auto operator-(C c, X const& x) {
    return detail::constant_with<detail::op_minus>(c, x);
}
template <class X, class C>
    requires detail::constant_for<X, C>
constexpr auto operator*(X const& x, C c) {
    return detail::with_constant<detail::op_times>(x, c);
}
template <class C, class X>
    requires detail::constant_for<X, C>
constexpr auto operator*(C c, X const& x) {
    return detail::constant_with<detail::op_times>(c, x);
}
template <class X, class C>
    requires detail::constant_for<X, C> && std::floating_point<C>
constexpr auto operator/(X const& x, C c) {
    return detail::with_constant<detail::op_divides>(x, c);
}
template <class C, class X>
    requires detail::constant_for<X, C> && std::floating_point<C>
constexpr auto operator/(C c, X const& x) {
    return detail::constant_with<detail::op_divides>(c, x);
}

// Comparisons give events (design/decisions.md S48): X > 0 is the event {ω : X(ω) > 0}, a variable of
// truth values. `==` stays the identity of two variables (the same map), as `==` of two arrays is their
// equality; the events {X = Y} and {X ≠ Y} are named, lever::equal and lever::not_equal.
#define LEVER_PROBABILITY_COMPARE(symbol, op)                                                            \
    template <class X, class Y>                                                                          \
        requires detail::same_values<X, Y>                                                               \
    constexpr auto operator symbol(X const& x, Y const& y) {                                             \
        return detail::combine<detail::op>(x, y);                                                        \
    }                                                                                                    \
    template <class X, class C>                                                                          \
        requires detail::constant_for<X, C>                                                              \
    constexpr auto operator symbol(X const& x, C c) {                                                    \
        return detail::with_constant<detail::op>(x, c);                                                  \
    }                                                                                                    \
    template <class C, class X>                                                                          \
        requires detail::constant_for<X, C>                                                              \
    constexpr auto operator symbol(C c, X const& x) {                                                    \
        return detail::constant_with<detail::op>(c, x);                                                  \
    }
LEVER_PROBABILITY_COMPARE(<, op_less)
LEVER_PROBABILITY_COMPARE(<=, op_less_equal)
LEVER_PROBABILITY_COMPARE(>, op_greater)
LEVER_PROBABILITY_COMPARE(>=, op_greater_equal)
#undef LEVER_PROBABILITY_COMPARE

namespace detail {

template <class A>
concept event = random_variable<A> && std::same_as<typename std::remove_cvref_t<A>::value_type, bool>;

} // namespace detail

// The intersection, the union and the complement of events of one space.
template <class A, class B>
    requires detail::event<A> && detail::event<B>
constexpr auto operator&&(A const& a, B const& b) {
    return detail::combine<detail::op_and>(a, b);
}
template <class A, class B>
    requires detail::event<A> && detail::event<B>
constexpr auto operator||(A const& a, B const& b) {
    return detail::combine<detail::op_or>(a, b);
}
template <class A>
    requires detail::event<A>
constexpr auto operator!(A const& a) {
    return detail::expression<detail::op_not, A>(a, a.of());
}

// The mean of X estimated by Monte Carlo over n outcomes of g: the outcomes g.substream(0), …,
// g.substream(n − 1) (charter R1, R2: the same bits in any order, on any number of threads), their
// values summed exactly and rounded once, then divided by n. An estimate, asked for with
// lever::approximate (S27); for an event A, mean(A, …) estimates P(A). Its error is statistical:
// O(σ / √n). Narrow contract: n > 0. Cost: n evaluations of X.
template <class X, class G>
    requires detail::random_variable<X> && (std::floating_point<typename X::value_type> ||
                                             std::integral<typename X::value_type>)
double mean(X const& x, G const& g, std::uint64_t n, approximate_t) {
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

} // namespace lever::probability

LEVER_FPA_PROTECTED_END
