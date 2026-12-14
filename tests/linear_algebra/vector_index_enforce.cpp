// Semantic set by tests/CMakeLists.txt (enforce): v[3] on a vector of dimension 3 violates the
// precondition of operator[], which must terminate.
#include <lever/linear_algebra>

#include "../support/modular.hpp"

#ifdef _WIN32
#    include <crtdbg.h>
#    include <cstdlib>
#endif

#include <cstddef>

int main(int argc, char**) {
#ifdef _WIN32
    // The debug runtime reports abort() in a dialog box that waits for a click: report on stderr.
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
#endif
    lever::vector<lever::test::modular<7>, 3> const v{1, 2, 3};
    std::size_t const i = static_cast<std::size_t>(argc) + 2; // 3, unknown to the compiler
    return v[i].v; // reached only if the violation did not terminate
}
