// What floating_point_arithmetic's guarantees rest on, and how they survive the compiler's options and the run-time
// environment (charter §4.1; design/decisions.md S10). Every result of floating_point_arithmetic is the one IEEE 754
// prescribes for binary32 and binary64, rounded to nearest by the processor's default mode; three
// things could change it, and each is handled here.
//
// 1. Value-changing options. Those a compiler makes detectable are refused at compile time
//    (<lever/notions/core/floating.hpp>: -ffast-math, -ffinite-math-only, and with GCC
//    -fassociative-math, -freciprocal-math, -fno-signed-zeros; /fp:fast with MSVC). Clang does
//    not announce -fassociative-math, -freciprocal-math, -fno-signed-zeros, -fno-trapping-math nor
//    -ffp-contract=fast: every floating_point_arithmetic header is a protected region (LEVER_FPA_PROTECTED_BEGIN and
//    _END) whose code keeps the precise semantics whatever the command line says, and the CI
//    compiles the floating_point_arithmetic tests a second time under these options (label floating-options).
//    - Clang: `#pragma float_control(precise, on, push)` clears the fast-math flags of every
//      operation written in the region (they are recorded per operation, so they stay cleared
//      once inlined into code compiled with the options); it also allows contraction within an
//      expression, hence `#pragma clang fp contract(off)` after it. The pop at the end restores the
//      includer's settings, contraction included.
//    - MSVC: `#pragma float_control(precise, on, push)` and `#pragma fp_contract(off)`; the
//      float_control stack does not hold fp_contract, so the end restores it from _M_FP_CONTRACT
//      (defined under /fp:contract). fenv_access is not needed: floating_point_arithmetic neither reads nor changes the
//      floating-point environment (the subnormal check below works through volatile values).
//    - GCC has no such pragma that keeps inlining (`#pragma GCC optimize` prevents it): its
//      value-changing options are all detectable, and refused.
// 2. Contraction of a product into a fused multiply-add. Under -ffp-contract=fast, LLVM's code
//    generator fuses a product and an addition whatever the pragma says (measured with Apple
//    Clang 21: `a * b + c` written under `fp contract(off)` becomes vfmadd), and GCC fuses
//    them too. A product whose rounded value an algorithm relies on therefore goes through
//    detail::unfused_mul, which hides the product from the optimizer (an empty asm statement that
//    claims to change it), so that nothing fuses through it, at no cost in instructions. MSVC has
//    no inline assembly on x86-64; there the fp_contract pragma of the region is honoured.
// 3. Excess precision (x87): every operation must be evaluated in the type of its operands,
//    FLT_EVAL_METHOD == 0; refused at compile time otherwise.
//
// At run time, a processor that flushes subnormal numbers to zero (FTZ/DAZ, charter §4.1) breaks
// the exactness of the error-free transformations and the correct rounding of the directed
// operations. Every public function of floating_point_arithmetic checks it (detail::require_subnormals): the environment
// is examined once per program, at the first call, and when it flushes, floating_point_arithmetic refuses to run (the
// program terminates with a message); the later calls cost a load and a branch. Representation
// and sums, although written on bit patterns and integers, check too: the compiler itself assumes
// gradual underflow, and LLVM turns a test of the bits (x's magnitude is zero) into a
// floating-point comparison, which a processor that reads subnormals as zero gets wrong (measured
// with Apple Clang 21 at -O2: successor(2^−1074) gave 2^−1074). Internal calls go through the
// unchecked functions of namespace detail. The rounding mode is assumed to be the default one (to
// nearest, ties to even), which floating_point_arithmetic never changes (charter §4.8).
#pragma once

#include <lever/notions/core/floating.hpp>
#include <lever/notions/core/subnormals.hpp>

#include <cstdio>
#include <cstdlib>
#include <limits>
#include <type_traits>

#if defined(__FLT_EVAL_METHOD__) && __FLT_EVAL_METHOD__ != 0
#    error "C++ LEVER refuses excess precision (FLT_EVAL_METHOD != 0, x87): operations must round to their own type"
#endif

