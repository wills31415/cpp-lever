// lever::sets::interval<T>: an interval of the line, {x : a ≤ x ≤ b} with each bound included,
// excluded or infinite; T is the type of the bounds. The points are the integers when T is a type of
// integers (sets::discrete_order<T>: the machine integers, lever::integer), the real numbers
// otherwise (rational or floating-point bounds: a bound denotes its exact value, so
// interval<double>(0, 0.1) is [0, x] for x the double nearest 1/10, a set of real numbers).
//
//     namespace sets = lever::sets;
//     sets::interval<double> const unit(0, 1);                  // [0, 1]
//     sets::interval<double>(sets::open(0), 1);                 // ]0, 1]
//     sets::interval<double>(0, sets::infinity);                // [0, +∞[: an infinite side is open
//     sets::interval<int>(sets::open(0), 3);                    // ]0, 3] = [1, 3] in ℤ
//     sets::interval<lever::rational>(3, 1).is_empty();         // a > b: the empty set
//     unit.contains(0.5);  unit.subset_of(other);  unit == other;
//     intersection(unit, other);  convex_hull(unit, other);     // the smallest interval containing both
//     difference(unit, other);                                  // I ∖ J: at most two intervals, disjoint
//
// Membership is honest (charter §1, §2.1): x ∈ I is decided by comparing x with the bounds, so its
// type is the type of those comparisons. For a double, an integer or a rational the answer is a
// bool; for a number whose comparisons may not be decided (lever::real, lever::certified<F>) it is a
// lever::tribool: interval<rational>(0, 1).contains(x) is undecided for a real x known only by
// balls straddling 1 (√2 · √2 / 2). A number type that does not mix with the bounds is refused at
// compile time (a double in an interval of rationals: convert it, exactly, with rational(x)).
//
// Bounds: their type T must have a decidable total order (std::totally_ordered: bool comparisons), so
// that emptiness, inclusion and equality are decided; real numbers as bounds wait for a notion of
// their own. A value converts to T implicitly, never from a floating-point type to an integer type or
// to a narrower floating-point type, and between machine numbers only when every value converts exactly
// (an int bound for interval<double>, not for interval<float>: write 0.0f). ±∞ of a
// floating-point type means an unbounded side, like sets::infinity; +∞ as a lower bound or −∞ as an
// upper bound give the empty set ({x : +∞ ≤ x} is empty). A NaN bound is a precondition violation.
//
// Normal form: in ℤ an excluded bound becomes the included neighbour (]0, 3] = [1, 3]) when T has it
// (]INT_MAX, +∞[ stays: a nonempty set of integers, none of them an int); an empty interval has no
// bounds. `==` is the equality of sets, `subset_of` the inclusion; both are decided.
// The default interval is the empty set, so the type is regular.
//
// The intervals are a semiring of sets (notions/sets/semiring.hpp; design/decisions.md S80): the
// intersection of two intervals is an interval, and their difference I ∖ J the union of at most two
// disjoint intervals — the points of I below J and those above —, a sets::finite_union.
//
// Contracts: the bounds are numbers (not NaN); lower() and upper() require a nonempty interval with a
// finite bound on that side, except for a floating-point T, where an unbounded side gives ∓∞. Every
// other function has a wide contract. Costs: O(1) comparisons and copies of T.
#pragma once

#include <lever/notions/core/contract.hpp>
#include <lever/notions/logic/tribool.hpp>
#include <lever/notions/core/detail/buffer.hpp>
#include <lever/notions/sets/discrete.hpp>
#include <lever/notions/sets/finite_union.hpp>
#include <lever/notions/sets/infinity.hpp>

#include <concepts>
#include <cstddef>
#include <type_traits>

