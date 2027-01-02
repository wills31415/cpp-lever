// The version of C++ LEVER (design/decisions.md S62). Written from VERSION by the release step
// (ci/circuit.yml, version_templates; template: ci/project/version.hpp.in): do not edit.
//
// Macros and one constant, nothing included and nothing refused: this header compiles under any
// options and from C++17, so that a program may ask the version before it includes anything else.
#pragma once

#define LEVER_VERSION_MAJOR 0
#define LEVER_VERSION_MINOR 6
#define LEVER_VERSION_PATCH 0
#define LEVER_VERSION_STRING "0.6.0"

namespace lever {

// The version, readable at run time as well as at compile time (charter §4.8).
struct version_info {
    int major, minor, patch;
};

inline constexpr version_info version{LEVER_VERSION_MAJOR, LEVER_VERSION_MINOR, LEVER_VERSION_PATCH};

} // namespace lever
