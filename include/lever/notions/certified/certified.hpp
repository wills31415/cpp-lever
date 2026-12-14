// lever::certified<F>: a real number known by a certified enclosure [lower, upper] of binary
// floating-point numbers F (float or double), closed (charter §4.6) and guaranteed "certified"
// (charter §2.2): every operation returns an enclosure that contains the exact result of the
// operation on every real number of its operands' enclosures. Bounds are rounded outward with the
// directed rounding of floating_point_arithmetic, never through the processor's rounding mode: the same bits everywhere
// (charter R3), in constant evaluation too.
//
//     using lever::certified;
//     certified<double> const x = 2, third = lever::rational(1, 3);   // exact values
//     auto const z = sqrt(x) * third + 1/10_q;     // 1/10_q: its tightest enclosure
//     z.lower(); z.upper();                        // the number lies between them
//     z.midpoint();                                // an approximate value
//     static_cast<double>(z);                      // its correct rounding, or lever::undecidable
//     z < 1;                                       // lever::tribool: true, false or undecided
//
// Birth: from an exact value only (charter §2.1: no result claims more than its guarantee):
// machine integers, lever::integer, lever::rational and the compile-time lever::ratio implicitly
// (their tightest enclosure: a point when the value is a floating-point number of F, otherwise the
// two neighbours around it); a float or a double explicitly (the point, or its tightest enclosure
// in a narrower F); or from a computation. Never from bounds given by the caller: a pair of
// numbers is no proof that they enclose anything. A floating-point value never mixes in an
// operation (0.1 is not 1/10): refused at compile time; certified<double>(0.1) says which number is
// meant. certified<float> converts implicitly to certified<double> (exactly), the converse is
// explicit (rounded outward).
//
// Guarantee and cost of each operation (O(1) floating-point operations unless stated):
//
//     + − × ÷        the tightest enclosure of the exact image of the operands' enclosures (each
//                    bound rounded once, outward)
//     sqrt, abs, min, max   likewise
//     < <= > >= == !=       lever::tribool: true or false when the enclosures decide it, otherwise
//                    undecided; against an exact value (integer, rational, ratio), the bounds are
//                    compared exactly (O(size of the rational) for a rational)
//     static_cast<F>(x)     the correct rounding (to nearest, ties to even) of the number when every
//                    point of the enclosure rounds to the same value, otherwise lever::undecidable
//     lower(), upper()      the bounds; midpoint() an approximate value inside them; width() an
//                    upper bound of upper − lower
//     construction from an integer beyond 2^p or a rational: O(size of the value) (exact
//                    comparison with lever::rational)
//
// Domains (charter §4.4 case 3 and §2.1): an operation whose argument's enclosure lies entirely
// outside its domain throws lever::outside_domain (1/[0, 0], sqrt of [−2, −1]); an enclosure that
// straddles the edge of the domain throws lever::undecidable (1/[−1, 1], sqrt of [−1, 4]): the
// number may or may not be in the domain, and nothing is assumed. The hypothesis is written by the
// caller when it is known: sqrt(max(x, 0)).
//
// Exceptional values: none. The bounds are never NaN; after an overflow a bound may be infinite
// (lower() = −∞ or upper() = +∞: the number is finite, only unbounded on that side), never both on
// the same side; zero bounds are +0.
//
// Dependency is not tracked: each operation encloses its result for every pair of numbers of its
// operands' enclosures, independently. x − x contains 0 without being the point 0, and x · x of
// [−1, 1] is [−1, 1], not [0, 1]. Hence certified<F> does not adhere to the field structure, and its
// equality is three-valued (design/decisions.md S14).
//
// Charter §4.1: a protected region (lever/notions/floating_point_arithmetic/environment.hpp), and every operation that computes
// refuses to run in an environment that flushes subnormals to zero.
#pragma once

