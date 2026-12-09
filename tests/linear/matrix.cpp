// lever::matrix against SymPy's matrices over ℚ, 𝔽₇ and 𝔽ₚ (p = 2^61 − 1)
// (tools/references/matrices.py, charter §2.2): rank, reduced row echelon form, determinant, inverse,
// bases of the kernel and the image, solutions of a x = b (or none: solvable, outside_domain), products; shapes from 0 × 0 to
// 7 × 7, full rank or not, with run-time extents.
#include <lever/integer/text.hpp>
#include <lever/linear.hpp>
#include <lever/modular.hpp>
#include <lever/rational.hpp>
#include <lever/rational/text.hpp>

#include "../support/check.hpp"
#include "matrix_vectors.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string_view>

namespace {

using lever::rational;
namespace vectors = lever::test::matrix_vectors;

std::size_t number(std::string_view& text) {
    std::size_t value = 0;
    while (!text.empty() && text.front() >= '0' && text.front() <= '9') {
        value = value * 10 + static_cast<std::size_t>(text.front() - '0');
        text.remove_prefix(1);
    }
    if (!text.empty()) text.remove_prefix(1); // the separator
    return value;
}

template <class K, class Read>
lever::matrix<K> parse(std::string_view text, Read read) {
    std::size_t const rows = number(text), columns = number(text);
    lever::matrix<K> a(rows, columns);
    for (std::size_t i = 0; i < rows; ++i) {
        for (std::size_t j = 0; j < columns; ++j) {
            std::size_t const end = text.find_first_of(" ;");
            a[i, j] = read(text.substr(0, end));
            text = end == std::string_view::npos ? std::string_view() : text.substr(end + 1);
        }
    }
    return a;
}

rational read_rational(std::string_view token) {
    auto const x = lever::from_decimal<rational>(token);
    if (!x) {
        ++lever::test::failures;
        return 0;
    }
    return *x;
}

template <class K>
K read(std::string_view token) {
    if constexpr (std::same_as<K, rational>) {
        return read_rational(token);
    } else {
        auto const n = lever::from_decimal(token);
        if (!n) ++lever::test::failures;
        return K(n ? *n : lever::integer(0));
    }
}

template <class K>
lever::matrix<K> M(std::string_view text) {
    return parse<K>(text, read<K>);
}

template <class K>
bool singular(lever::matrix<K> const& a) {
    try {
        static_cast<void>(inverse(a));
    } catch (lever::outside_domain const&) {
        return true;
    }
    return false;
}

template <class K, std::size_t count>
void check(vectors::case_ const (&cases)[count], char const* field) {
    int index = 0;
    for (auto const& c : cases) {
        auto const a = M<K>(c.a);
        bool ok = rank(a) == static_cast<std::size_t>(c.rank) && rref(a) == M<K>(c.reduced) &&
                  kernel(a) == M<K>(c.kernel) && image(a) == M<K>(c.image);
        if (a.rows() == a.columns()) {
            ok = ok && det(a) == read<K>(c.determinant);
            ok = ok && (c.inverse.empty() ? singular(a) : inverse(a) == M<K>(c.inverse));
        }
        auto const b = M<K>(c.b);
        ok = ok && solvable(a, b) == !c.solution.empty();
        if (c.solution.empty()) {
            bool thrown = false;
            try {
                static_cast<void>(solve(a, b));
            } catch (lever::outside_domain const&) {
                thrown = true;
            }
            ok = ok && thrown;
        } else {
            ok = ok && solve(a, b) == M<K>(c.solution);
        }
        ok = ok && a * M<K>(c.c) == M<K>(c.product);
        if (!ok) {
            std::fprintf(stderr, "%s, case %d: %.*s\n", field, index, static_cast<int>(c.a.size()), c.a.data());
            ++lever::test::failures;
        }
        ++index;
    }
}

} // namespace

int main() {
    check<rational>(vectors::rational_cases, "Q");
    check<lever::modular<7>>(vectors::modular_cases_7, "F7");
    check<lever::modular<2305843009213693951u>>(vectors::modular_cases_2305843009213693951, "F(2^61 - 1)");
    std::printf("%zu matrices\n", std::size(vectors::rational_cases) + std::size(vectors::modular_cases_7) +
                                      std::size(vectors::modular_cases_2305843009213693951));
    return LEVER_TEST_RESULT();
}
