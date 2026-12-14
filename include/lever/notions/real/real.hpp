// lever::real: the computable real numbers, closed and exact (charter §4.6): no operation rounds. A
// real keeps the graph of its computation (shared, immutable nodes) and evaluates it on demand, as a
// ball that encloses its value, at increasing precision (64, 128, …, 16 384 bits). Reading it as a
// double is the correct rounding of the whole expression when it is decidable (Ziv's strategy on the
// whole graph: one rounding, at the end). Design: design/decisions.md S17.
//
//     using lever::real;
//     real const two = 2;
//     real const y = sqrt(two) * sqrt(two) - 2;   // nothing is computed: a graph
//     static_cast<double>(sqrt(two));             // the correct rounding of √2
//     lever::certified<double>(sqrt(two));        // its tightest enclosure, to compute fast afterwards
//     sqrt(two) < 3/2_q;                          // lever::tribool: decided (true)
//     y == 0;                                     // undecided: equality of reals is not decidable
//
// Decidability (Richardson, "Some undecidable problems involving elementary functions of a real
// variable", J. Symbolic Logic 33, 1968): the equality of two reals, and the correct rounding of a
// real whose exact value is the midpoint of two floating-point numbers, are not decidable in
// general. Here they are decided when the balls decide them: two exact graphs (integers, dyadic
// values, sums, differences, products, exact square roots) give exact balls, so their equalities
// and their midpoints are decided; otherwise a comparison of two equal reals stays undecided. At the
// precision ceiling a read throws lever::undecidable and a comparison returns lever::undecided. A
// read of a value that is exactly zero, or of a value whose sign is not decided but which rounds to
// zero, gives +0 (the sign of a zero is not decidable); −0 only for a value certainly negative.
//
// Guarantee "exact" (charter §2.2): every read is the correct rounding (to nearest, ties to even) of
// the exact value, or lever::undecidable; every comparison is true or false only when proven.
//
// Mixing: machine integers, lever::integer, lever::rational and the compile-time lever::ratio
// (1/10_q) convert implicitly and without loss (ℤ ⊂ ℚ ⊂ ℝ); a floating-point value never mixes in
// an operation or a comparison (refused at compile time: 0.1 is not 1/10); real(x) takes the exact
// value of a finite floating-point x. With a lever::certified<F>, the result is certified: the real
// is enclosed (its tightest enclosure) and the operation is the certified one.
//
// Domains (charter §4.4 case 3): a division by a real that is exactly zero (an exact ball, the
// point 0) and the square root of a real certainly negative throw lever::outside_domain when read; a
// divisor or an argument whose balls keep straddling the edge of the domain up to the ceiling make
// the read lever::undecidable (the number may or may not be in the domain, nothing is assumed).
//
// Costs: building a real costs one node (an allocation) per operation, nothing else. A read
// evaluates the graph at increasing levels until it decides, each node at most once per level (the
// balls are kept in a cache per level): + − × O(p) to O(p²) word operations at p bits, ÷ and √
// O(p²); a read decided at the first level costs a few microseconds (design/decisions.md S17).
// Reading equal reals (an undecided comparison) evaluates every level, up to 16 384 bits.
//
// Thread safety (design/decisions.md S17, decision 70 of the old library): as the standard
// library's types: concurrent const operations need no synchronization, even on reals that share
// nodes. Reference counts are atomic; each node's ball at a level is published once, atomically
// (two threads may compute the same level at the same time; both get the same ball, and one is
// kept). A result depends only on the graph and the level, never on the order of reads or on the
// threads (charter R1).
//
// Declared limits: evaluation is recursive along the graph (a graph millions of nodes deep may
// exhaust the stack when read); destruction is not (no limit). The balls keep their exponents within
// ±2^60: a value beyond 2^(±2^60) (3 squared 70 times) is unbounded, its read undecidable.
#pragma once

#include <lever/notions/certified/certified.hpp>
#include <lever/notions/core/outside_domain.hpp>
#include <lever/notions/floating_point_arithmetic/environment.hpp>
#include <lever/notions/floating_point_arithmetic/representation.hpp>
#include <lever/notions/integer/integer.hpp>
#include <lever/notions/logic/tribool.hpp>
#include <lever/notions/logic/undecidable.hpp>
#include <lever/notions/rational/ratio.hpp>
#include <lever/notions/rational/rational.hpp>
#include <lever/notions/real/detail/ball.hpp>

