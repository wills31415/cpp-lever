// The library's header is usable on its own and under the default options.
#include <lever/core>

#include "../support/check.hpp"

int main() {
    LEVER_TEST_CHECK(lever::mix(1, 2) != lever::mix(1, 3));   // counter-based mixing: an index, a sample
    return LEVER_TEST_RESULT();
}