namespace lever::sets {

// An excluded bound: sets::open(a).
template <class T>
struct open_bound {
    T value;
};

template <class T>
constexpr open_bound<T> open(T value) {
    return open_bound<T>{value};
}

// The types of bounds: a decidable total order on regular values (bool is no number).
template <class T>
concept interval_bound = std::same_as<T, std::remove_cvref_t<T>> && std::regular<T> && std::totally_ordered<T> &&
                         !std::same_as<T, bool>;

namespace detail {

// What the interval needs of <limits>, which costs 58 M instructions of compile time (GCC 14):
// +∞ of a floating-point type (the intrinsic of every compiler of the CI,
// which their <limits> use), the extremes of an integer type, the rank of a floating-point type.
template <std::floating_point F>
constexpr F floating_infinity() noexcept {
    if constexpr (std::same_as<F, float>) {
        return __builtin_huge_valf();
    } else {
        return static_cast<F>(__builtin_huge_val()); // +∞ converts exactly to long double
    }
}

// Neither a NaN nor ±∞.
template <std::floating_point F>
constexpr bool finite(F value) noexcept {
    return value == value && value != floating_infinity<F>() && value != -floating_infinity<F>();
}

template <std::integral I>
constexpr I largest() noexcept {
    using U = std::make_unsigned_t<I>;
    return std::is_signed_v<I> ? static_cast<I>(static_cast<U>(static_cast<U>(~U(0)) >> 1)) : static_cast<I>(~U(0));
}

template <std::integral I>
constexpr I smallest() noexcept {
    if constexpr (std::is_signed_v<I>) {
        return static_cast<I>(-largest<I>() - 1);
    } else {
        return I(0);
    }
}

template <class F>
inline constexpr int floating_rank = std::same_as<F, float> ? 1 : std::same_as<F, double> ? 2 : 3;

template <class A>
inline constexpr bool is_open_bound = false;
template <class U>
inline constexpr bool is_open_bound<open_bound<U>> = true;

// Significant binary digits: of an integer type, and of the significand of a floating-point type
// (53 for long double, the least among the platforms: binary64 on MSVC).
template <class I>
inline constexpr int integer_digits = static_cast<int>(sizeof(I) * 8) - (std::is_signed_v<I> ? 1 : 0);
template <class F>
inline constexpr int significand_digits = std::same_as<F, float> ? 24 : 53;

// A machine number that converts to the machine number T without changing its value, whatever the
// value: an integer into a wider integer type of the same signedness or a wider signed one (no
// narrowing), an integer into a floating-point type whose significand holds it (int into double, not
// into float), a floating-point value into a type at least as wide.
template <class A, class T>
inline constexpr bool exact_machine_conversion = [] {
    if constexpr (std::integral<A> && std::integral<T>) {
        return requires(A const& value) { T{value}; };
    } else if constexpr (std::integral<A> && std::floating_point<T>) {
        return integer_digits<A> <= significand_digits<T>;
    } else if constexpr (std::floating_point<A> && std::floating_point<T>) {
        return floating_rank<A> <= floating_rank<T>;
    } else {
        return false; // a floating-point value into an integer type
    }
}();

// A value that converts to the bound type T without changing it silently: between machine numbers,
// an exact conversion; otherwise an implicit one (an int into a rational); never a bool.
template <class A, class T>
concept bound_value =
    !std::same_as<std::remove_cvref_t<A>, bool> && std::convertible_to<A const&, T> &&
    (!std::is_arithmetic_v<std::remove_cvref_t<A>> || !std::is_arithmetic_v<T> ||
     exact_machine_conversion<std::remove_cvref_t<A>, T>);

// What the constructor takes for a bound: a value, sets::open(value), ±sets::infinity.
template <class A, class T>
struct bound_argument_trait : std::bool_constant<bound_value<A, T>> {};
template <class T>
struct bound_argument_trait<infinity_t, T> : std::true_type {};
template <class T>
struct bound_argument_trait<negative_infinity_t, T> : std::true_type {};
template <class U, class T>
struct bound_argument_trait<open_bound<U>, T> : bound_argument_trait<std::remove_cvref_t<U>, T> {};

template <class A, class T>
concept bound_argument = bound_argument_trait<std::remove_cvref_t<A>, T>::value;

// The type of x ∈ I for bounds of type T and an element of type U: what the comparisons of U with T
// give, a bool or a lever::tribool.
template <class T, class U>
using membership_t = decltype((std::declval<T const&>() <= std::declval<U const&>()) &&
                              (std::declval<U const&>() <= std::declval<T const&>()));

template <class T, class U>
concept member_of = requires(T const& bound, U const& element) {
    bound < element;
    bound <= element;
    element < bound;
    element <= bound;
    (bound <= element) && (element <= bound);
} && (std::same_as<membership_t<T, U>, bool> || std::same_as<membership_t<T, U>, tribool>);

// One side of an interval: its value, whether it is excluded, whether it is infinite (then open and
// without value).
template <class T>
struct side {
    T value{};
    bool open = false;
    bool infinite = false;
};

} // namespace detail

template <interval_bound T>
class interval {
public:
    using value_type = T;

    // The empty set.
    constexpr interval() = default;

    // {x : a ≤ x ≤ b}: each bound a value (included), sets::open(value) (excluded) or ±sets::infinity.
    template <class A, class B>
        requires detail::bound_argument<A, T> && detail::bound_argument<B, T>
    constexpr interval(A const& lower_bound, B const& upper_bound) {
        bool beyond = false; // a side beyond the line on the wrong side: the set is empty
        low_ = read(lower_bound, true, beyond);
        high_ = read(upper_bound, false, beyond);
        empty_ = beyond;
        normalize();
    }

