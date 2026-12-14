// The vector space structure: a template tag per field, explicit opt-in, and its conformance suite,
// which accepts a true vector space and catches a false one with its counterexample.
#include <lever/notions/algebra/conformance.hpp>

#include "../support/check.hpp"
#include "../support/conformance.hpp"
#include "../support/modular.hpp"

#include <cstdint>
#include <string>

namespace {

using gf7 = lever::test::modular<7>;
using gf5 = lever::test::modular<5>;

// (Z/7Z)², written by hand. `Faithful` false: the scalar multiplication ignores the scalar, which
// breaks (a + b)u = au + bu, a claim the suite must refute.
template <bool Faithful>
struct pair {
    using lever_structure = lever::structures::vector_space<gf7>;
    gf7 x, y;
    friend pair operator+(pair const& u, pair const& v) { return {u.x + v.x, u.y + v.y}; }
    friend pair operator-(pair const& u, pair const& v) { return {u.x - v.x, u.y - v.y}; }
    friend pair operator-(pair const& u) { return {-u.x, -u.y}; }
    friend pair operator*(gf7 k, pair const& u) {
        if constexpr (Faithful)
            return {k * u.x, k * u.y};
        else
            return u;
    }
    friend pair operator*(pair const& u, gf7 k) { return k * u; }
    friend bool operator==(pair const&, pair const&) = default;
};

using plane = pair<true>;

template <bool Faithful>
pair<Faithful> sample_pair(std::uint64_t u) {
    return {gf7(static_cast<int>(u % 7)), gf7(static_cast<int>(u / 7 % 7))};
}

auto const sample_scalar = lever::test::sample_modular<7>;

// The operators of a vector space, without the declaration.
struct undeclared {
    gf7 x;
    friend undeclared operator+(undeclared u, undeclared v) { return {u.x + v.x}; }
    friend undeclared operator-(undeclared u, undeclared v) { return {u.x - v.x}; }
    friend undeclared operator-(undeclared u) { return {-u.x}; }
    friend undeclared operator*(gf7 k, undeclared u) { return {k * u.x}; }
    friend undeclared operator*(undeclared u, gf7 k) { return {u.x * k}; }
    friend bool operator==(undeclared, undeclared) = default;
};

// The tag of a vector space over K is formed only for a field K.
template <class K>
concept tag_of = requires { typename lever::structures::vector_space<K>; };

} // namespace

static_assert(lever::vector_space<plane, gf7>);
// The field is part of the structure: (Z/7Z)² is no vector space over Z/5Z.
static_assert(!lever::vector_space<plane, gf5>);
static_assert(!lever::vector_space<undeclared, gf7> && lever::vector_space_syntax<undeclared, gf7>);
// A field is no vector space over itself unless it declares so (one declaration per type).
static_assert(!lever::vector_space<gf7, gf7>);
// Over a type that is no field, there is no vector space, and no tag.
static_assert(!lever::vector_space<plane, int> && !tag_of<int> && !tag_of<double> && tag_of<gf7>);

int main() {
    using lever::conformance::check_vector_space;
    auto const good = check_vector_space<plane, gf7>(sample_pair<true>, sample_scalar);
    LEVER_TEST_CHECK(good.passed && good.cases == 256);

    auto const bad = check_vector_space<pair<false>, gf7>(sample_pair<false>, sample_scalar);
    LEVER_TEST_CHECK(!bad.passed);
    LEVER_TEST_CHECK(lever::test::failure(bad).find("(a + b)u = au + bu fails for the vectors of indices ") == 0);
    LEVER_TEST_CHECK(lever::test::failure(bad).find(" and the scalars of indices ") != std::string::npos);

    // Same seed, same verdict and same counterexample (charter R1); another seed, other samples.
    auto const again = check_vector_space<pair<false>, gf7>(sample_pair<false>, sample_scalar);
    LEVER_TEST_CHECK(lever::test::failure(again) == lever::test::failure(bad) && again.cases == bad.cases);
    auto const other = check_vector_space<plane, gf7>(sample_pair<true>, sample_scalar, {.cases = 32, .seed = 1});
    LEVER_TEST_CHECK(other.passed && other.cases == 32);

    LEVER_TEST_CHECK(plane{3, 4} * gf7(2) == plane{6, 1});
    // The operators of `undeclared` work; only the declaration is missing.
    LEVER_TEST_CHECK(undeclared{2} * gf7(4) == undeclared{1});
    LEVER_TEST_CHECK(gf7(3) * undeclared{1} + undeclared{2} - -undeclared{4} - undeclared{5} == undeclared{4});
    return LEVER_TEST_RESULT();
}
