// Linked into every test executable built with MSVC (tests/CMakeLists.txt): the debug C runtime
// reports abort() and its own errors in a dialog box that waits for a click, so a test that must
// terminate would hang until killed. Report on stderr instead, before main.
#include <crtdbg.h>
#include <cstdlib>

namespace {

struct report_on_stderr {
    report_on_stderr() {
        _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
        _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
        _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
    }
};

report_on_stderr const installed;

} // namespace
