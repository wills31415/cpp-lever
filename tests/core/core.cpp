// The library's header is usable on its own and under the default options.
#include <lever/core.hpp>

#include "../support/check.hpp"

int main() {
    LEVER_TEST_CHECK(lever::version.major >= 0);
    return LEVER_TEST_RESULT();
}
