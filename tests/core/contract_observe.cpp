// Semantic set by tests/CMakeLists.txt.
#include <lever/notions/core/contract.hpp>

#include "../support/check.hpp"

namespace {
int evaluations = 0;
bool counted(bool value) {
    ++evaluations;
    return value;
}
} // namespace

int main() {
    LEVER_PRE(counted(true));
    LEVER_PRE(counted(false)); // reported on stderr, execution goes on
    LEVER_TEST_CHECK(evaluations == 2);
    return LEVER_TEST_RESULT();
}
