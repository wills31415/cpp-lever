// Common subexpressions (design/decisions.md S37): a pure function's occurrence repeated in a
// statement, reading the same values, is computed once per element; anything else is computed as
// written. The values are the same bits either way.
#include <lever/elementary_functions>
#include <lever/mdarray>

#include "../support/check.hpp"

#include <cstddef>
#include <type_traits>

namespace {

using vector = lever::mdarray<double, lever::dims<1>>;
namespace md = lever::detail::md;

long calls = 0;

// A pure function for the library's mechanism (lever_pure), counted for the test.
struct counted {
    using lever_pure = void;
    double operator()(double t) const {
        ++calls;
        return t * 3 + 1;
    }
};
// The same, not marked: a function of the user, called at each occurrence.
struct unmarked {
    double operator()(double t) const {
        ++calls;
        return t * 3 + 1;
    }
};

void sharing() {
    std::size_t const n = 8;
    vector x(n), y(n), c(n);
    for (std::size_t k = 0; k < n; ++k) {
        x[k] = static_cast<double>(k) - 3;
        y[k] = static_cast<double>(k) * 0.5;
    }
    auto const f = lever::vectorize(counted{});
    auto const g = lever::vectorize(unmarked{});
    auto const expect = [&](auto const& value, long expected_calls, auto&& statement) {
        calls = 0;
        statement();
        LEVER_TEST_CHECK(calls == expected_calls);
        for (std::size_t k = 0; k < n; ++k) LEVER_TEST_CHECK(c[k] == value(k));
    };
    auto const fx = [&](std::size_t k) { return x[k] * 3 + 1; };
    auto const fy = [&](std::size_t k) { return y[k] * 3 + 1; };
    // Twins: once per element.
    expect([&](std::size_t k) { return fx(k) * fx(k) + y[k]; }, long(n), [&] { c = f(x) * f(x) + y; });
    // Twins at different depths: f(x) / (1 + f(x)).
    expect([&](std::size_t k) { return fx(k) / (1.0 + fx(k)); }, long(n), [&] { c = f(x) / (1.0 + f(x)); });
    // A named expression used twice.
    auto const e = f(x);
    expect([&](std::size_t k) { return fx(k) * fx(k); }, long(n), [&] { c = e * e; });
    // Different operands, an unmarked function: computed as written.
    expect([&](std::size_t k) { return fx(k) * fy(k); }, 2 * long(n), [&] { c = f(x) * f(y); });
    expect([&](std::size_t k) { return fx(k) * fx(k); }, 2 * long(n), [&] { c = g(x) * g(x); });
    // Scalars: the same value shared, two zeros never (their signs may differ); an inner twin is shared
    // even when the outer nodes differ.
    auto const fs = [&](std::size_t k, double s) { return (x[k] + s) * 3 + 1; };
    expect([&](std::size_t k) { return fs(k, 2.0) * fs(k, 2.0); }, long(n), [&] { c = f(x + 2.0) * f(x + 2.0); });
    expect([&](std::size_t k) { return fs(k, 2.0) * fs(k, 3.0); }, 2 * long(n), [&] { c = f(x + 2.0) * f(x + 3.0); });
    expect([&](std::size_t k) { return fs(k, 0.0) * fs(k, -0.0); }, 2 * long(n), [&] { c = f(x + 0.0) * f(x + -0.0); });
    expect([&](std::size_t k) { return (fx(k) + 2.0) * (fx(k) + 3.0); }, long(n), [&] { c = (f(x) + 2.0) * (f(x) + 3.0); });
}

// Only trees that call a pure function are considered: cheap operations keep their vectorized loop.
static_assert(std::is_same_v<md::shared_types<decltype(std::declval<vector const&>() * 2.0 * (std::declval<vector const&>() * 2.0))>,
                             md::type_list<>>);
static_assert(!std::is_same_v<md::shared_types<decltype(lever::exp(std::declval<vector const&>()) *
                                                        lever::exp(std::declval<vector const&>()))>,
                              md::type_list<>>);

// The library's functions: the same bits as computed separately.
void elementary() {
    std::size_t const n = 101;
    vector x(n), c(n);
    for (std::size_t k = 0; k < n; ++k) x[k] = static_cast<double>(k) * 0.1 - 5;
    c = lever::exp(x) / (1.0 + lever::exp(x));
    for (std::size_t k = 0; k < n; ++k) LEVER_TEST_CHECK(c[k] == lever::exp(x[k]) / (1.0 + lever::exp(x[k])));
    // Products only: a product followed by a sum may be fused differently in the test and in the
    // library's loop under the FMA variant (charter §4.1).
    vector d = lever::sin(x) * lever::cos(x) * lever::sin(x);
    for (std::size_t k = 0; k < n; ++k) {
        LEVER_TEST_CHECK(d[k] == lever::sin(x[k]) * lever::cos(x[k]) * lever::sin(x[k]));
    }
}

} // namespace

int main() {
    sharing();
    elementary();
    return LEVER_TEST_RESULT();
}
