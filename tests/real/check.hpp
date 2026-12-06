// Support of the real tests: bit patterns, exceptions, and the balls of a real (the library's access,
// never a user's).
#pragma once

#include <lever/real.hpp>

#include <bit>
#include <cstdint>

namespace lever::test {

inline double as_double(std::uint64_t bits) { return std::bit_cast<double>(bits); }
inline std::uint64_t bits_of(double x) { return std::bit_cast<std::uint64_t>(x); }
inline std::uint32_t bits_of(float x) { return std::bit_cast<std::uint32_t>(x); }

// Whether f() throws E.
template <class E, class Function>
bool throws(Function f) {
    try {
        static_cast<void>(f());
    } catch (E const&) {
        return true;
    }
    return false;
}

// The read of x in binary64, as bits; 1 (a NaN pattern never read) when it throws.
inline std::uint64_t read64(real const& x) {
    try {
        return bits_of(static_cast<double>(x));
    } catch (...) {
        return 0x7ff8'0000'0000'0001u;
    }
}

inline std::uint32_t read32(real const& x) {
    try {
        return bits_of(static_cast<float>(x));
    } catch (...) {
        return 0x7fc0'0001u;
    }
}

// The ball of x at a level is exact (radius 0).
inline bool exact_at(real const& x, int level) {
    return lever::detail::reals::real_access::evaluate(x, level).is_exact();
}

} // namespace lever::test
