// Semantic set by tests/CMakeLists.txt (enforce, then quick_enforce): the violation must terminate.
#include <lever/core/contract.hpp>

#ifdef _WIN32
#    include <crtdbg.h>
#    include <cstdlib>
#endif

int main() {
#ifdef _WIN32
    // The debug runtime reports abort() in a dialog box that waits for a click: report on stderr.
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
    _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
#endif
    LEVER_PRE(1 + 1 == 3);
    return 0; // reached only if the violation did not terminate
}