#include <lever/notions/core/contract.hpp>
#include <lever/notions/core/outside_domain.hpp>
#include <lever/notions/core/reducers.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>
#include <lever/notions/floating_point_arithmetic/rounding.hpp>
#include <lever/notions/integer/integer.hpp>
#include <lever/notions/logic/tribool.hpp>
#include <lever/notions/logic/undecidable.hpp>
#include <lever/notions/numbers/constants.hpp>
#include <lever/notions/rational/ratio.hpp>
#include <lever/notions/rational/rational.hpp>

#include <compare>
#include <concepts>
#include <limits>
#include <stdexcept> // lever::outside_domain (charter §4.4, case 3); already paid by lever::rational
#include <type_traits>

LEVER_FPA_PROTECTED_BEGIN

namespace lever {

template <floating_point_arithmetic::binary_format F>
class certified;

namespace detail {
namespace fpa = floating_point_arithmetic;

// The exact real numbers that enter certified arithmetic: machine integers, lever::integer,
// lever::rational and the compile-time lever::ratio.
template <class T>
concept exact_real = machine_integer<T> || std::same_as<T, integer> || std::same_as<T, rational> ||
                     std::same_as<T, ratio>;

// The access of the library to the bounds of a certified number: for the functions of other
// libraries that compute an enclosure (the elementary functions), and for the tests. Not for users:
// a certified number is born from an exact value or from a computation (design/decisions.md S14).
struct certified_access {
    // [low, high], computed: low ≤ high, neither is NaN, low < +∞ and high > −∞ (narrow contract,
    // LEVER_PRE).
    template <fpa::binary_format F>
    static constexpr certified<F> from_bounds(F low, F high);
};

// Whether [low, high] is a valid enclosure (see certified_access::from_bounds).
template <class F>
constexpr bool valid_enclosure(F low, F high) noexcept {
    constexpr F infinity = std::numeric_limits<F>::infinity();
    return !fpa::detail::is_nan(low) && !fpa::detail::is_nan(high) && low <= high && low != infinity &&
           high != -infinity;
}

// x rounded to the narrower format F in direction D, the overflow handled before the conversion
// that C++ leaves undefined beyond the range of F.
template <fpa::binary_format F, fpa::binary_format G, class D>
constexpr F narrow(G x, D direction) noexcept {
    constexpr G largest = static_cast<G>(std::numeric_limits<F>::max());
    constexpr F infinity = std::numeric_limits<F>::infinity();
    if (fpa::detail::is_finite(x) && x > largest) {
        return std::is_same_v<D, fpa::toward_positive_t> ? infinity : std::numeric_limits<F>::max();
    }
    if (fpa::detail::is_finite(x) && x < -largest) {
        return std::is_same_v<D, fpa::toward_negative_t> ? -infinity : -std::numeric_limits<F>::max();
    }
    return fpa::round<F>(x, direction);
}

// x rounded to nearest in G, ±∞ beyond the largest finite value (IEEE 754 overflow), without the
// conversion that C++ leaves undefined beyond the range of G.
template <fpa::binary_format G, fpa::binary_format F>
constexpr G nearest(F x) noexcept {
    if constexpr (std::numeric_limits<G>::digits >= std::numeric_limits<F>::digits) {
        return static_cast<G>(x); // exact
    } else {
        // At and beyond max + ulp/2 (0x1.ffffffp127, a tie: max is odd), binary32 overflows.
        constexpr F overflow = static_cast<F>(std::numeric_limits<G>::max()) +
                               static_cast<F>(fpa::detail::ulp_of(std::numeric_limits<G>::max())) / 2;
        if (x >= overflow) {
            return std::numeric_limits<G>::infinity();
        }
        if (x <= -overflow) {
            return -std::numeric_limits<G>::infinity();
        }
        return static_cast<G>(x);
    }
}

// a · b rounded down and up, with 0 · ∞ = 0: an infinite bound is not reached, so a zero factor
// makes the product zero (IEEE 1788).
template <class F>
constexpr F multiply_down(F a, F b) noexcept {
    return fpa::detail::is_zero(a) || fpa::detail::is_zero(b) ? F(0) : fpa::multiply(a, b, fpa::toward_negative);
}

template <class F>
constexpr F multiply_up(F a, F b) noexcept {
    return fpa::detail::is_zero(a) || fpa::detail::is_zero(b) ? F(0) : fpa::multiply(a, b, fpa::toward_positive);
}

template <class F>
constexpr F smaller(F a, F b) noexcept {
    return b < a ? b : a;
}

template <class F>
constexpr F larger(F a, F b) noexcept {
    return a < b ? b : a;
}

// The sign of v − q, v a bound (±∞ included) and q exact.
template <class F>
constexpr int compare_exactly(F v, rational const& q) {
    if (!fpa::detail::is_finite(v)) {
        return fpa::detail::sign_bit(v) ? -1 : 1;
    }
    auto const order = rational(v) <=> q;
    return order < 0 ? -1 : order > 0 ? 1 : 0;
}

template <class E>
constexpr rational as_rational(E const& e) {
    return rational(e);
}

} // namespace detail

template <floating_point_arithmetic::binary_format F>
class certified {
public:
    // The protocol of enclosures (<lever/notions/core/enclosure.hpp>, design/decisions.md S53): the functions of
    // lever/elementary_functions build their results through the library's access, never from a user's bounds.
    using lever_enclosure_bounds = F;
    using lever_enclosure_access = detail::certified_access;
    using value_type = F;