#include <atomic>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept> // lever::outside_domain; already paid by lever::rational
#include <type_traits>
#include <utility>

LEVER_FPA_PROTECTED_BEGIN

namespace lever {

class real;

namespace detail::reals {
namespace fpa = floating_point_arithmetic;

// A node of the graph: immutable once built, shared by every real that refers to it, with its balls
// in a cache, one per level, each published once. An immortal node (a constant of the library, a
// static object) is never counted nor deleted.
class node {
public:
    constexpr explicit node(bool immortal) noexcept : immortal_(immortal) {}
    node(node const&) = delete;
    node& operator=(node const&) = delete;

    virtual ~node() {
        for (auto& slot : cache_) {
            delete slot.load(std::memory_order_relaxed);
        }
    }

    // The ball of this node at a level (0 ≤ level < cached_levels): computed once, then read from the
    // cache. The ball depends only on the graph and the level.
    ball const& evaluate(int level) const {
        auto& slot = cache_[static_cast<std::size_t>(level)];
        if (ball const* const known = slot.load(std::memory_order_acquire)) {
            return *known;
        }
        ball* const fresh = new ball(compute(level));
        ball* expected = nullptr;
        if (slot.compare_exchange_strong(expected, fresh, std::memory_order_acq_rel, std::memory_order_acquire)) {
            return *fresh;
        }
        delete fresh; // another thread published the same ball first
        return *expected;
    }

    void acquire() const noexcept {
        if (!immortal_) {
            count_.fetch_add(1, std::memory_order_relaxed);
        }
    }

    // Drops a reference; true when it was the last one (the caller deletes the node).
    bool drop() const noexcept { return !immortal_ && count_.fetch_sub(1, std::memory_order_acq_rel) == 1; }

    // For the destruction without recursion (release): the next node to delete.
    mutable node const* next_dead = nullptr;

    // Drops this node's references to its children, pushing on `dead` those that reach zero.
    virtual void drop_children(node const*& /*dead*/) const noexcept {}

private:
    virtual ball compute(int level) const = 0;

    bool immortal_;
    mutable std::atomic<std::size_t> count_{1};
    mutable std::atomic<ball*> cache_[cached_levels] = {};
};

// Drops a reference to n and deletes what is no longer referenced, iteratively (a long chain of
// nodes does not recurse).
inline void release(node const* n) noexcept {
    if (!n->drop()) {
        return;
    }
    n->next_dead = nullptr;
    node const* dead = n;
    while (dead != nullptr) {
        node const* const current = dead;
        dead = current->next_dead;
        current->drop_children(dead);
        delete current;
    }
}

inline void drop_child(node const* child, node const*& dead) noexcept {
    if (child->drop()) {
        child->next_dead = dead;
        dead = child;
    }
}

// The point 0, immortal: the default value and what a moved-from real holds.
class zero_node final : public node {
public:
    constexpr zero_node() noexcept : node(true) {}

private:
    ball compute(int) const override { return {}; }
};

inline constinit zero_node const zero_value{};

// An exact dyadic value (an integer, a floating-point value, a rational with a power-of-two
// denominator): the same exact ball at every level.
class exact_node final : public node {
public:
    explicit exact_node(dyadic value) : node(false), value_(std::move(value)) {}

private:
    ball compute(int) const override { return ball::exact(value_); }
    dyadic value_;
};

// A rational n/d: rounded at the precision of the level.
class quotient_node final : public node {
public:
    quotient_node(dyadic n, dyadic d) : node(false), numerator_(std::move(n)), denominator_(std::move(d)) {}

private:
    ball compute(int level) const override {
        auto [c, error] = divide(numerator_, denominator_, precision_of(level));
        return {std::move(c), error};
    }
    dyadic numerator_;
    dyadic denominator_;
};

using unary_kernel = ball (*)(ball const&, std::int64_t);
using binary_kernel = ball (*)(ball const&, ball const&, std::int64_t);
using constant_kernel = ball (*)(std::int64_t);

// f(a), f a kernel on balls at a precision.
class unary_node final : public node {
public:
    unary_node(unary_kernel f, node const* a) : node(false), kernel_(f), a_(a) { a_->acquire(); }
    void drop_children(node const*& dead) const noexcept override { drop_child(a_, dead); }

private:
    ball compute(int level) const override { return kernel_(a_->evaluate(level), precision_of(level)); }
    unary_kernel kernel_;
    node const* a_;
};

// f(a, b).
class binary_node final : public node {
public:
    binary_node(binary_kernel f, node const* a, node const* b) : node(false), kernel_(f), a_(a), b_(b) {
        a_->acquire();
        b_->acquire();
    }
    void drop_children(node const*& dead) const noexcept override {
        drop_child(a_, dead);
        drop_child(b_, dead);
    }

private:
    ball compute(int level) const override {
        return kernel_(a_->evaluate(level), b_->evaluate(level), precision_of(level));
    }
    binary_kernel kernel_;
    node const* a_;
    node const* b_;
};

// A constant of the library (π, ln 2…): immortal, a static object, computed by its kernel at the
// precision of each level and kept for the program's lifetime.
class constant_node final : public node {
public:
    constexpr explicit constant_node(constant_kernel f) noexcept : node(true), kernel_(f) {}

