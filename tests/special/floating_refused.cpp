// Must NOT compile under value-changing floating-point options (tests/CMakeLists.txt): the special
// functions refuse them as core, fpa and the elementary functions do.
#include <lever/special.hpp>

int main() { return 0; }