    // The point 0.
    constexpr certified() noexcept = default;

    // A machine integer (ℤ ⊂ ℝ): the point when it is a floating-point number of F (|n| ≤ 2^p, or
    // beyond), otherwise its tightest enclosure.
    template <detail::machine_integer I>
    constexpr certified(I n) { // implicit
        floating_point_arithmetic::detail::require_subnormals();
        using U = std::make_unsigned_t<I>;
        U magnitude = static_cast<U>(n);
        if constexpr (std::is_signed_v<I>) {
            if (n < 0) {
                magnitude = static_cast<U>(U(0) - magnitude);
            }
        }
        bool small = true;
        if constexpr (std::numeric_limits<U>::digits > std::numeric_limits<F>::digits) {
            small = magnitude <= (U(1) << std::numeric_limits<F>::digits);
        }
        if (small) {
            lower_ = upper_ = static_cast<F>(n); // exact
        } else {
            *this = certified(rational(n));
        }
    }

    // An integer: its tightest enclosure (a point when it is a floating-point number of F).
    constexpr certified(integer const& n) : certified(rational(n)) {} // implicit

    // A compile-time ratio (1/10_q): its tightest enclosure.
    constexpr certified(ratio r) : certified(rational(r)) {} // implicit

    // A rational: its tightest enclosure, [q, q] when q is a floating-point number of F, otherwise the
    // two neighbours of F around it; beyond the largest finite value, [max, +∞] (or [−∞, −max]).
    constexpr certified(rational const& q) { // implicit
        floating_point_arithmetic::detail::require_subnormals();
        F const r = static_cast<F>(q); // correctly rounded, ±∞ beyond the range
        if (!floating_point_arithmetic::detail::is_finite(r)) {
            lower_ = sign(q) > 0 ? std::numeric_limits<F>::max() : -std::numeric_limits<F>::infinity();
            upper_ = sign(q) > 0 ? std::numeric_limits<F>::infinity() : -std::numeric_limits<F>::max();
            return;
        }
        int const gap = -detail::compare_exactly(r, q); // the sign of q − r
        lower_ = clean(gap < 0 ? floating_point_arithmetic::detail::next_down(r) : r);
        upper_ = clean(gap > 0 ? floating_point_arithmetic::detail::next_up(r) : r);
    }

