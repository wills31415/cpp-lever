// The natural numbers of the substrate (docs/bigint/README.md): without bound, as 64-bit words.
// Built and run as the test example.bigint.naturals; it returns nonzero if a result differs.

#include <lever/bigint.hpp>
#include <lever/bigint/text.hpp>

#include <cstdio>

int main() {
    using lever::bigint::natural;
    int failures = 0;

    // 2^128 − 1, then its square: no overflow, ever.
    natural const two_128 = natural(1) << 128;
    natural const m = two_128 - natural(1);
    natural const square = m * m;
    std::printf("(2^128 - 1)^2 = %s\n", lever::bigint::to_decimal(square).c_str());
    failures += lever::bigint::to_hex(m) != "ffffffffffffffffffffffffffffffff";

    // Euclidean division: a = q · b + r, r < b.
    auto const [q, r] = lever::bigint::divide(square, natural(1000003));
    failures += !(q * natural(1000003) + r == square) || !(r < natural(1000003));

    // Read back from text.
    failures += !(lever::bigint::from_decimal(lever::bigint::to_decimal(square)) == square);
    return failures;
}
