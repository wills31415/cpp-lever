#include <lever/core/version.hpp>

#include "../support/check.hpp"

#include <string>

static_assert(lever::version.major == LEVER_VERSION_MAJOR);

int main() {
    auto const expected = std::to_string(lever::version.major) + '.' + std::to_string(lever::version.minor)
                        + '.' + std::to_string(lever::version.patch);
    LEVER_TEST_CHECK(expected == LEVER_VERSION_STRING);
    return LEVER_TEST_RESULT();
}