    // The exact value of a finite floating-point x: the point x, or in a narrower F its tightest
    // enclosure. ±∞ and NaN are not real numbers: lever::outside_domain.
    template <floating_point_arithmetic::binary_format G>
    constexpr explicit certified(G x) {
        floating_point_arithmetic::detail::require_subnormals();
        if (!floating_point_arithmetic::detail::is_finite(x)) {
            throw lever::outside_domain("lever::certified: infinities and NaN are not real numbers");
        }
        if constexpr (std::numeric_limits<G>::digits <= std::numeric_limits<F>::digits) {
            lower_ = upper_ = clean(static_cast<F>(x)); // exact
        } else {
            lower_ = clean(detail::narrow<F>(x, floating_point_arithmetic::toward_negative));
            upper_ = clean(detail::narrow<F>(x, floating_point_arithmetic::toward_positive));
        }
    }

    // A certified number of a narrower format: the same enclosure, exactly.
    template <floating_point_arithmetic::binary_format G>
        requires(std::numeric_limits<G>::digits < std::numeric_limits<F>::digits)
    constexpr certified(certified<G> const& x) noexcept // implicit
        : lower_(static_cast<F>(x.lower())), upper_(static_cast<F>(x.upper())) {}

    // A certified number of a wider format: its enclosure rounded outward.
    template <floating_point_arithmetic::binary_format G>
        requires(std::numeric_limits<G>::digits > std::numeric_limits<F>::digits)
    constexpr explicit certified(certified<G> const& x) noexcept
        : lower_(clean(detail::narrow<F>(x.lower(), floating_point_arithmetic::toward_negative))),
          upper_(clean(detail::narrow<F>(x.upper(), floating_point_arithmetic::toward_positive))) {}

    // The number lies in [lower(), upper()]; a bound may be infinite after an overflow.
    constexpr F lower() const noexcept { return lower_; }
    constexpr F upper() const noexcept { return upper_; }

    // An approximate value: a floating-point number of the enclosure near its middle (0 when both
    // bounds are infinite, ±the largest finite value for a half-line).
    constexpr F midpoint() const noexcept {
        floating_point_arithmetic::detail::require_subnormals();
        constexpr F infinity = std::numeric_limits<F>::infinity();
        constexpr F largest = std::numeric_limits<F>::max();
        if (lower_ == -infinity) {
            return upper_ == infinity ? F(0) : -largest;
        }
        if (upper_ == infinity) {
            return largest;
        }
        F const m = clean(lower_ / F(2) + upper_ / F(2)); // no overflow; within [lower, upper] once clamped
        return m < lower_ ? lower_ : upper_ < m ? upper_ : m;
    }

    // An upper bound of upper() − lower() (+∞ for an unbounded enclosure; 0 for a point).
    constexpr F width() const noexcept { return floating_point_arithmetic::subtract(upper_, lower_, floating_point_arithmetic::toward_positive); }

    // The correct rounding of the number in G (to nearest, ties to even, ±∞ beyond the range as
    // IEEE 754 overflow), when every point of the enclosure rounds to the same value; otherwise
    // lever::undecidable. A zero result is −0 only for a number certainly negative.
    template <floating_point_arithmetic::binary_format G>
    constexpr explicit operator G() const {
        floating_point_arithmetic::detail::require_subnormals();
        G const a = detail::nearest<G>(lower_);
        G const b = detail::nearest<G>(upper_);
        if (a != b) {
            throw undecidable();
        }
        if (floating_point_arithmetic::detail::is_zero(a)) {
            return upper_ < F(0) ? floating_point_arithmetic::detail::opaque(-G(0)) : floating_point_arithmetic::detail::opaque(G(0)); // opaque: see clean()
        }
        return a;
    }

    constexpr certified operator+() const noexcept { return *this; }
    constexpr certified operator-() const noexcept { return certified(computed, clean(-upper_), clean(-lower_)); }

    friend constexpr certified operator+(certified const& x, certified const& y) noexcept {
        return certified(computed, clean(floating_point_arithmetic::add(x.lower_, y.lower_, floating_point_arithmetic::toward_negative)),
                         clean(floating_point_arithmetic::add(x.upper_, y.upper_, floating_point_arithmetic::toward_positive)));
    }

