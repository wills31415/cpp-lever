// Narrow contracts (charter §4.4, detection level 4): checked according to the build, with the
// four semantics of C++26 contracts. The semantic is fixed per target and must be identical in
// every translation unit; LEVER_PRE will be replaced by `pre` / `contract_assert` once every
// compiler of the CI offers them.
#pragma once

#include <cstdio>
#include <cstdlib>

#define LEVER_CONTRACT_IGNORE 0        // not evaluated
#define LEVER_CONTRACT_OBSERVE 1       // evaluated, a violation is reported and execution goes on
#define LEVER_CONTRACT_ENFORCE 2       // evaluated, a violation is reported then terminates
#define LEVER_CONTRACT_QUICK_ENFORCE 3 // evaluated, a violation terminates at once

#ifndef LEVER_CONTRACT_SEMANTIC
#    ifdef NDEBUG
#        define LEVER_CONTRACT_SEMANTIC LEVER_CONTRACT_IGNORE
#    else
#        define LEVER_CONTRACT_SEMANTIC LEVER_CONTRACT_ENFORCE
#    endif
#endif

#if LEVER_CONTRACT_SEMANTIC < LEVER_CONTRACT_IGNORE || LEVER_CONTRACT_SEMANTIC > LEVER_CONTRACT_QUICK_ENFORCE
#    error "LEVER_CONTRACT_SEMANTIC must be one of the LEVER_CONTRACT_* semantics"
#endif

namespace lever::detail {

inline void report_contract_violation(char const* condition, char const* file, int line) noexcept {
    std::fprintf(stderr, "%s:%d: contract violated: %s\n", file, line, condition);
}

} // namespace lever::detail

// Precondition of a function with a narrow contract. Such a function is never noexcept
// (Lakos rule, charter §4.4).
#if LEVER_CONTRACT_SEMANTIC == LEVER_CONTRACT_IGNORE
// Never evaluated, but odr-used as with C++26 `ignore`: what a precondition calls stays "used".
#    define LEVER_PRE(...) (false ? static_cast<void>(static_cast<bool>(__VA_ARGS__)) : static_cast<void>(0))
#elif LEVER_CONTRACT_SEMANTIC == LEVER_CONTRACT_OBSERVE
#    define LEVER_PRE(...)                                                                        \
        (static_cast<bool>(__VA_ARGS__)                                                           \
             ? static_cast<void>(0)                                                               \
             : ::lever::detail::report_contract_violation(#__VA_ARGS__, __FILE__, __LINE__))
#elif LEVER_CONTRACT_SEMANTIC == LEVER_CONTRACT_ENFORCE
#    define LEVER_PRE(...)                                                                        \
        (static_cast<bool>(__VA_ARGS__)                                                           \
             ? static_cast<void>(0)                                                               \
             : (::lever::detail::report_contract_violation(#__VA_ARGS__, __FILE__, __LINE__),      \
                ::std::abort()))
#else
#    define LEVER_PRE(...) (static_cast<bool>(__VA_ARGS__) ? static_cast<void>(0) : ::std::abort())
#endif
