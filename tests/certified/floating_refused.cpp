// Must NOT compile under value-changing floating-point options (tests/CMakeLists.txt): certified
// numbers refuse them as core and fpa do.
#include <lever/certified>

int main() { return 0; }