    friend constexpr certified operator-(certified const& x, certified const& y) noexcept {
        return certified(computed, clean(floating_point_arithmetic::subtract(x.lower_, y.upper_, floating_point_arithmetic::toward_negative)),
                         clean(floating_point_arithmetic::subtract(x.upper_, y.lower_, floating_point_arithmetic::toward_positive)));
    }

    // The extremes of the products of the bounds.
    friend constexpr certified operator*(certified const& x, certified const& y) noexcept {
        using detail::larger;
        using detail::multiply_down;
        using detail::multiply_up;
        using detail::smaller;
        F const low = smaller(smaller(multiply_down(x.lower_, y.lower_), multiply_down(x.lower_, y.upper_)),
                              smaller(multiply_down(x.upper_, y.lower_), multiply_down(x.upper_, y.upper_)));
        F const high = larger(larger(multiply_up(x.lower_, y.lower_), multiply_up(x.lower_, y.upper_)),
                              larger(multiply_up(x.upper_, y.lower_), multiply_up(x.upper_, y.upper_)));
        return certified(computed, clean(low), clean(high));
    }

    // y certainly 0: lever::outside_domain; y possibly 0: lever::undecidable.
    friend constexpr certified operator/(certified const& x, certified const& y) {
        floating_point_arithmetic::detail::require_subnormals();
        if (floating_point_arithmetic::detail::is_zero(y.lower_) && floating_point_arithmetic::detail::is_zero(y.upper_)) {
            throw lever::outside_domain("lever::certified: division by zero");
        }
        if (y.lower_ <= F(0) && F(0) <= y.upper_) {
            throw undecidable();
        }
        if (y.upper_ < F(0)) {
            return (-x) / (-y);
        }
        // y > 0: the bounds by the signs of x's bounds; never ∞ / ∞ (y.lower_ is finite).
        F const low = x.lower_ >= F(0) ? floating_point_arithmetic::divide(x.lower_, y.upper_, floating_point_arithmetic::toward_negative)
                                       : floating_point_arithmetic::divide(x.lower_, y.lower_, floating_point_arithmetic::toward_negative);
        F const high = x.upper_ >= F(0) ? floating_point_arithmetic::divide(x.upper_, y.lower_, floating_point_arithmetic::toward_positive)
                                        : floating_point_arithmetic::divide(x.upper_, y.upper_, floating_point_arithmetic::toward_positive);
        return certified(computed, clean(low), clean(high));
    }

    constexpr certified& operator+=(certified const& y) noexcept { return *this = *this + y; }
    constexpr certified& operator-=(certified const& y) noexcept { return *this = *this - y; }
    constexpr certified& operator*=(certified const& y) noexcept { return *this = *this * y; }
    constexpr certified& operator/=(certified const& y) { return *this = *this / y; }

    // Comparisons of two certified numbers: decided when the enclosures are disjoint (or two equal
    // points, for ==), undecided otherwise.
    friend constexpr tribool operator<(certified const& x, certified const& y) noexcept {
        floating_point_arithmetic::detail::require_subnormals();
        if (x.upper_ < y.lower_) {
            return true;
        }
        if (y.upper_ <= x.lower_) {
            return false;
        }
        return undecided;
    }
    friend constexpr tribool operator>(certified const& x, certified const& y) noexcept { return y < x; }
    friend constexpr tribool operator<=(certified const& x, certified const& y) noexcept { return !(y < x); }
    friend constexpr tribool operator>=(certified const& x, certified const& y) noexcept { return !(x < y); }

    friend constexpr tribool operator==(certified const& x, certified const& y) noexcept {
        floating_point_arithmetic::detail::require_subnormals();
        if (x.upper_ < y.lower_ || y.upper_ < x.lower_) {
            return false;
        }
        if (x.lower_ == x.upper_ && y.lower_ == y.upper_) {
            return true; // two equal points
        }
        return undecided;
    }
    friend constexpr tribool operator!=(certified const& x, certified const& y) noexcept { return !(x == y); }

