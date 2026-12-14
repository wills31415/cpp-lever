// lever::tribool: the truth tables of the strong Kleene connectives, both operands evaluated, the
// conversion to bool (lever::undecidable when undecided, distinct from lever::outside_domain), the
// identity of values, and the refusal of every conversion that is not from bool.
#include <lever/notions/core/outside_domain.hpp>
#include <lever/logic>

#include "../support/check.hpp"

#include <concepts>
#include <exception>
#include <stdexcept>
#include <type_traits>

namespace {

using lever::tribool;
using lever::undecided;

constexpr tribool yes = true;
constexpr tribool no = false;
constexpr tribool unknown = undecided;

// Kleene's strong three-valued logic (Kleene, 1952, §64): the full tables.
static_assert((!yes) == no && (!no) == yes && (!unknown) == unknown);
static_assert((yes && yes) == yes && (yes && no) == no && (yes && unknown) == unknown);
static_assert((no && yes) == no && (no && no) == no && (no && unknown) == no);
static_assert((unknown && yes) == unknown && (unknown && no) == no && (unknown && unknown) == unknown);
static_assert((yes || yes) == yes && (yes || no) == yes && (yes || unknown) == yes);
static_assert((no || yes) == yes && (no || no) == no && (no || unknown) == unknown);
static_assert((unknown || yes) == yes && (unknown || no) == unknown && (unknown || unknown) == unknown);

// With a bool on either side.
static_assert((unknown && false) == no && (true || unknown) == yes && (false && unknown) == no);

// The three predicates, and the identity of values.
static_assert(yes.is_true() && !yes.is_false() && !yes.is_undecided());
static_assert(no.is_false() && !no.is_true() && !no.is_undecided());
static_assert(unknown.is_undecided() && !unknown.is_true() && !unknown.is_false());
static_assert(unknown == undecided && yes == true && no == false && yes != no && unknown != no);
static_assert(tribool() == no); // as a value-initialized bool

// A decided value converts to bool, also in constant evaluation.
static_assert(static_cast<bool>(yes) && !static_cast<bool>(no));

// A regular type; the conversion to bool is explicit; nothing but a bool or lever::undecided converts
// to a tribool (an integer or a pointer is no truth value).
static_assert(std::regular<tribool> && std::is_trivially_copyable_v<tribool>);
static_assert(!std::convertible_to<tribool, bool> && std::constructible_from<bool, tribool>);
static_assert(std::convertible_to<bool, tribool> && std::convertible_to<lever::undecided_t, tribool>);
static_assert(!std::constructible_from<tribool, int> && !std::constructible_from<tribool, int*>);
static_assert(!std::constructible_from<tribool, double> && !std::default_initializable<lever::undecided_t>);
static_assert(noexcept(!yes) && noexcept(yes && no) && noexcept(yes || no) && noexcept(yes == no));
static_assert(!noexcept(static_cast<bool>(yes)));

// lever::undecidable is an exception of its own, not a domain error.
static_assert(std::derived_from<lever::undecidable, std::exception>);
static_assert(!std::derived_from<lever::undecidable, lever::outside_domain> &&
              !std::derived_from<lever::undecidable, std::logic_error> &&
              !std::derived_from<lever::undecidable, std::runtime_error>);

int evaluated = 0;

tribool counted(tribool t) {
    ++evaluated;
    return t;
}

bool reads_as_bool(tribool t) {
    if (t) { // the conversion of a condition
        return true;
    }
    return false;
}

} // namespace

int main() {
    // Both operands are always evaluated: no short circuit, even when the first decides.
    evaluated = 0;
    LEVER_TEST_CHECK((counted(no) && counted(unknown)) == no);
    LEVER_TEST_CHECK((counted(yes) || counted(unknown)) == yes);
    LEVER_TEST_CHECK(evaluated == 4);

    // Undecided read as a bool: lever::undecidable, never a branch chosen at random.
    LEVER_TEST_CHECK(reads_as_bool(yes) && !reads_as_bool(no));
    bool thrown = false;
    try {
        static_cast<void>(reads_as_bool(unknown));
    } catch (lever::undecidable const& e) {
        thrown = e.what() != nullptr;
    }
    LEVER_TEST_CHECK(thrown);
    bool taken_for_a_domain_error = false;
    try {
        try {
            static_cast<void>(static_cast<bool>(!unknown));
        } catch (lever::outside_domain const&) {
            taken_for_a_domain_error = true;
        }
    } catch (lever::undecidable const&) {
    }
    LEVER_TEST_CHECK(!taken_for_a_domain_error);
    return LEVER_TEST_RESULT();
}
