// Random variables (design/decisions.md S23): a variable is a function of the outcome (one value per
// outcome, X − X = 0), of its identity and the outcome's key only (the order of evaluation, the other
// variables and the threads do not matter: charter R2), the same in constant evaluation; the
// expressions and their contracts; the exact draws by inversion against their definition, on chosen
// words.
#include <lever/probability>
#include <lever/rational>

#include "../random/scripted.hpp"
#include "../support/check.hpp"

#include <bit>
#include <cstdint>
#include <type_traits>
#include <vector>

namespace {

namespace proba = lever::probability;
namespace laws = lever::probability::laws;
using lever::rational;
using lever::generators::philox4x64;

// The draw of a law from chosen words (the law's own algorithm, through the variables' access).
template <class L, std::size_t n>
constexpr auto draw_from(L const& law, std::uint64_t const (&words)[n], std::size_t& read) {
    auto g = lever::test::script(words);
    auto const value = proba::detail::law_access::draw(law, g);
    read = g.read;
    return value;
}

constexpr bool constant_evaluation() {
    proba::space omega;
    proba::variable const X(omega, laws::binomial({.trials = 12, .p = 0.25}));
    proba::variable const Y(omega, laws::discrete_uniform({.lower = 1, .upper = 6}));
    philox4x64 g(7);
    proba::outcome const w(omega, g);
    bool ok = (X - X)(w, lever::approximate) == 0 && (X + Y)(w, lever::approximate) == X(w, lever::approximate) + Y(w) && (2 * X)(w, lever::approximate) == X(w, lever::approximate) + X(w, lever::approximate);
    ok = ok && X(w, lever::approximate) >= 0 && X(w, lever::approximate) <= 12 && Y(w) >= 1 && Y(w) <= 6;
    return ok && omega.size() == 2;
}
static_assert(constant_evaluation());

// Fingerprints of the exact draws (charter R3, R4): the same values on every platform, compiler and
// option set, and in constant evaluation; a change of these bits is a change of the library's results,
// recorded in the changelog.
struct fingerprint {
    double z, e;
    std::int64_t b;
};
constexpr fingerprint fingerprints[] = {
    {0x1.290bd2f1a1f7dp+0, 0x1.e2b682aec744fp+0, 19},  {-0x1.fb6b172121bc8p+0, 0x1.a2db45caa8a5fp+2, 11},
    {-0x1.6cf21650f432ep+0, 0x1.b33af3c0fb713p+0, 11}, {0x1.f8e14bd87b213p-1, 0x1.88f45a37efabfp+0, 13},
    {-0x1.a151089eb212ep+1, 0x1.83001d56ec06cp+2, 15}, {0x1.c6dcb1e551bdcp+2, 0x1.80b4652ae7633p+2, 20},
};

// The outcome i; the binomial law over rational (exact rationals, many steps) at run time only, for
// the compilers' step limits.
constexpr bool fingerprint_holds(std::uint64_t i, bool with_rationals) {
    philox4x64 g(2026);
    proba::space omega;
    proba::variable const Z(omega, laws::normal({.mean = 1, .stddev = 3}));
    proba::variable const E(omega, laws::exponential({.rate = 0.1}));
    proba::variable const B(omega, laws::binomial<rational>({.trials = 50, .p = rational(2, 7)}));
    proba::outcome const w(omega, g.substream(i));
    return std::bit_cast<std::uint64_t>(Z(w)) == std::bit_cast<std::uint64_t>(fingerprints[i].z) &&
           std::bit_cast<std::uint64_t>(E(w)) == std::bit_cast<std::uint64_t>(fingerprints[i].e) &&
           (!with_rationals || B(w) == fingerprints[i].b);
}
static_assert(fingerprint_holds(0, false) && fingerprint_holds(1, false) && fingerprint_holds(2, false));
static_assert(fingerprint_holds(3, false) && fingerprint_holds(4, false) && fingerprint_holds(5, false));

// Expressions: one value type, one space; no division of integers.
template <class A, class B>
concept addable = requires(A const& a, B const& b) { a + b; };
template <class A, class B>
concept divisible = requires(A const& a, B const& b) { a / b; };
using integer_variable = proba::variable<laws::binomial<>>;
static_assert(addable<integer_variable, integer_variable> && addable<integer_variable, std::int64_t>);
static_assert(addable<integer_variable, int> && !addable<integer_variable, double>);
static_assert(!divisible<integer_variable, integer_variable>);
static_assert(!std::is_copy_constructible_v<proba::space> && !std::is_move_constructible_v<proba::space>);

} // namespace