    // Comparisons with an exact value e: the bounds compared with e exactly (an enclosure that does not
    // contain e decides, even when it would not contain e's own enclosure).
    template <detail::exact_real E>
    friend constexpr tribool operator<(certified const& x, E const& e) {
        return less(x, detail::as_rational(e));
    }
    template <detail::exact_real E>
    friend constexpr tribool operator<(E const& e, certified const& x) {
        return greater(x, detail::as_rational(e));
    }
    template <detail::exact_real E>
    friend constexpr tribool operator>(certified const& x, E const& e) {
        return greater(x, detail::as_rational(e));
    }
    template <detail::exact_real E>
    friend constexpr tribool operator>(E const& e, certified const& x) {
        return less(x, detail::as_rational(e));
    }
    template <detail::exact_real E>
    friend constexpr tribool operator<=(certified const& x, E const& e) {
        return !greater(x, detail::as_rational(e));
    }
    template <detail::exact_real E>
    friend constexpr tribool operator<=(E const& e, certified const& x) {
        return !less(x, detail::as_rational(e));
    }
    template <detail::exact_real E>
    friend constexpr tribool operator>=(certified const& x, E const& e) {
        return !less(x, detail::as_rational(e));
    }
    template <detail::exact_real E>
    friend constexpr tribool operator>=(E const& e, certified const& x) {
        return !greater(x, detail::as_rational(e));
    }
    template <detail::exact_real E>
    friend constexpr tribool operator==(certified const& x, E const& e) {
        return equal(x, detail::as_rational(e));
    }
    template <detail::exact_real E>
    friend constexpr tribool operator==(E const& e, certified const& x) {
        return equal(x, detail::as_rational(e));
    }
    template <detail::exact_real E>
    friend constexpr tribool operator!=(certified const& x, E const& e) {
        return !equal(x, detail::as_rational(e));
    }
    template <detail::exact_real E>
    friend constexpr tribool operator!=(E const& e, certified const& x) {
        return !equal(x, detail::as_rational(e));
    }

    // A floating-point value never mixes with a certified number (0.1 is not 1/10, and a double
    // carries no enclosure): certified<double>(x) is the point x, 1/10_q the tenth. The name of the
    // parameter is the reason, printed by every compiler (design/decisions.md S6, S14).
#define LEVER_CERTIFIED_REFUSE_FLOATING(op)                                                                    \
    template <std::floating_point floating_point_values_do_not_mix_with_certified_numbers>                   \
    friend certified operator op(certified const&, floating_point_values_do_not_mix_with_certified_numbers) = \
        delete;                                                                                                \
    template <std::floating_point floating_point_values_do_not_mix_with_certified_numbers>                   \
    friend certified operator op(floating_point_values_do_not_mix_with_certified_numbers, certified const&) = \
        delete;                                                                                                \
    template <std::floating_point floating_point_values_do_not_mix_with_certified_numbers>                   \
    certified& operator op##=(floating_point_values_do_not_mix_with_certified_numbers) = delete;
    LEVER_CERTIFIED_REFUSE_FLOATING(+)
    LEVER_CERTIFIED_REFUSE_FLOATING(-)
    LEVER_CERTIFIED_REFUSE_FLOATING(*)
    LEVER_CERTIFIED_REFUSE_FLOATING(/)
#undef LEVER_CERTIFIED_REFUSE_FLOATING
#define LEVER_CERTIFIED_REFUSE_FLOATING(op)                                                                    \
    template <std::floating_point floating_point_values_do_not_mix_with_certified_numbers>                   \
    friend tribool operator op(certified const&, floating_point_values_do_not_mix_with_certified_numbers) =   \
        delete;                                                                                                \
    template <std::floating_point floating_point_values_do_not_mix_with_certified_numbers>                   \
    friend tribool operator op(floating_point_values_do_not_mix_with_certified_numbers, certified const&) = delete;
    LEVER_CERTIFIED_REFUSE_FLOATING(<)
    LEVER_CERTIFIED_REFUSE_FLOATING(>)
    LEVER_CERTIFIED_REFUSE_FLOATING(<=)
    LEVER_CERTIFIED_REFUSE_FLOATING(>=)
    LEVER_CERTIFIED_REFUSE_FLOATING(==)
    LEVER_CERTIFIED_REFUSE_FLOATING(!=)
#undef LEVER_CERTIFIED_REFUSE_FLOATING

private:
    friend struct detail::certified_access;