    // The constant at a precision of at least w bits: from the cache when a level reaches it.
    ball at_least(std::int64_t w) const {
        for (int level = 0; level < cached_levels; ++level) {
            if (precision_of(level) >= w) {
                return evaluate(level);
            }
        }
        return kernel_(w);
    }

private:
    ball compute(int level) const override { return kernel_(precision_of(level)); }
    constant_kernel kernel_;
};

// x^n or x^(−n) for a natural n, by binary exponentiation (Knuth, TAOCP vol. 2, §4.6.3), each
// product on p + 16 + 2 bit_width(n) bits: the relative error doubles at each squaring. x^(−n) of
// the exact point 0 throws lever::outside_domain (as lever::rational).
class integer_power_node final : public node {
public:
    integer_power_node(node const* a, std::uint64_t n, bool reciprocal)
        : node(false), a_(a), exponent_(n), reciprocal_(reciprocal) {
        a_->acquire();
    }
    void drop_children(node const*& dead) const noexcept override { drop_child(a_, dead); }

private:
    ball compute(int level) const override {
        std::int64_t const p = precision_of(level);
        std::int64_t const w = p + 16 + 2 * static_cast<std::int64_t>(std::bit_width(exponent_));
        ball result = integer_ball(1);
        ball base = a_->evaluate(level);
        // |x|^n within the scale of the balls: n · ⌈log2 |x|⌉ and n · ⌊log2 |x|⌋ below 2^60 in magnitude.
        if (!base.radius.infinite && exponent_ > 1) {
            std::int64_t const high = upper_abs(base).log2_ceiling();
            std::int64_t const low = base.center.is_zero() ? 0 : base.center.top();
            std::int64_t const size = (high > -low ? high : -low) + 1;
            if (size > 0 && exponent_ > static_cast<std::uint64_t>(largest_exponent / size)) {
                return ball::unbounded();
            }
        }
        for (std::uint64_t e = exponent_; e != 0; e >>= 1) {
            if ((e & 1) != 0) {
                result = mul(result, base, w);
            }
            if (e > 1) {
                base = mul(base, base, w);
            }
        }
        if (!reciprocal_) {
            return result;
        }
        if (sign_of(result) == 0) {
            throw lever::outside_domain("lever::real: a negative power of zero");
        }
        return div(integer_ball(1), result, p);
    }
    node const* a_;
    std::uint64_t exponent_;
    bool reciprocal_;
};

// --- Kernels of the arithmetic --------------------------------------------------------------------

inline ball plus(ball const& a, ball const& b, std::int64_t p) { return add(a, b, p); }
inline ball minus(ball const& a, ball const& b, std::int64_t p) { return add(a, -b, p); }
inline ball times(ball const& a, ball const& b, std::int64_t p) { return mul(a, b, p); }

// A divisor that is exactly 0 (the exact point 0): the quotient does not exist (charter §4.4 case 3).
inline ball quotient(ball const& a, ball const& b, std::int64_t p) {
    if (sign_of(b) == 0) {
        throw lever::outside_domain("lever::real: division by zero");
    }
    return div(a, b, p);
}

inline ball negated(ball const& a, std::int64_t) { return -a; }

// ||x| − |c|| ≤ |x − c|: the same radius.
inline ball absolute(ball const& a, std::int64_t) {
    ball r = a;
    r.center.negative = false;
    return r;
}

// √a: a certainly negative throws lever::outside_domain; a ball that straddles 0 is unbounded at this
// level (decided at a later one, or lever::undecidable at the ceiling).
inline ball square_root(ball const& a, std::int64_t p) {
    if (sign_of(a) == -1) {
        throw lever::outside_domain("lever::real: the square root of a negative number");
    }
    return sqrt(a, p);
}

// --- Reading -----------------------------------------------------------------------------------------

// The correct rounding of a dyadic x in F (to nearest, ties to even, subnormals included; ±∞ beyond
// the largest finite value; a negative x that rounds to zero gives −0), through lever::rational's
// correct conversion, on at most 128 significant bits: a value longer than 127 bits keeps its 127
// leading bits and a sticky bit, which round alike (more than 70 bits below the rounding position).
template <class F>
F round_to(dyadic const& x) {
    if (x.is_zero()) {
        return F(0);
    }
    std::int64_t const top = x.top();
    if (top > 2000) {
        return x.negative ? -std::numeric_limits<F>::infinity() : std::numeric_limits<F>::infinity();
    }
    if (top < -2000) {
        return std::bit_cast<F>(x.negative ? fpa::detail::sign_mask<F> : fpa::detail::bits_of<F>{0});
    }
    natural m = x.m;
    std::int64_t e = x.e;
    std::size_t const length = m.bit_length();
    if (length > 127) {
        std::size_t const drop = length - 127;
        bool const sticky = m.trailing_zeros() < drop;
        m >>= drop;
        m <<= 1;
        if (sticky) {
            m += natural(1);
        }
        e += static_cast<std::int64_t>(drop) - 1;
    }
    integer n(std::move(m));
    if (x.negative) {
        n = -std::move(n);
    }
    if (e >= 0) {
        return static_cast<F>(rational(n * integer(natural(1) << static_cast<std::size_t>(e))));
    }
    return static_cast<F>(rational(std::move(n), integer(natural(1) << static_cast<std::size_t>(-e))));
}

// The rounding of x toward +∞ (up) or toward −∞ in F.
template <class F>
F round_toward(dyadic const& x, bool up) {
    constexpr F infinity = std::numeric_limits<F>::infinity();
    constexpr F largest = std::numeric_limits<F>::max();
    F const r = round_to<F>(x);
    if (r == infinity) {
        return up ? r : largest;
    }
    if (r == -infinity) {
        return up ? -largest : r;
    }
    auto const order = compare(of_binary(r), x);
    if (up && order < 0) {
        return fpa::detail::next_up(r);
    }
    if (!up && order > 0) {
        return fpa::detail::next_down(r);
    }
    return r;
}

template <class F>
bool same_bits(F a, F b) noexcept {
    return fpa::detail::bits(a) == fpa::detail::bits(b);
}

// The library's access to the graph of a real: for the functions of other libraries (the elementary
// functions, the constants) and for the tests.
struct real_access {
    static real unary(unary_kernel f, real const& x);
    static real binary(binary_kernel f, real const& x, real const& y);
    // A real that owns a fresh node (count 1).
    static real adopt(node const* n) noexcept;
    static real power(real const& x, std::uint64_t n, bool reciprocal);
    static ball const& evaluate(real const& x, int level);
};

// The exact real numbers that convert to real: machine integers, lever::integer, lever::rational,
// lever::ratio.
template <class T>
concept exact_number = machine_integer<T> || std::same_as<T, integer> || std::same_as<T, rational> ||
                       std::same_as<T, ratio>;

} // namespace detail::reals

class real {
public:
    // Zero.
    constexpr real() noexcept : node_(&detail::reals::zero_value) {}

