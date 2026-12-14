// Must NOT compile under value-changing floating-point options (tests/CMakeLists.txt): the
// elementary functions refuse them as core and floating_point_arithmetic do.
#include <lever/elementary_functions>

int main() { return 0; }
