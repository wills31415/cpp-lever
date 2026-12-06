// Subnormals are kept in the default environment, and their loss is detected when the processor
// flushes them (charter §4.1: "test of subnormals in every job").
#include <lever/core/subnormals.hpp>

#include "../support/check.hpp"

#if defined(__x86_64__) || defined(_M_X64)
#    include <xmmintrin.h>
#    define LEVER_TEST_FLUSH 1
namespace {
unsigned get_mode() { return _mm_getcsr(); }
void switch_mode(unsigned mode) { _mm_setcsr(mode); }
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
void switch_mode(std::uint64_t fpcr) { __asm__ __volatile__("msr fpcr, %0" : : "r"(fpcr) : "memory"); }
std::uint64_t constexpr flush_bits = std::uint64_t{1} << 24; // FPCR.FZ
} // namespace
#endif

#ifdef LEVER_TEST_FLUSH
#    if defined(_MSC_VER) && !defined(__clang__)
#        include <intrin.h>
#    endif
namespace {
// The compiler does not know that the mode changes floating-point results: without a barrier,
// GCC moves the (volatile) reads of the check across the mode switch.
void set_mode(decltype(get_mode()) mode) {
#    if defined(_MSC_VER) && !defined(__clang__)
    _ReadWriteBarrier();
    switch_mode(mode);
    _ReadWriteBarrier();
#    else
    __asm__ __volatile__("" ::: "memory");
    switch_mode(mode);
    __asm__ __volatile__("" ::: "memory");
#    endif
}
} // namespace
#endif

int main() {
    LEVER_TEST_CHECK(lever::subnormals_preserved());
#ifdef LEVER_TEST_FLUSH
    auto const saved = get_mode();
    set_mode(saved | flush_bits);
    volatile bool const detected = !lever::subnormals_preserved(); // stored before the restore
    set_mode(saved);
    LEVER_TEST_CHECK(detected);
    LEVER_TEST_CHECK(lever::subnormals_preserved());
#endif
    return LEVER_TEST_RESULT();
}