    // Every machine integer, exactly (ℤ ⊂ ℝ).
    template <detail::machine_integer I>
    real(I n) : real(integer(n)) {} // implicit

    // An integer, exactly.
    real(integer const& n) // implicit
        : node_(new detail::reals::exact_node(detail::reals::make_dyadic(sign(n) < 0, n.magnitude(), 0))) {}

    // A rational, exactly: n/d, kept as a quotient (or as a dyadic value when d is a power of 2).
    real(rational const& q) : node_(of_rational(q)) {} // implicit

    // A compile-time ratio (1/10_q), exactly.
    real(ratio r) : real(rational(r)) {} // implicit

    // A constant of the library (lever::numbers::pi_v<real>…): an immortal node, without allocation, so
    // that the constants are constant-initialized (constinit).
    constexpr explicit real(detail::reals::constant_node const& n) noexcept : node_(&n) {}

    // The exact value of a finite floating-point x (a dyadic rational); ±∞ and NaN are not real
    // numbers: lever::outside_domain.
    template <detail::wide_binary_floating F>
    explicit real(F x) : node_(of_floating(x)) {}

    real(real const& x) noexcept : node_(x.node_) { node_->acquire(); }
    real(real&& x) noexcept : node_(std::exchange(x.node_, &detail::reals::zero_value)) {}

