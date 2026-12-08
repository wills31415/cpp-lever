// LEVER_LIFETIMEBOUND: the result borrows this parameter (design/decisions.md S26, net N1; S39).
//
//     template <class A> auto view_of(A const& a LEVER_LIFETIMEBOUND);
//
// Clang ([[clang::lifetimebound]]) and MSVC ([[msvc::lifetimebound]], under its code analysis) then
// warn when the result outlives the argument: `return a + a;` of a local array, a named expression of
// a temporary view. A net, not a proof: a parameter, an aggregate or a lambda escape it, GCC sees
// nothing; the checked mode and AddressSanitizer catch the rest.
#pragma once

#if defined(__has_cpp_attribute)
#    if __has_cpp_attribute(clang::lifetimebound)
#        define LEVER_LIFETIMEBOUND [[clang::lifetimebound]]
#    elif __has_cpp_attribute(msvc::lifetimebound)
#        define LEVER_LIFETIMEBOUND [[msvc::lifetimebound]]
#    endif
#endif
#ifndef LEVER_LIFETIMEBOUND
#    define LEVER_LIFETIMEBOUND
#endif
