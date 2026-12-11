// Certified numbers (N3 Realizations, M2 Numbers): lever::certified<float> and
// lever::certified<double>, real numbers known by enclosures rounded outward, with +, −, ×, ÷, sqrt,
// abs, min, max, three-valued comparisons (lever::tribool) and the correct rounding when decided
// (design/decisions.md S14). The elementary functions apply to them with <lever/elementary.hpp>, in
// any order (the protocol of enclosures, S53); the named constants with this header
// (lever::numbers::pi_v<certified<double>>).
#pragma once

#include <lever/certified/certified.hpp>