    real& operator=(real const& x) noexcept {
        x.node_->acquire(); // first: x may be *this
        detail::reals::release(node_);
        node_ = x.node_;
        return *this;
    }
    real& operator=(real&& x) noexcept {
        std::swap(node_, x.node_);
        return *this;
    }

    ~real() { detail::reals::release(node_); }

    // The correct rounding in float or double (to nearest, ties to even; ±∞ beyond the largest finite
    // value, as IEEE 754 overflow), by Ziv's strategy on the whole graph: the first level whose ball
    // rounds to a single value; lever::undecidable when the ceiling does not decide it (a value
    // exactly halfway between two floating-point numbers and not known exactly, a divisor or an
    // argument that may lie outside its domain). lever::outside_domain when the graph has no value (a
    // division by an exact zero, the square root of a negative number…).
    template <class F>
        requires detail::ieee_binary<F>
    explicit operator F() const {
        floating_point_arithmetic::detail::require_subnormals();
        for (int level = 0; level < detail::reals::levels; ++level) {
            detail::reals::ball const& b = node_->evaluate(level);
            if (b.radius.infinite) {
                continue;
            }
            auto const [low, high] = detail::reals::ends_of(b);
            F const a = detail::reals::round_to<F>(low);
            F const c = detail::reals::round_to<F>(high);
            if (detail::reals::same_bits(a, c)) {
                return a;
            }
            if (floating_point_arithmetic::detail::is_zero(a) && floating_point_arithmetic::detail::is_zero(c)) {
                return floating_point_arithmetic::detail::opaque(F(0)); // straddles 0, rounds to zero: +0 (opaque: see certified)
            }
        }
        throw undecidable();
    }

    // The tightest enclosure in F that the ceiling proves: two consecutive floating-point numbers
    // around the value (a point when the value is a floating-point number known exactly); at the
    // ceiling, what is proven (two ulps around a floating-point number that equals the real without
    // proof). lever::undecidable if no level bounds the real.
    template <floating_point_arithmetic::binary_format F>
    explicit operator certified<F>() const {
        floating_point_arithmetic::detail::require_subnormals();
        bool bounded = false;
        F lower = 0;
        F upper = 0;
        for (int level = 0; level < detail::reals::levels; ++level) {
            detail::reals::ball const& b = node_->evaluate(level);
            if (b.radius.infinite) {
                continue;
            }
            auto const [low, high] = detail::reals::ends_of(b);
            lower = detail::reals::round_toward<F>(low, false);
            upper = detail::reals::round_toward<F>(high, true);
            bounded = true;
            if (upper <= floating_point_arithmetic::detail::next_up(lower)) {
                break;
            }
        }
        if (!bounded) {
            throw undecidable();
        }
        return detail::certified_access::from_bounds(lower, upper);
    }

    friend real operator+(real const& x, real const& y) { return make(detail::reals::plus, x, y); }
    friend real operator-(real const& x, real const& y) { return make(detail::reals::minus, x, y); }
    friend real operator*(real const& x, real const& y) { return make(detail::reals::times, x, y); }
    // A divisor exactly 0: lever::outside_domain when read; possibly 0 up to the ceiling: undecidable.
    friend real operator/(real const& x, real const& y) { return make(detail::reals::quotient, x, y); }
    real operator-() const { return make(detail::reals::negated, *this); }
    real operator+() const noexcept { return *this; }