int main() {
    proba::space omega;
    proba::variable const X(omega, laws::binomial({.trials = 100, .p = 0.3}));
    proba::variable const Y(omega, laws::geometric({.p = 0.2}));
    proba::variable const B(omega, laws::bernoulli<rational>({.p = rational(1, 3)}));
    LEVER_TEST_CHECK(X.identity() == 0 && Y.identity() == 1 && B.identity() == 2 && omega.size() == 3);
    LEVER_TEST_CHECK(X == X);
    proba::variable const X_copy = X;
    LEVER_TEST_CHECK(X_copy == X);

    philox4x64 g(2026);
    std::vector<std::int64_t> values;
    for (std::uint64_t i = 0; i < 2000; ++i) {
        proba::outcome const w(omega, g.substream(i));
        std::int64_t const x = X(w, lever::approximate);
        LEVER_TEST_CHECK((X - X)(w, lever::approximate) == 0);
        LEVER_TEST_CHECK((X + Y)(w, lever::approximate) == x + Y(w, lever::approximate));
        LEVER_TEST_CHECK((X * Y - 3 * B)(w, lever::approximate) == x * Y(w, lever::approximate) - 3 * B(w));
        LEVER_TEST_CHECK((-X)(w, lever::approximate) == -x);
        LEVER_TEST_CHECK(X_copy(w, lever::approximate) == x);
        LEVER_TEST_CHECK(X(g.substream(i), lever::approximate) == x); // the outcome of the substream: depends on (seed, i) only
        values.push_back(x);
    }
    // Backward, and with a variable created in between: the same values.
    proba::variable const Z(omega, laws::binomial({.trials = 100, .p = 0.3}));
    for (std::uint64_t i = 2000; i-- > 0;) {
        proba::outcome const w(omega, g.substream(i));
        (void)Z(w, lever::approximate);
        LEVER_TEST_CHECK(X(w, lever::approximate) == values[i]);
    }
    // Two variables of one law are distinct maps: they differ at some outcome.
    bool differ = false;
    for (std::uint64_t i = 0; i < 100; ++i) {
        proba::outcome const w(omega, g.substream(i));
        differ = differ || X(w, lever::approximate) != Z(w, lever::approximate);
    }
    LEVER_TEST_CHECK(differ && !(X == Z));
    // An outcome reads two words; X(g) is X at a new outcome.
    philox4x64 h(5);
    philox4x64 h2 = h;
    std::int64_t const direct = X(h, lever::approximate);
    LEVER_TEST_CHECK(h.position() == 2);
    LEVER_TEST_CHECK(X(proba::outcome(omega, h2), lever::approximate) == direct);

    // Floating-point expressions: the operations of double, once each.
    proba::space reals;
    proba::variable const U(reals, laws::bernoulli({.p = 0.5}));
    (void)U;

    // The exact draws by inversion, on chosen words. Bernoulli of p = 1/4 over rational: X = 0 iff
    // U < 3/4, decided by the first word: w < 3 · 2^62.
    laws::bernoulli<rational> const quarter({.p = rational(1, 4)});
    std::size_t read = 0;
    LEVER_TEST_CHECK(draw_from(quarter, {0xBFFF'FFFF'FFFF'FFFFull}, read) == 0 && read == 1);
    LEVER_TEST_CHECK(draw_from(quarter, {0xC000'0000'0000'0000ull}, read) == 1 && read == 1);
    // p = 1/3: U < 2/3 straddled by the first word 0xAAAA…AA (2/3 = 0.AAAA…): the next word decides.
    laws::bernoulli<rational> const third({.p = rational(1, 3)});
    LEVER_TEST_CHECK(draw_from(third, {0xAAAA'AAAA'AAAA'AAA9ull}, read) == 0 && read == 1);
    LEVER_TEST_CHECK(draw_from(third, {0xAAAA'AAAA'AAAA'AAABull}, read) == 1 && read == 1);
    LEVER_TEST_CHECK(draw_from(third, {0xAAAA'AAAA'AAAA'AAAAull, 0xAAAA'AAAA'AAAA'AAA9ull}, read) == 0 && read == 2);
    LEVER_TEST_CHECK(draw_from(third, {0xAAAA'AAAA'AAAA'AAAAull, 0xAAAA'AAAA'AAAA'AAABull}, read) == 1 && read == 2);
    // A binomial law of dyadic parameter: every word decides at once, and the words giving k are those
    // of [F(k − 1) 2^64, F(k) 2^64): exactly pmf(k) 2^64 of them.
    laws::binomial<rational> const b({.trials = 3, .p = rational(1, 4)});
    // F = 27/64, 54/64, 63/64, 1.
    std::uint64_t const boundaries[] = {27ull << 58, 54ull << 58, 63ull << 58};
    for (std::int64_t k = 0; k < 3; ++k) {
        std::uint64_t const below[] = {boundaries[k] - 1};
        std::uint64_t const at[] = {boundaries[k]};
        LEVER_TEST_CHECK(draw_from(b, below, read) == k && read == 1);
        LEVER_TEST_CHECK(draw_from(b, at, read) == k + 1 && read == 1);
    }
    // A geometric law of p = 1/2: F(k) = 1 − 2^−(k+1); the word 2^64 − 2^(63−k) gives k + 1.
    laws::geometric<rational> const half({.p = rational(1, 2)});
    for (int k = 0; k < 20; ++k) {
        std::uint64_t const at[] = {~std::uint64_t{0} - ((std::uint64_t{1} << (63 - k)) - 1)};
        LEVER_TEST_CHECK(draw_from(half, at, read) == k + 1 && read == 1);
    }
    for (std::uint64_t i = 0; i < 6; ++i) {
        LEVER_TEST_CHECK(fingerprint_holds(i, true)); // at run time, with the rationals
    }
    return LEVER_TEST_RESULT();
}
