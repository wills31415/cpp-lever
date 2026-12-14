// The version of the library: the macros and lever::version agree with each other and with VERSION,
// and the header is usable before anything else (design/decisions.md S62).
#include <lever/version>

#include "../support/check.hpp"

#include <string>

static_assert(lever::version.major == LEVER_VERSION_MAJOR);
static_assert(lever::version.minor == LEVER_VERSION_MINOR);
static_assert(lever::version.patch == LEVER_VERSION_PATCH);

int main() {
    auto const expected = std::to_string(lever::version.major) + '.' + std::to_string(lever::version.minor)
                        + '.' + std::to_string(lever::version.patch);
    LEVER_TEST_CHECK(expected == LEVER_VERSION_STRING);
    return LEVER_TEST_RESULT();
}
