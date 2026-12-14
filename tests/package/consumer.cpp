#include <lever/core>
#include <lever/version>

#include <cstdio>

int main() {
    std::printf("C++ LEVER %s\n", LEVER_VERSION_STRING);
    return lever::version.major == LEVER_VERSION_MAJOR ? 0 : 1;
}