    // Bounds computed by this class: valid by construction.
    struct computed_t {};
    static constexpr computed_t computed{};
    constexpr certified(computed_t, F low, F high) noexcept : lower_(low), upper_(high) {}

    // A zero bound is +0 (−0 and +0 are the same real number). The +0 is opaque to the optimizer:
    // under Clang's -fno-signed-zeros, LLVM folds `x is zero ? +0 : x` into x even in a protected
    // region (measured with Apple Clang 21 at -O2: −0 stayed).
    static constexpr F clean(F x) noexcept { return floating_point_arithmetic::detail::is_zero(x) ? floating_point_arithmetic::detail::opaque(F(0)) : x; }

    // x < q, x > q and x = q for an exact q.
    static constexpr tribool less(certified const& x, rational const& q) {
        floating_point_arithmetic::detail::require_subnormals();
        if (detail::compare_exactly(x.upper_, q) < 0) {
            return true;
        }
        if (detail::compare_exactly(x.lower_, q) >= 0) {
            return false;
        }
        return undecided;
    }

    static constexpr tribool greater(certified const& x, rational const& q) {
        floating_point_arithmetic::detail::require_subnormals();
        if (detail::compare_exactly(x.lower_, q) > 0) {
            return true;
        }
        if (detail::compare_exactly(x.upper_, q) <= 0) {
            return false;
        }
        return undecided;
    }

    static constexpr tribool equal(certified const& x, rational const& q) {
        floating_point_arithmetic::detail::require_subnormals();
        int const below = detail::compare_exactly(x.lower_, q);
        int const above = detail::compare_exactly(x.upper_, q);
        if (below > 0 || above < 0) {
            return false;
        }
        if (below == 0 && above == 0) {
            return true;
        }
        return undecided;
    }

    F lower_ = 0;
    F upper_ = 0;
};

template <floating_point_arithmetic::binary_format F>
constexpr certified<F> detail::certified_access::from_bounds(F low, F high) {
    LEVER_PRE(valid_enclosure(low, high));
    return certified<F>(certified<F>::computed, certified<F>::clean(low), certified<F>::clean(high));
}

// √x. x certainly negative: lever::outside_domain; possibly negative: lever::undecidable.
template <floating_point_arithmetic::binary_format F>
constexpr certified<F> sqrt(certified<F> const& x) {
    floating_point_arithmetic::detail::require_subnormals();
    if (x.upper() < F(0)) {
        throw lever::outside_domain("lever::certified: the square root of a negative number");
    }
    if (x.lower() < F(0)) {
        throw undecidable();
    }
    return detail::certified_access::from_bounds(floating_point_arithmetic::sqrt(x.lower(), floating_point_arithmetic::toward_negative),
                                                 floating_point_arithmetic::sqrt(x.upper(), floating_point_arithmetic::toward_positive));
}

// |x|: exact on the bounds.
template <floating_point_arithmetic::binary_format F>
constexpr certified<F> abs(certified<F> const& x) noexcept {
    floating_point_arithmetic::detail::require_subnormals();
    if (x.lower() >= F(0)) {
        return x;
    }
    if (x.upper() <= F(0)) {
        return -x;
    }
    F const opposite = -x.lower();
    return detail::certified_access::from_bounds(F(0), opposite < x.upper() ? x.upper() : opposite);
}

} // namespace lever