    // The point {x}.
    constexpr explicit interval(T const& point) : interval(point, point) {}

    static constexpr interval empty() { return interval(); }
    // The whole line (ℤ for a discrete order).
    static constexpr interval entire() { return interval(-infinity, infinity); }

    constexpr bool is_empty() const noexcept { return empty_; }
    // The empty set is bounded.
    constexpr bool bounded_below() const noexcept { return empty_ || !low_.infinite; }
    constexpr bool bounded_above() const noexcept { return empty_ || !high_.infinite; }
    // An infinite side is open; so are the sides of the empty set.
    constexpr bool lower_is_open() const noexcept { return empty_ || low_.open; }
    constexpr bool upper_is_open() const noexcept { return empty_ || high_.open; }

    // The infimum and the supremum (whether they belong to the set: lower_is_open, upper_is_open). A
    // nonempty interval bounded on that side, or for a floating-point T, ∓∞ on an unbounded side.
    constexpr T lower() const { return bound_of(low_, false); }
    constexpr T upper() const { return bound_of(high_, true); }

    // x ∈ I: a bool, or a lever::tribool when the comparisons of x with the bounds may be undecided.
    // A NaN or an infinite floating-point value is no point of the line: never a member.
    template <class U>
        requires detail::member_of<T, U>
    constexpr detail::membership_t<T, U> contains(U const& element) const {
        using result = detail::membership_t<T, U>;
        if (empty_) {
            return result(false);
        }
        if constexpr (std::floating_point<U>) {
            if (!detail::finite(element)) {
                return result(false); // NaN and ±∞ are no points of the line
            }
        }
        result const above = low_.infinite ? result(true)
                             : low_.open   ? result(low_.value < element)
                                           : result(low_.value <= element);
        result const below = high_.infinite ? result(true)
                             : high_.open    ? result(element < high_.value)
                                             : result(element <= high_.value);
        return above && below;
    }

    // I ⊆ J.
    constexpr bool subset_of(interval const& other) const {
        return empty_ ||
               (!other.empty_ && !lower_admits_more(low_, other.low_) && !upper_admits_more(high_, other.high_));
    }

    // The equality of sets.
    friend constexpr bool operator==(interval const& first, interval const& second) {
        if (first.empty_ || second.empty_) {
            return first.empty_ == second.empty_;
        }
        return same_side(first.low_, second.low_) && same_side(first.high_, second.high_);
    }

    // I ∩ J, an interval.
    friend constexpr interval intersection(interval const& first, interval const& second) {
        if (first.empty_ || second.empty_) {
            return interval();
        }
        interval result;
        result.empty_ = false;
        result.low_ = lower_admits_more(first.low_, second.low_) ? second.low_ : first.low_;
        result.high_ = upper_admits_more(first.high_, second.high_) ? second.high_ : first.high_;
        result.normalize();
        return result;
    }

    // The smallest interval containing I and J (their union when they meet).
    friend constexpr interval convex_hull(interval const& first, interval const& second) {
        if (first.empty_) {
            return second;
        }
        if (second.empty_) {
            return first;
        }
        interval result;
        result.empty_ = false;
        result.low_ = lower_admits_more(first.low_, second.low_) ? first.low_ : second.low_;
        result.high_ = upper_admits_more(first.high_, second.high_) ? first.high_ : second.high_;
        return result;
    }

    // I ∖ J: the points of I below J and those above it — at most two intervals, disjoint.
    friend constexpr finite_union<interval> difference(interval const& first, interval const& second) {
        if (first.empty_ || second.empty_) {
            return finite_union<interval>(first);
        }
        lever::detail::buffer<interval> pieces(2);
        std::size_t kept = 0;
        if (!second.low_.infinite) { // below J: up to its lower bound, excluded when J includes it
            interval below = first;
            side end{second.low_.value, !second.low_.open, false}; // not const: GCC 14 refuses, in constant evaluation, a const aggregate whose member allocates
            if (upper_admits_more(below.high_, end)) {
                below.high_ = end;
            }
            below.normalize();
            if (!below.empty_) {
                pieces.data()[kept++] = below;
            }
        }
        if (!second.high_.infinite) { // above J: from its upper bound, excluded when J includes it
            interval above = first;
            side start{second.high_.value, !second.high_.open, false};
            if (lower_admits_more(above.low_, start)) {
                above.low_ = start;
            }
            above.normalize();
            if (!above.empty_) {
                pieces.data()[kept++] = above;
            }
        }
        return detail::union_access::of_disjoint(static_cast<lever::detail::buffer<interval>&&>(pieces), kept);
    }

