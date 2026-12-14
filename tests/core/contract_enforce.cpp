// Semantic set by tests/CMakeLists.txt (enforce, then quick_enforce): the violation must terminate.
#include <lever/notions/core/contract.hpp>

int main() {
    LEVER_PRE(1 + 1 == 3);
    return 0; // reached only if the violation did not terminate
}
