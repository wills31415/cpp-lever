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
    LEVER_PRE(counted(false)); // ignored: neither evaluated nor reported
    LEVER_TEST_CHECK(evaluations == 0);
    return LEVER_TEST_RESULT();
}
