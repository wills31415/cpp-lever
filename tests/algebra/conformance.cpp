// The conformance suites accept a true structure and catch a false one with its counterexample.
#include <lever/notions/algebra/conformance.hpp>

#include "../support/check.hpp"
#include "../support/conformance.hpp"

#include <cstdint>
#include <string>

namespace {

// Z/nZ: a field when n is prime (7), only a commutative ring otherwise (6: 2 has no inverse).
template <int n>
struct modular {
    using lever_structure = lever::structures::field; // true for 7, a false claim for 6
    int v = 0;
    modular() = default;
    modular(int x) : v(((x % n) + n) % n) {}
    friend modular operator+(modular a, modular b) { return a.v + b.v; }
    friend modular operator-(modular a, modular b) { return a.v - b.v; }
    friend modular operator-(modular a) { return -a.v; }
    friend modular operator*(modular a, modular b) { return a.v * b.v; }
    friend modular operator/(modular a, modular b) {
        for (int x = 1; x < n; ++x)
            if ((b.v * x) % n == 1) return a * modular(x);
        return modular(0); // no inverse: the claim to be a field is false
    }
    friend bool operator==(modular, modular) = default;
};

template <int n>
modular<n> sample(std::uint64_t u) {
    return modular<n>(static_cast<int>(u % n));
}

} // namespace

int main() {
    auto const field7 = lever::conformance::check_field<modular<7>>(sample<7>);
    LEVER_TEST_CHECK(field7.passed);
    LEVER_TEST_CHECK(field7.cases == 256);

    auto const ring7 = lever::conformance::check_commutative_ring<modular<7>>(sample<7>, {.cases = 64, .seed = 1});
    LEVER_TEST_CHECK(ring7.passed && ring7.cases == 64);

    // Z/6Z is a commutative ring but not a field: the suite finds a counterexample.
    auto const ring6 = lever::conformance::check_commutative_ring<modular<6>>(sample<6>);
    LEVER_TEST_CHECK(ring6.passed);
    auto const field6 = lever::conformance::check_field<modular<6>>(sample<6>);
    LEVER_TEST_CHECK(!field6.passed);
    LEVER_TEST_CHECK(lever::test::failure(field6).find("a * (1 / a) = 1") != std::string::npos ||
                     lever::test::failure(field6).find("(a / b) * b = a") != std::string::npos);

    // Same seed, same verdict and same counterexample (charter R1).
    auto const again = lever::conformance::check_field<modular<6>>(sample<6>);
    LEVER_TEST_CHECK(lever::test::failure(again) == lever::test::failure(field6) && again.cases == field6.cases);
    return LEVER_TEST_RESULT();
}