    // The normal form of the pieces of a finite union of intervals (notions/sets/finite_union.hpp):
    // disjoint intervals put in increasing order, two that touch — whose union is an interval — made
    // one.
    friend constexpr void simplify(interval* pieces, std::size_t& kept) {
        for (std::size_t i = 1; i < kept; ++i) { // an insertion sort by the lower sides
            interval const held = pieces[i];
            std::size_t j = i;
            for (; j > 0 && lower_admits_more(held.low_, pieces[j - 1].low_); --j) pieces[j] = pieces[j - 1];
            pieces[j] = held;
        }
        std::size_t last = 0;
        for (std::size_t i = 1; i < kept; ++i) {
            interval const joined = convex_hull(pieces[last], pieces[i]);
            auto const between = difference(joined, pieces[last]);
            if (between.end() - between.begin() == 1 && *between.begin() == pieces[i]) {
                pieces[last] = joined; // nothing between the two: one interval
            } else {
                pieces[++last] = pieces[i];
            }
        }
        if (kept != 0) {
            kept = last + 1;
        }
    }

private:
    using side = detail::side<T>;

    template <class A>
    static constexpr side read(A const& argument, bool is_lower, bool& beyond) {
        using argument_type = std::remove_cvref_t<A>;
        if constexpr (std::same_as<argument_type, infinity_t>) {
            beyond = beyond || is_lower;
            return side{T{}, true, true};
        } else if constexpr (std::same_as<argument_type, negative_infinity_t>) {
            beyond = beyond || !is_lower;
            return side{T{}, true, true};
        } else if constexpr (detail::is_open_bound<argument_type>) {
            side result = read(argument.value, is_lower, beyond);
            result.open = true;
            return result;
        } else {
            T const value = static_cast<T>(argument);
            if constexpr (std::floating_point<T>) {
                LEVER_PRE(value == value); // a bound is a number, not a NaN
                if (value == detail::floating_infinity<T>() || value == -detail::floating_infinity<T>()) {
                    beyond = beyond || ((value > T(0)) == is_lower);
                    return side{T{}, true, true};
                }
            }
            return side{value, false, false};
        }
    }

    constexpr T bound_of(side const& which, bool is_upper) const {
        LEVER_PRE(!empty_);
        if constexpr (std::floating_point<T>) {
            if (which.infinite) {
                return is_upper ? detail::floating_infinity<T>() : -detail::floating_infinity<T>();
            }
        } else {
            LEVER_PRE(!which.infinite);
        }
        return which.value;
    }

    constexpr void make_empty() {
        empty_ = true;
        low_ = side{};
        high_ = side{};
    }

    // In ℤ, an excluded bound becomes the included neighbour when T has it; then the empty set.
    constexpr void normalize() {
        if (empty_) {
            make_empty();
            return;
        }
        if constexpr (discrete_order_v<T>) {
            if (!low_.infinite && low_.open && has_neighbour(low_.value, true)) {
                low_.value = static_cast<T>(low_.value + T(1));
                low_.open = false;
            }
            if (!high_.infinite && high_.open && has_neighbour(high_.value, false)) {
                high_.value = static_cast<T>(high_.value - T(1));
                high_.open = false;
            }
        }
        if (!low_.infinite && !high_.infinite) {
            bool const reversed = high_.value < low_.value;
            bool const degenerate = !(low_.value < high_.value) && (low_.open || high_.open); // ]a, a], [a, a[
            if (reversed || degenerate) {
                make_empty();
            }
        }
    }

    // In ℤ, whether value + 1 (above) or value − 1 (below) is a value of T.
    static constexpr bool has_neighbour(T const& value, bool above) {
        if constexpr (std::integral<T>) {
            return above ? value != detail::largest<T>() : value != detail::smallest<T>();
        } else {
            return true;
        }
    }

    static constexpr bool same_side(side const& first, side const& second) {
        if (first.infinite || second.infinite) {
            return first.infinite == second.infinite;
        }
        return first.open == second.open && first.value == second.value;
    }

    // As lower sides, `first` admits points that `second` excludes.
    static constexpr bool lower_admits_more(side const& first, side const& second) {
        if (second.infinite) {
            return false;
        }
        if (first.infinite || first.value < second.value) {
            return true;
        }
        return first.value == second.value && !first.open && second.open;
    }

    // As upper sides, `first` admits points that `second` excludes.
    static constexpr bool upper_admits_more(side const& first, side const& second) {
        if (second.infinite) {
            return false;
        }
        if (first.infinite || second.value < first.value) {
            return true;
        }
        return first.value == second.value && !first.open && second.open;
    }

    side low_{};
    side high_{};
    bool empty_ = true;
};

} // namespace lever::sets
