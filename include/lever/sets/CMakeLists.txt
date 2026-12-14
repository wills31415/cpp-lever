# Sets (L1 Theories, M0 Logic and sets): intervals of the line, with bounds included, excluded or
# infinite, their membership (a lever::tribool for a number whose comparisons may not be decided,
# hence DEPENDS logic, of the same stratum), inclusion, equality, intersection and convex hull; the
# conformance suite of the operations on sets (design/decisions.md S20).
lever_add_library(sets DOMAIN foundations LEVEL L1 STRATUM M0 DEPENDS logic)