// The least and the greatest of two numbers, exact on the bounds: lever::min and lever::max
// (<lever/notions/core/reducers.hpp>, design/decisions.md S28). With an exact value, its tightest enclosure:
// lever::max(x, 0) is how the caller states that x ≥ 0 (sqrt(lever::max(x, 0))).
namespace lever::detail::reducers {
namespace fpa = floating_point_arithmetic;

template <fpa::binary_format F>
constexpr certified<F> lever_reduce(min_kind, certified<F> const& x, certified<F> const& y) noexcept {
    fpa::detail::require_subnormals();
    return lever::detail::certified_access::from_bounds(lever::detail::smaller(x.lower(), y.lower()),
                                                        lever::detail::smaller(x.upper(), y.upper()));
}
template <fpa::binary_format F>
constexpr certified<F> lever_reduce(max_kind, certified<F> const& x, certified<F> const& y) noexcept {
    fpa::detail::require_subnormals();
    return lever::detail::certified_access::from_bounds(lever::detail::larger(x.lower(), y.lower()),
                                                        lever::detail::larger(x.upper(), y.upper()));
}
template <class Kind, fpa::binary_format F, lever::detail::exact_real E>
    requires(std::is_same_v<Kind, min_kind> || std::is_same_v<Kind, max_kind>)
constexpr certified<F> lever_reduce(Kind kind, certified<F> const& x, E const& e) {
    return lever_reduce(kind, x, certified<F>(e));
}
template <class Kind, fpa::binary_format F, lever::detail::exact_real E>
    requires(std::is_same_v<Kind, min_kind> || std::is_same_v<Kind, max_kind>)
constexpr certified<F> lever_reduce(Kind kind, E const& e, certified<F> const& x) {
    return lever_reduce(kind, certified<F>(e), x);
}

} // namespace lever::detail::reducers


// The named constants in certified numbers (lever::numbers, <lever/numbers>; design/decisions.md
// S53): the tightest enclosure, the correct rounding and its neighbour on the side of the exact value
// (irrational: never a floating-point number). Here, so that pi_v<certified<F>> works wherever the
// type is declared.
namespace lever::numbers::detail {
namespace fpa = floating_point_arithmetic;

template <class F>
constexpr certified<F> enclosure(table::entry const& c) {
    F r = 0;
    bool below = false; // r < the value
    if constexpr (std::same_as<F, double>) {
        r = c.binary64;
        below = c.binary64_below;
    } else {
        r = c.binary32;
        below = c.binary32_below;
    }
    return ::lever::detail::certified_access::from_bounds(below ? r : fpa::detail::next_down(r),
                                                          below ? fpa::detail::next_up(r) : r);
}

} // namespace lever::numbers::detail

namespace lever::numbers {

#define LEVER_CERTIFIED_CONSTANT(name)                                                                         \
    template <floating_point_arithmetic::binary_format F>                                                                          \
    inline constexpr certified<F> name##_v<certified<F>> = detail::enclosure<F>(detail::table::name);
LEVER_CERTIFIED_CONSTANT(e)
LEVER_CERTIFIED_CONSTANT(log2e)
LEVER_CERTIFIED_CONSTANT(log10e)
LEVER_CERTIFIED_CONSTANT(pi)
LEVER_CERTIFIED_CONSTANT(inv_pi)
LEVER_CERTIFIED_CONSTANT(inv_sqrtpi)
LEVER_CERTIFIED_CONSTANT(ln2)
LEVER_CERTIFIED_CONSTANT(ln10)
LEVER_CERTIFIED_CONSTANT(sqrt2)
LEVER_CERTIFIED_CONSTANT(sqrt3)
LEVER_CERTIFIED_CONSTANT(inv_sqrt3)
LEVER_CERTIFIED_CONSTANT(phi)
#undef LEVER_CERTIFIED_CONSTANT

} // namespace lever::numbers

LEVER_FPA_PROTECTED_END
