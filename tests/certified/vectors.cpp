// lever::certified<F> against the reference vectors of tools/references/certified.py (Python's
// Fraction over the extended reals, rounded outward by tools/references/fpa.py: rank 1), bit for
// bit: + − × ÷ and √ of enclosures with zero, subnormal, huge and infinite bounds; the operations
// that must throw; the tightest enclosure of rationals; the correct rounding to binary32. At run
// time, and on a stride of the finite cases in constant evaluation.
#include <lever/certified>
#include <lever/rational>

#include "../floating_point_arithmetic/bits.hpp"
#include "../support/check.hpp"
#include "check.hpp"
#include "vectors.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <iterator>
#include <limits>

namespace {

namespace vectors = lever::test::certified_vectors;
using lever::certified;
using lever::test::from_bits;

template <class F, class U>
constexpr bool bounds_are(certified<F> const& x, U low, U high) {
    return std::bit_cast<U>(x.lower()) == low && std::bit_cast<U>(x.upper()) == high;
}

// A NaN pattern, read on the bits: no NaN is formed in constant evaluation (MSVC refuses it).
template <class U>
constexpr bool nan_bits(U bits) {
    constexpr U magnitude = static_cast<U>(~(U{1} << (8 * sizeof(U) - 1)));
    return (bits & magnitude) > std::bit_cast<U>(std::numeric_limits<lever::test::float_of<U>>::infinity());
}

// The operations of a case; a (NaN, NaN) result must throw (lever::outside_domain or lever::undecidable).
template <class Case>
constexpr bool holds(Case const& c) {
    auto const x = lever::test::enclosure(from_bits(c.a), from_bits(c.b));
    auto const y = lever::test::enclosure(from_bits(c.c), from_bits(c.d));
    bool ok = bounds_are(x + y, c.results[0], c.results[1]) && bounds_are(x - y, c.results[2], c.results[3]) &&
              bounds_are(x * y, c.results[4], c.results[5]);
    bool const quotient_refused = nan_bits(c.results[6]);
    if (!quotient_refused) {
        ok = ok && bounds_are(x / y, c.results[6], c.results[7]);
    } else if (!std::is_constant_evaluated()) {
        bool thrown = false;
        try {
            static_cast<void>(x / y);
        } catch (lever::outside_domain const&) {
            thrown = true;
        } catch (lever::undecidable const&) {
            thrown = true;
        }
        ok = ok && thrown;
    }
    bool const root_refused = nan_bits(c.results[8]);
    if (!root_refused) {
        ok = ok && bounds_are(sqrt(x), c.results[8], c.results[9]);
    } else if (!std::is_constant_evaluated()) {
        bool thrown = false;
        try {
            static_cast<void>(sqrt(x));
        } catch (lever::outside_domain const&) {
            thrown = true;
        } catch (lever::undecidable const&) {
            thrown = true;
        }
        ok = ok && thrown;
    }
    return ok;
}

// The correct rounding of a binary64 enclosure in binary32, or lever::undecidable.
bool narrowed(vectors::enclosure_case64 const& c) {
    auto const x = lever::test::enclosure(from_bits(c.a), from_bits(c.b));
    if (nan_bits(c.narrowed)) {
        try {
            static_cast<void>(static_cast<float>(x));
        } catch (lever::undecidable const&) {
            return true;
        }
        return false;
    }
    return std::bit_cast<std::uint32_t>(static_cast<float>(x)) == c.narrowed;
}

template <class F, class Case>
bool from_rational(Case const& c) {
    lever::rational const q = lever::rational(lever::integer(c.p), lever::integer(c.q)) * pow(lever::rational(2), c.k);
    return bounds_are(certified<F>(q), c.lower, c.upper);
}

// The cases of moderate operands (zero, or magnitudes within 2^±500 in binary64, 2^±60 in binary32:
// no overflow, which GCC refuses in constant evaluation) of a stride, in constant evaluation, one
// chunk of cases per constant evaluation.
template <class Case>
constexpr bool moderate(Case const& c) {
    using U = decltype(c.a);
    int const limit = sizeof(U) == 8 ? 500 : 60;
    for (U const bits : {c.a, c.b, c.c, c.d}) {
        auto const x = from_bits(bits);
        int const e = lever::floating_point_arithmetic::detail::exponent_of(x);
        if (!lever::floating_point_arithmetic::detail::is_zero(x) && (e > limit || e < -limit)) {
            return false;
        }
    }
    return true;
}

template <auto const& cases, std::size_t first>
constexpr bool chunk_holds() {
    for (std::size_t i = first; i < first + 160 && i < std::size(cases); i += 16) {
        if (moderate(cases[i]) && !holds(cases[i])) {
            return false;
        }
    }
    return true;
}
static_assert(chunk_holds<vectors::operations64, 0>() && chunk_holds<vectors::operations64, 160>());
static_assert(chunk_holds<vectors::operations64, 320>() && chunk_holds<vectors::operations64, 480>());
static_assert(chunk_holds<vectors::operations32, 0>() && chunk_holds<vectors::operations32, 160>());
static_assert(chunk_holds<vectors::operations32, 320>() && chunk_holds<vectors::operations32, 480>());

template <class Case, std::size_t n, class Check>
int failures(char const* name, Case const (&cases)[n], Check check) {
    int count = 0;
    for (std::size_t i = 0; i < n; ++i) {
        if (!check(cases[i]) && ++count <= 10) {
            std::fprintf(stderr, "%s: case %zu\n", name, i);
        }
    }
    return count;
}

} // namespace

int main() {
    LEVER_TEST_CHECK(failures("operations64", vectors::operations64, [](auto const& c) { return holds(c); }) == 0);
    LEVER_TEST_CHECK(failures("operations32", vectors::operations32, [](auto const& c) { return holds(c); }) == 0);
    LEVER_TEST_CHECK(failures("narrowed", vectors::operations64, narrowed) == 0);
    LEVER_TEST_CHECK(failures("rationals64", vectors::rationals64, [](auto const& c) { return from_rational<double>(c); }) == 0);
    LEVER_TEST_CHECK(failures("rationals32", vectors::rationals32, [](auto const& c) { return from_rational<float>(c); }) == 0);
    return LEVER_TEST_RESULT();
}
