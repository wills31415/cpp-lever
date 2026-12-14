// Which version of C++ LEVER is this? <lever/version> answers before anything else is included: it
// brings macros for the preprocessor and a constant for the program, and refuses nothing.
//
// Built and run as the test example.version.which.
#include <lever/version>

#include <cstdio>

#if LEVER_VERSION_MAJOR == 0
// Before 1.0.0 every minor version may change the interface: a program may want to say so.
#    define STABLE_INTERFACE 0
#else
#    define STABLE_INTERFACE 1
#endif

int main() {
    std::printf("C++ LEVER %s (%d.%d.%d), interface %s\n", LEVER_VERSION_STRING, lever::version.major,
                lever::version.minor, lever::version.patch, STABLE_INTERFACE ? "stable" : "not stable yet");
    bool const agree = lever::version.major == LEVER_VERSION_MAJOR && lever::version.minor == LEVER_VERSION_MINOR &&
                       lever::version.patch == LEVER_VERSION_PATCH;
    return agree ? 0 : 1;
}
