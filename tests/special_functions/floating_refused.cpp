// Must NOT compile under value-changing floating-point options (tests/CMakeLists.txt): the special
// functions refuse them as core, floating_point_arithmetic and the elementary functions do.
#include <lever/special_functions>

int main() { return 0; }
