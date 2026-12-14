// Subnormals are kept in the default environment, and their loss is detected when the processor
// flushes them (charter §4.1: "test of subnormals in every job").
#include <lever/notions/core/subnormals.hpp>

#include "../support/check.hpp"
#include "../support/flush.hpp"

int main() {
    LEVER_TEST_CHECK(lever::subnormals_preserved());
#ifdef LEVER_TEST_FLUSH
    auto const saved = lever::test::get_mode();
    lever::test::set_mode(saved | lever::test::flush_bits);
    volatile bool const detected = !lever::subnormals_preserved(); // stored before the restore
    lever::test::set_mode(saved);
    LEVER_TEST_CHECK(detected);
    LEVER_TEST_CHECK(lever::subnormals_preserved());
#endif
    return LEVER_TEST_RESULT();
}
