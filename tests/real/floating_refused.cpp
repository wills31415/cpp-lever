// Must NOT compile under value-changing floating-point options (tests/CMakeLists.txt): real numbers
// refuse them as core and floating_point_arithmetic do.
#include <lever/real>

int main() { return 0; }
