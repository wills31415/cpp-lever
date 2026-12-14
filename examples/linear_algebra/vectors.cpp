// Kⁿ over any field (docs/linear_algebra/README.md): vectors of rationals, exact.
// Built and run as the test example.linear.vectors; it returns nonzero if a result differs.

#include <lever/linear_algebra>
#include <lever/rational>

#include <cstdio>

int main() {
    using lever::rational;
    int failures = 0;

    lever::vector<rational, 3> const u{1, 2, 3};
    lever::vector<rational, 3> const v{4, 5, 6};

    auto const w = 2 * u - v / 3;                       // exact: no rounding over ℚ
    failures += !(w == lever::vector<rational, 3>{rational(2, 3), rational(7, 3), 4});

    rational const p = dot(u, v);                       // Σ uᵢvᵢ = 32
    failures += !(p == 32);
    std::printf("u · v = 32: %s\n", p == 32 ? "yes" : "no");

    // Kⁿ is a vector space over K by explicit opt-in.
    static_assert(lever::vector_space<lever::vector<rational, 3>, rational>);
    return failures;
}
