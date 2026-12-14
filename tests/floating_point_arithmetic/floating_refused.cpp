// Must NOT compile under value-changing floating-point options (tests/CMakeLists.txt): the floating_point_arithmetic
// header refuses them as core does.
#include <lever/floating_point_arithmetic>

int main() { return 0; }
