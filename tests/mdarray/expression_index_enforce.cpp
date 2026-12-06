// Semantic set by tests/CMakeLists.txt (enforce): (a + a)[i, 3] on a 2 × 3 array names a position
// outside the second dimension, a violation of the narrow contract of a section (design/decisions.md
// S22), which must terminate.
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
    auto [i] = lever::axis<1>();
    lever::mdarray<double, lever::dims<2>> const a(2, 3);
    lever::mdarray<double, lever::dims<1>> column(2);
    std::size_t const outside = static_cast<std::size_t>(argc) + 2; // 3, unknown to the compiler
    column[i] = (a + a)[i, outside];                                 // reached only if the violation did not terminate
    return static_cast<int>(column[0]);
}
