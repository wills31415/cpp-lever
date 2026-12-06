// Subnormals are kept in the default environment, and their loss is detected when the processor
// flushes them (charter §4.1: "test of subnormals in every job").
#include <lever/core/subnormals.hpp>

#include "../support/check.hpp"

#if defined(__x86_64__) || defined(_M_X64)
#    include <xmmintrin.h>
#    define LEVER_TEST_FLUSH 1
namespace {
unsigned get_mode() { return _mm_getcsr(); }
void set_mode(unsigned mode) { _mm_setcsr(mode); }
unsigned constexpr flush_bits = 0x8040u; // MXCSR: FTZ (bit 15) and DAZ (bit 6)
} // namespace
#elif defined(__aarch64__)
#    include <cstdint>
#    define LEVER_TEST_FLUSH 1
namespace {
std::uint64_t get_mode() {
    std::uint64_t fpcr;
    __asm__ __volatile__("mrs %0, fpcr" : "=r"(fpcr));
    return fpcr;
}
void set_mode(std::uint64_t fpcr) { __asm__ __volatile__("msr fpcr, %0" : : "r"(fpcr)); }
std::uint64_t constexpr flush_bits = std::uint64_t{1} << 24; // FPCR.FZ
} // namespace
#endif

int main() {
    LEVER_TEST_CHECK(lever::subnormals_preserved());
#ifdef LEVER_TEST_FLUSH
    auto const saved = get_mode();
    set_mode(saved | flush_bits);
    bool const detected = !lever::subnormals_preserved();
    set_mode(saved);
    LEVER_TEST_CHECK(detected);
    LEVER_TEST_CHECK(lever::subnormals_preserved());
#endif
    return LEVER_TEST_RESULT();
}
