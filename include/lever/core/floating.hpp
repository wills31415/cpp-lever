// Compiler options never break a guarantee silently (charter §4.1). The options that a compiler
// makes detectable are refused here; the others are covered by local protection and by the
// floating-point options tests of the CI.
#pragma once

#if defined(__FAST_MATH__)
#    error "C++ LEVER refuses -ffast-math: it breaks the guarantees of exact and certified results"
#endif
#if defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__
#    error "C++ LEVER refuses -ffinite-math-only: NaN and infinities are part of the IEEE 754 semantics"
#endif
#if defined(__ASSOCIATIVE_MATH__)
#    error "C++ LEVER refuses -fassociative-math: it changes the results of compensated algorithms"
#endif
#if defined(__RECIPROCAL_MATH__)
#    error "C++ LEVER refuses -freciprocal-math: it breaks correct rounding"
#endif
#if defined(__NO_SIGNED_ZEROS__)
#    error "C++ LEVER refuses -fno-signed-zeros: signed zeros are part of the IEEE 754 semantics"
#endif
#if defined(_M_FP_FAST)
#    error "C++ LEVER refuses /fp:fast: it breaks the guarantees of exact and certified results"
#endif
