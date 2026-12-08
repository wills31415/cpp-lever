// Integers of different signedness (design/decisions.md S26, F1): two arrays whose common type would
// be unsigned (−1 + 0u) are refused at compile time; a scalar of the other signedness adopts the
// arrays' integer type when it fits.
#include <lever/mdarray.hpp>

#include "../support/check.hpp"

#include <cstddef>

namespace {

using counts = lever::mdarray<std::size_t, lever::dims<1>>;
using ints = lever::mdarray<int, lever::dims<1>>;
using small = lever::mdarray<unsigned char, lever::dims<1>>;

template <class A, class B>
concept addable = requires(A const& a, B const& b) { a + b; };

static_assert(!addable<counts, ints> && !addable<ints, lever::mdarray<unsigned, lever::dims<1>>>,
              "two arrays of different signedness, an unsigned common type: refused");
static_assert(addable<small, ints>, "unsigned char + int is int: no trap");
static_assert(addable<counts, int> && addable<ints, unsigned>, "a scalar adopts the arrays' type");

template <class A, class B>
concept indexed_addable = requires(A const& a, B const& b) { a[lever::axes::i] + b[lever::axes::i]; };
static_assert(!indexed_addable<counts, ints> && indexed_addable<small, ints>);

void scalars() {
    counts c(3);
    for (std::size_t k = 0; k < 3; ++k) c[k] = k;
    counts d = c + 1;                    // 1 is a std::size_t here
    LEVER_TEST_CHECK(d[2] == 3);
    ints n(3);
    for (std::size_t k = 0; k < 3; ++k) n[k] = static_cast<int>(k) - 1; // −1 0 1
    ints m = n * 5u;                     // 5u is an int here: −5, not 4294967291
    LEVER_TEST_CHECK(m[0] == -5);
    auto [i] = lever::axis<1>();
    m[i] = n[i] - 2u;
    LEVER_TEST_CHECK(m[0] == -3);
    c += 2;
    LEVER_TEST_CHECK(c[0] == 2);
}

} // namespace

int main() {
    scalars();
    return LEVER_TEST_RESULT();
}
