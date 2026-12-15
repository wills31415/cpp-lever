// Semantic set by tests/CMakeLists.txt (enforce): s(3) on a permutation of {0, 1, 2} violates the
// precondition of operator(), which must terminate.
#include <lever/combinatorics>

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
    lever::permutation const s{2, 0, 1};
    std::size_t const i = static_cast<std::size_t>(argc) + 2; // 3 at run time: not a constant the compiler sees
    return static_cast<int>(s(i));
}