static_assert(std::numeric_limits<float>::is_iec559 && std::numeric_limits<float>::digits == 24 &&
                  std::numeric_limits<double>::is_iec559 && std::numeric_limits<double>::digits == 53,
              "C++ LEVER needs float and double to be IEEE 754 binary32 and binary64");

// The protected region of an floating_point_arithmetic header (point 1 above): precise semantics and no contraction
// between BEGIN and END, the includer's settings before and after.
#if defined(__clang__)
#    define LEVER_FPA_PROTECTED_BEGIN                                                             \
        _Pragma("float_control(precise, on, push)") _Pragma("clang fp contract(off)")
#    define LEVER_FPA_PROTECTED_END _Pragma("float_control(pop)")
#elif defined(_MSC_VER)
#    define LEVER_FPA_PROTECTED_BEGIN __pragma(float_control(precise, on, push)) __pragma(fp_contract(off))
#    if defined(_M_FP_CONTRACT)
#        define LEVER_FPA_PROTECTED_END __pragma(float_control(pop)) __pragma(fp_contract(on))
#    else
#        define LEVER_FPA_PROTECTED_END __pragma(float_control(pop)) __pragma(fp_contract(off))
#    endif
#else
#    define LEVER_FPA_PROTECTED_BEGIN
#    define LEVER_FPA_PROTECTED_END
#endif

// A function kept out of line: a rare path that must not prevent the inlining of its caller.
#if defined(_MSC_VER) && !defined(__clang__)
#    define LEVER_FPA_NOINLINE __declspec(noinline)
#else
#    define LEVER_FPA_NOINLINE [[gnu::noinline]]
#endif

// A fused multiply-add instruction in the target (x86-64 with FMA, every ARM64), used through
// __builtin_fma; MSVC, without that builtin, always takes the path without it (same bits).
#if (defined(__FMA__) || defined(__aarch64__)) && (defined(__GNUC__) || defined(__clang__))
#    define LEVER_FPA_HARDWARE_FMA 1
#else
#    define LEVER_FPA_HARDWARE_FMA 0
#endif

LEVER_FPA_PROTECTED_BEGIN

namespace lever::floating_point_arithmetic::detail {

// The value, opaque to the optimizer: nothing is fused or reassociated through it. Without effect
// in constant evaluation, which never fuses.
template <class T>
constexpr T opaque(T value) noexcept {
#if defined(__GNUC__) || defined(__clang__)
    if (!std::is_constant_evaluated()) {
#    if defined(__x86_64__) || defined(__i386__)
        __asm__("" : "+x"(value));
#    elif defined(__aarch64__)
        __asm__("" : "+w"(value));
#    else
        __asm__("" : "+m"(value));
#    endif
    }
#endif
    return value;
}

// The product rounded exactly once, never fused into a fused multiply-add (point 2 above).
template <class T>
constexpr T unfused_mul(T a, T b) noexcept {
    return opaque(a * b);
}

[[noreturn]] LEVER_FPA_NOINLINE inline void refuse_flushed_subnormals() noexcept {
    std::fputs("C++ LEVER refuses to run: the floating-point environment flushes subnormal numbers to zero "
               "(FTZ/DAZ), which breaks exact and correctly rounded results (charter 4.1)\n",
               stderr);
    std::abort();
}

// The run-time check of the environment, once per program (at the first call of a function that
// depends on it): later changes of the mode are not seen, a declared limit (S10).
inline void require_subnormals_at_run_time() noexcept {
    static bool const preserved = ::lever::subnormals_preserved();
    if (!preserved) {
        refuse_flushed_subnormals();
    }
}

// The same, callable from a constexpr function: constant evaluation is exact IEEE arithmetic, with
// subnormals, and needs no check.
constexpr void require_subnormals() noexcept {
    if (!std::is_constant_evaluated()) {
        require_subnormals_at_run_time();
    }
}

} // namespace lever::floating_point_arithmetic::detail

LEVER_FPA_PROTECTED_END
