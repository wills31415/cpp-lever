// Switching the processor to the modes that flush subnormal numbers to zero (FTZ and DAZ), for the
// tests of charter §4.1. LEVER_TEST_FLUSH is defined where the tests can switch the mode (x86-64,
// ARM64).
//
// The compiler does not know that the mode changes floating-point results (GCC ignores
// FENV_ACCESS): a computation meant to run under the flushing mode must store its result in a
// volatile before the mode is restored (design/ci-incidents.md, 2026-12-06), and set_mode puts a
// barrier on each side of the switch.
#pragma once

#if defined(__x86_64__) || defined(_M_X64)
#    include <xmmintrin.h>
#    define LEVER_TEST_FLUSH 1
namespace lever::test {
using flush_mode = unsigned;
inline flush_mode get_mode() { return _mm_getcsr(); }
inline void switch_mode(flush_mode mode) { _mm_setcsr(mode); }
inline constexpr flush_mode flush_bits = 0x8040u; // MXCSR: FTZ (bit 15) and DAZ (bit 6)
} // namespace lever::test
#elif defined(__aarch64__)
#    include <cstdint>
#    define LEVER_TEST_FLUSH 1
namespace lever::test {
using flush_mode = std::uint64_t;
inline flush_mode get_mode() {
    std::uint64_t fpcr;
    __asm__ __volatile__("mrs %0, fpcr" : "=r"(fpcr));
    return fpcr;
}
inline void switch_mode(flush_mode fpcr) { __asm__ __volatile__("msr fpcr, %0" : : "r"(fpcr) : "memory"); }
inline constexpr flush_mode flush_bits = std::uint64_t{1} << 24; // FPCR.FZ
} // namespace lever::test
#endif

#ifdef LEVER_TEST_FLUSH
#    if defined(_MSC_VER) && !defined(__clang__)
#        include <intrin.h>
#    endif
namespace lever::test {
inline void set_mode(flush_mode mode) {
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
} // namespace lever::test
#endif