    real& operator+=(real const& y) { return *this = *this + y; }
    real& operator-=(real const& y) { return *this = *this - y; }
    real& operator*=(real const& y) { return *this = *this * y; }
    real& operator/=(real const& y) { return *this = *this / y; }

    // Three-valued comparisons: decided as soon as a level separates the two balls (or finds both
    // exact); lever::undecided at the ceiling (two equal reals, or too close). An exact value on
    // either side converts exactly.
    friend tribool operator<(real const& x, real const& y) { return less(x, y); }
    friend tribool operator>(real const& x, real const& y) { return less(y, x); }
    friend tribool operator<=(real const& x, real const& y) { return !less(y, x); }
    friend tribool operator>=(real const& x, real const& y) { return !less(x, y); }
    friend tribool operator==(real const& x, real const& y) { return equal(x, y); }
    friend tribool operator!=(real const& x, real const& y) { return !equal(x, y); }

    // A floating-point value never mixes with a real (0.1 is not 1/10): real(x) is the exact value of
    // x, 1/10_q the tenth. The name of the parameter is the reason (design/decisions.md S6, S17).
#define LEVER_REAL_REFUSE_FLOATING(op)                                                                         \
    template <std::floating_point floating_point_values_do_not_mix_with_real_numbers>                        \
    friend real operator op(real const&, floating_point_values_do_not_mix_with_real_numbers) = delete;        \
    template <std::floating_point floating_point_values_do_not_mix_with_real_numbers>                        \
    friend real operator op(floating_point_values_do_not_mix_with_real_numbers, real const&) = delete;        \
    template <std::floating_point floating_point_values_do_not_mix_with_real_numbers>                        \
    real& operator op##=(floating_point_values_do_not_mix_with_real_numbers) = delete;
    LEVER_REAL_REFUSE_FLOATING(+)
    LEVER_REAL_REFUSE_FLOATING(-)
    LEVER_REAL_REFUSE_FLOATING(*)
    LEVER_REAL_REFUSE_FLOATING(/)
#undef LEVER_REAL_REFUSE_FLOATING
#define LEVER_REAL_REFUSE_FLOATING(op)                                                                         \
    template <std::floating_point floating_point_values_do_not_mix_with_real_numbers>                        \
    friend tribool operator op(real const&, floating_point_values_do_not_mix_with_real_numbers) = delete;     \
    template <std::floating_point floating_point_values_do_not_mix_with_real_numbers>                        \
    friend tribool operator op(floating_point_values_do_not_mix_with_real_numbers, real const&) = delete;
    LEVER_REAL_REFUSE_FLOATING(<)
    LEVER_REAL_REFUSE_FLOATING(>)
    LEVER_REAL_REFUSE_FLOATING(<=)
    LEVER_REAL_REFUSE_FLOATING(>=)
    LEVER_REAL_REFUSE_FLOATING(==)
    LEVER_REAL_REFUSE_FLOATING(!=)
#undef LEVER_REAL_REFUSE_FLOATING

private:
    friend struct detail::reals::real_access;

    constexpr explicit real(detail::reals::node const* n) noexcept : node_(n) {}

    static real make(detail::reals::binary_kernel f, real const& x, real const& y) {
        return real(new detail::reals::binary_node(f, x.node_, y.node_));
    }
    static real make(detail::reals::unary_kernel f, real const& x) {
        return real(new detail::reals::unary_node(f, x.node_));
    }

    static detail::reals::node const* of_rational(rational const& q) {
        using detail::reals::make_dyadic;
        auto const& d = q.denominator().magnitude();
        auto const& n = q.numerator().magnitude();
        bool const negative = sign(q) < 0;
        std::size_t const shift = d.bit_length() - 1;
        if (d.trailing_zeros() == shift) { // d = 2^shift: a dyadic value, exactly
            return new detail::reals::exact_node(make_dyadic(negative, n, -static_cast<std::int64_t>(shift)));
        }
        return new detail::reals::quotient_node(make_dyadic(negative, n, 0), make_dyadic(false, d, 0));
    }

    template <class F>
    static detail::reals::node const* of_floating(F x) {
        floating_point_arithmetic::detail::require_subnormals();
        if (x != x || x - x != F(0)) {
            throw lever::outside_domain("lever::real: infinities and NaN are not real numbers");
        }
        return of_rational(rational(x));
    }

