// Must NOT compile under value-changing floating-point options (tests/CMakeLists.txt): real numbers
// refuse them as core and fpa do.
#include <lever/real.hpp>

int main() { return 0; }
