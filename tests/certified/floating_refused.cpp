// Must NOT compile under value-changing floating-point options (tests/CMakeLists.txt): certified
// numbers refuse them as core and floating_point_arithmetic do.
#include <lever/certified>

int main() { return 0; }