    // x < y: true, false, or undecided at the ceiling.
    static tribool less(real const& x, real const& y) {
        for (int level = 0; level < detail::reals::levels; ++level) {
            detail::reals::ball const& a = x.node_->evaluate(level);
            detail::reals::ball const& b = y.node_->evaluate(level);
            if (a.radius.infinite || b.radius.infinite) {
                continue;
            }
            auto const ea = detail::reals::ends_of(a);
            auto const eb = detail::reals::ends_of(b);
            if (detail::reals::compare(ea.high, eb.low) < 0) {
                return true;
            }
            if (detail::reals::compare(eb.high, ea.low) <= 0) {
                return false;
            }
        }
        return undecided;
    }

    static tribool equal(real const& x, real const& y) {
        for (int level = 0; level < detail::reals::levels; ++level) {
            detail::reals::ball const& a = x.node_->evaluate(level);
            detail::reals::ball const& b = y.node_->evaluate(level);
            if (a.radius.infinite || b.radius.infinite) {
                continue;
            }
            if (a.is_exact() && b.is_exact()) {
                return detail::reals::compare(a.center, b.center) == 0;
            }
            auto const ea = detail::reals::ends_of(a);
            auto const eb = detail::reals::ends_of(b);
            if (detail::reals::compare(ea.high, eb.low) < 0 || detail::reals::compare(eb.high, ea.low) < 0) {
                return false;
            }
        }
        return undecided;
    }

    detail::reals::node const* node_; // never null
};

inline real detail::reals::real_access::unary(unary_kernel f, real const& x) { return real::make(f, x); }

inline real detail::reals::real_access::binary(binary_kernel f, real const& x, real const& y) {
    return real::make(f, x, y);
}

inline real detail::reals::real_access::adopt(node const* n) noexcept { return real(n); }

inline real detail::reals::real_access::power(real const& x, std::uint64_t n, bool reciprocal) {
    return real(new integer_power_node(x.node_, n, reciprocal));
}

inline detail::reals::ball const& detail::reals::real_access::evaluate(real const& x, int level) {
    return x.node_->evaluate(level);
}

// |x|.
inline real abs(real const& x) { return detail::reals::real_access::unary(detail::reals::absolute, x); }

// √x. x certainly negative: lever::outside_domain when read; possibly negative up to the ceiling (its
// balls straddle 0): lever::undecidable. An exact square (√4) gives an exact ball.
inline real sqrt(real const& x) { return detail::reals::real_access::unary(detail::reals::square_root, x); }

// x^k for a machine integer k (0^0 = 1), any sign of x; k < 0 and x exactly 0: lever::outside_domain
// when read. A real exponent: lever::pow(x, y) of <lever/notions/real/functions.hpp> (x ≥ 0).
template <detail::machine_integer K>
    requires(sizeof(K) <= sizeof(std::uint64_t))
real pow(real const& x, K k) {
    std::uint64_t n = static_cast<std::uint64_t>(k);
    bool reciprocal = false;
    if constexpr (std::is_signed_v<K>) {
        if (k < 0) {
            reciprocal = true;
            n = std::uint64_t{0} - n; // |k|, also for the most negative value
        }
    }
    return detail::reals::real_access::power(x, n, reciprocal);
}

// A certified number with a real: certified (the real enclosed at its tightest, then the certified
// operation).
#define LEVER_REAL_CERTIFIED(op)                                                                               \
    template <floating_point_arithmetic::binary_format F>                                                                          \
    certified<F> operator op(certified<F> const& x, real const& y) {                                         \
        return x op certified<F>(y);                                                                         \
    }                                                                                                        \
    template <floating_point_arithmetic::binary_format F>                                                                          \
    certified<F> operator op(real const& x, certified<F> const& y) {                                         \
        return certified<F>(x) op y;                                                                         \
    }
LEVER_REAL_CERTIFIED(+)
LEVER_REAL_CERTIFIED(-)
LEVER_REAL_CERTIFIED(*)
LEVER_REAL_CERTIFIED(/)
#undef LEVER_REAL_CERTIFIED

} // namespace lever

LEVER_FPA_PROTECTED_END
