// Linked into every test executable built for Linux (tests/CMakeLists.txt): a test that terminates
// leaves no core dump. An abort is the expected end of the tests of contracts and of refused
// environments, and the kernel hands each core dump to the system's handler: about half a second on
// the CI's runners, and a queue that saturates the machine when hundreds of aborts follow one
// another (the step that repeats the changed tests, issue #155). A process that is not dumpable
// starts no handler; nothing reads the core dumps of the tests anyway.
#include <sys/prctl.h>

namespace {

struct no_core_dump {
    no_core_dump() { prctl(PR_SET_DUMPABLE, 0); }
};

no_core_dump const installed;

} // namespace
