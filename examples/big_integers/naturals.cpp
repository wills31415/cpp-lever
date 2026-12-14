// The natural numbers of the substrate (docs/big_integers/README.md): without bound, as 64-bit words.
// Built and run as the test example.bigint.naturals; it returns nonzero if a result differs.

#include <lever/big_integers>

#include <cstdio>

int main() {
    using lever::big_integers::natural;
    int failures = 0;

    // 2^128 − 1, then its square: no overflow, ever.
    natural const two_128 = natural(1) << 128;
    natural const m = two_128 - natural(1);
    natural const square = m * m;
    std::printf("(2^128 - 1)^2 = %s\n", lever::big_integers::to_decimal(square).c_str());
    failures += lever::big_integers::to_hex(m) != "ffffffffffffffffffffffffffffffff";

    // Euclidean division: a = q · b + r, r < b.
    auto const [q, r] = lever::big_integers::divide(square, natural(1000003));
    failures += !(q * natural(1000003) + r == square) || !(r < natural(1000003));

    // Read back from text.
    failures += !(lever::big_integers::from_decimal(lever::big_integers::to_decimal(square)) == square);
    return failures;
}
