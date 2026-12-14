// lever::tribool: the result of a question that may not be decided (charter §2.1: a comparison
// that cannot be decided says so): true, false, or lever::undecided. Two enclosures [1, 3] and
// [2, 4] of real numbers do not decide whether the first number is less than the second; two
// enclosures [1, 2] and [3, 4] do.
//
//     lever::tribool const t = (x < y);            // x, y certified numbers, say
//     if (t.is_true()) { … } else if (t.is_false()) { … } else { … }   // undecided
//     if (x < y) { … }                              // as a bool: lever::undecidable if undecided
//
// Relation to the outcomes of charter §1 (proven, refuted, probable, undecided): a tribool is the
// verdict of a question decided by a rigorous computation, so true is proven, false is refuted (the
// computation is the witness), and undecided is undecided at the precision of the computation;
// "probable" never arises from it. The four-outcome verdict of identities (charter §1) will join
// this library, with the conversion from tribool (design/decisions.md S14).
//
// Connectives of the strong three-valued logic of Kleene (Kleene, Introduction to
// Metamathematics, 1952, §64): false ∧ undecided = false, true ∨ undecided = true,
// ¬undecided = undecided. Overloaded operators: both operands are always evaluated (no short
// circuit). The conversion to bool is explicit, so it happens in a condition (`if`, `while`, `?:`,
// the built-in `!`, `&&`, `||` on bools) and only there; it throws lever::undecidable when the value
// is undecided, rather than choosing a branch (charter §1). `==` compares the values themselves
// (t == lever::undecided), not their truth: tribool is a regular type.
//
// Every operation is constexpr and O(1); all are noexcept except the conversion to bool.
#pragma once

#include <lever/notions/logic/undecidable.hpp>

#include <concepts>

namespace lever {

// The type of lever::undecided (not default-constructible, so that `t = {}` stays false).
struct undecided_t {
    explicit constexpr undecided_t(int) noexcept {}
};

// The third truth value: the question was not decided.
inline constexpr undecided_t undecided{0};

class tribool {
public:
    // false, as a value-initialized bool.
    constexpr tribool() noexcept = default;

    // A decided value. Only from bool: an integer or a pointer is no truth value (a template, so
    // that no conversion to bool happens on the way).
    template <std::same_as<bool> B>
    constexpr tribool(B value) noexcept : state_(value ? state::proven : state::refuted) {} // implicit

    constexpr tribool(undecided_t) noexcept : state_(state::not_decided) {} // implicit

    constexpr bool is_true() const noexcept { return state_ == state::proven; }
    constexpr bool is_false() const noexcept { return state_ == state::refuted; }
    constexpr bool is_undecided() const noexcept { return state_ == state::not_decided; }

    // True or false; lever::undecidable when undecided (charter §1).
    constexpr explicit operator bool() const {
        if (state_ == state::not_decided) {
            throw undecidable();
        }
        return state_ == state::proven;
    }

    friend constexpr tribool operator!(tribool a) noexcept {
        return a.is_undecided() ? tribool(undecided) : tribool(a.is_false());
    }

    friend constexpr tribool operator&&(tribool a, tribool b) noexcept {
        if (a.is_false() || b.is_false()) {
            return false;
        }
        if (a.is_true() && b.is_true()) {
            return true;
        }
        return undecided;
    }

    friend constexpr tribool operator||(tribool a, tribool b) noexcept {
        if (a.is_true() || b.is_true()) {
            return true;
        }
        if (a.is_false() && b.is_false()) {
            return false;
        }
        return undecided;
    }

    // With a bool on either side: exact matches, so that the built-in && and || (which would convert
    // the tribool to bool, explicitly) are not candidates as good.
    template <std::same_as<bool> B>
    friend constexpr tribool operator&&(tribool a, B b) noexcept {
        return a && tribool(b);
    }
    template <std::same_as<bool> B>
    friend constexpr tribool operator&&(B a, tribool b) noexcept {
        return tribool(a) && b;
    }
    template <std::same_as<bool> B>
    friend constexpr tribool operator||(tribool a, B b) noexcept {
        return a || tribool(b);
    }
    template <std::same_as<bool> B>
    friend constexpr tribool operator||(B a, tribool b) noexcept {
        return tribool(a) || b;
    }

    // The same value (not a connective): t == lever::undecided, t == true.
    friend constexpr bool operator==(tribool, tribool) noexcept = default;

private:
    enum class state : unsigned char { refuted, proven, not_decided }; // (not `undecided`: GCC -Wshadow)
    state state_ = state::refuted;
};

} // namespace lever
