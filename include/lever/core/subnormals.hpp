// Subnormal numbers flushed to zero at run time (charter §4.1): flush-to-zero and
// denormals-are-zero modes (set by -ffast-math through crtfastmath.o, by a library or by hand)
// break exact and certified results. They cannot be seen at compile time: they are checked at run
// time, once, before any exact or certified function, which then refuses to run.
#pragma once

#include <limits>

namespace lever {

// True when the floating-point environment keeps subnormal numbers: results are not flushed to
// zero (FTZ) and subnormal operands are not read as zero (DAZ).
[[nodiscard]] inline bool subnormals_preserved() noexcept {
    // volatile: computed at run time, in the current floating-point environment.
    volatile double const smallest_normal = std::numeric_limits<double>::min();
    volatile double const smallest_subnormal = std::numeric_limits<double>::denorm_min();
    double const halved = smallest_normal / 2.0;                   // flushed to zero under FTZ
    bool const operand_kept = smallest_subnormal * 2.0 != 0.0;     // read as zero under DAZ
    return halved != 0.0 && operand_kept;
}

} // namespace lever
