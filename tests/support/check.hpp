// Minimal test support: a failed check is reported and the test exits with a failure status.
#pragma once

#include <cstdio>

namespace lever::test {

inline int failures = 0;

inline void report(bool ok, char const* expression, char const* file, int line) {
    if (!ok) {
        std::fprintf(stderr, "%s:%d: check failed: %s\n", file, line, expression);
        ++failures;
    }
}

} // namespace lever::test

#define LEVER_TEST_CHECK(...) ::lever::test::report(static_cast<bool>(__VA_ARGS__), #__VA_ARGS__, __FILE__, __LINE__)
#define LEVER_TEST_RESULT() (::lever::test::failures == 0 ? 0 : 1)
