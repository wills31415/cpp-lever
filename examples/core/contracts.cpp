// The core of LEVER (docs/core/README.md): narrow contracts, counter-based mixing, the version.
// Built and run as the test example.core.contracts; it returns nonzero if a result differs.

#include <lever/core.hpp>

#include <cstdint>
#include <cstdio>

namespace {

// A function with a narrow contract: the caller guarantees n > 0. LEVER_PRE checks it according to
// the build (ignore, observe, enforce, quick-enforce); such a function is never noexcept.
double mean(double const* values, int n) {
    LEVER_PRE(n > 0);
    double total = 0.0;
    for (int k = 0; k < n; ++k) {
        total += values[k];
    }
    return total / n;
}

} // namespace

int main() {
    int failures = 0;

    double const values[] = {1.0, 2.0, 3.0, 4.0};
    double const m = mean(values, 4); // mean(values, 0) would violate the contract
    std::printf("mean = %g\n", m);
    failures += m != 2.5;

    // The i-th value of a stream depends on (seed, i) only: drawing in another order, or on
    // another thread, gives the same values.
    std::uint64_t const forward = lever::mix(42, 7);
    std::uint64_t const again = lever::mix(42, 7);
    std::printf("mix(42, 7) = %llu\n", static_cast<unsigned long long>(forward));
    failures += forward != again || forward == lever::mix(42, 8);

    // Flush-to-zero modes break exact results: the library checks them before computing.
    std::printf("subnormals preserved: %s\n", lever::subnormals_preserved() ? "yes" : "no");
    failures += !lever::subnormals_preserved();

    std::printf("LEVER %d.%d.%d\n", lever::version.major, lever::version.minor, lever::version.patch);
    return failures;
}
