// Must NOT compile under value-changing floating-point options (tests/CMakeLists.txt): the fpa
// header refuses them as core does.
#include <lever/fpa>

int main() { return 0; }
