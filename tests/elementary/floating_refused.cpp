// Must NOT compile under value-changing floating-point options (tests/CMakeLists.txt): the
// elementary functions refuse them as core and fpa do.
#include <lever/elementary.hpp>

int main() { return 0; }
