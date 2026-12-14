// lever::polynomial against SymPy's polynomials (tools/references/polynomial.py, charter §2.2): over ℤ
// sums, differences, products, derivatives, values and powers; over ℚ the Euclidean division, the
// monic gcd and the composition; over 𝔽ₚ (p = 2, 5, 2^61 − 1) products, division, gcd, derivatives.
#include <lever/notions/integer/text.hpp>
#include <lever/modular>
#include <lever/polynomial>
#include <lever/rational>
#include <lever/notions/rational/text.hpp>

#include "../support/check.hpp"
#include "vectors.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string_view>

namespace {

using lever::integer;
using lever::polynomial;
using lever::rational;
namespace vectors = lever::test::polynomial_vectors;

// The coefficients of `text`, by increasing degree, each read by `read`.
template <class K, class Read>
polynomial<K> parse(std::string_view text, Read read) {
    polynomial<K> p;
    std::size_t k = 0;
    while (!text.empty()) {
        std::size_t const space = text.find(' ');
        std::string_view const token = text.substr(0, space);
        p += polynomial<K>::monomial(k++, read(token));
        text = space == std::string_view::npos ? std::string_view() : text.substr(space + 1);
    }
    return p;
}

integer read_integer(std::string_view token) {
    auto const n = lever::from_decimal(token);
    if (!n) {
        std::fprintf(stderr, "invalid vector: %.*s\n", static_cast<int>(token.size()), token.data());
        ++lever::test::failures;
        return 0;
    }
    return *n;
}

rational read_rational(std::string_view token) {
    auto const x = lever::from_decimal<rational>(token);
    if (!x) {
        std::fprintf(stderr, "invalid vector: %.*s\n", static_cast<int>(token.size()), token.data());
        ++lever::test::failures;
        return 0;
    }
    return *x;
}

polynomial<integer> Z(std::string_view text) { return parse<integer>(text, read_integer); }
polynomial<rational> Q(std::string_view text) { return parse<rational>(text, read_rational); }

template <std::uint64_t p>
polynomial<lever::modular<p>> F(std::string_view text) {
    return parse<lever::modular<p>>(text, [](std::string_view token) { return lever::modular<p>(read_integer(token)); });
}

void integers() {
    for (auto const& c : vectors::integer_cases) {
        auto const a = Z(c.a), b = Z(c.b);
        LEVER_TEST_CHECK(a + b == Z(c.sum));
        LEVER_TEST_CHECK(a - b == Z(c.difference));
        LEVER_TEST_CHECK(a * b == Z(c.product));
        LEVER_TEST_CHECK(derivative(a) == Z(c.derivative));
        LEVER_TEST_CHECK(a(integer(c.x)) == read_integer(c.value));
        LEVER_TEST_CHECK(pow(a, c.k) == Z(c.power));
        LEVER_TEST_CHECK(-(-a) == a && a - a == polynomial<integer>());
    }
}

void rationals() {
    for (auto const& c : vectors::rational_cases) {
        auto const a = Q(c.a), b = Q(c.b);
        auto const [q, r] = divide(a, b);
        LEVER_TEST_CHECK(q == Q(c.quotient) && r == Q(c.remainder));
        LEVER_TEST_CHECK(gcd(a, b) == Q(c.gcd));
        LEVER_TEST_CHECK(a(Q(c.c)) == Q(c.composition));
    }
}

template <std::uint64_t p>
void finite_field() {
    int cases = 0;
    for (auto const& c : vectors::finite_cases) {
        if (c.p != p) {
            continue;
        }
        ++cases;
        auto const a = F<p>(c.a), b = F<p>(c.b);
        LEVER_TEST_CHECK(a * b == F<p>(c.product));
        auto const [q, r] = divide(a, b);
        LEVER_TEST_CHECK(q == F<p>(c.quotient) && r == F<p>(c.remainder));
        LEVER_TEST_CHECK(gcd(a, b) == F<p>(c.gcd));
        LEVER_TEST_CHECK(derivative(a) == F<p>(c.derivative));
    }
    LEVER_TEST_CHECK(cases > 0);
}

} // namespace

int main() {
    integers();
    rationals();
    finite_field<2>();
    finite_field<5>();
    finite_field<(std::uint64_t{1} << 61) - 1>();
    std::printf("%zu + %zu + %zu vectors\n", std::size(vectors::integer_cases), std::size(vectors::rational_cases),
                std::size(vectors::finite_cases));
    return LEVER_TEST_RESULT();
}
