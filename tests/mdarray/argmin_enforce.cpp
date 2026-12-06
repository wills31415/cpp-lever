// Semantic set by tests/CMakeLists.txt (enforce): lever::argmin of an empty array violates its
// precondition (at least one element, design/decisions.md S22), which must terminate.
#include <lever/mdarray.hpp>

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
    lever::mdarray<double, lever::dims<2>> const a(static_cast<std::size_t>(argc) + 1, 0); // 2 × 0: empty
    return static_cast<int>(lever::argmin(a)[0]); // reached only if the violation did not terminate
}
