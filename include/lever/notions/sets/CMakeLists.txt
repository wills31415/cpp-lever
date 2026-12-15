# Sets (generic, M0 Logic and sets): intervals of the line, with bounds included, excluded or
# infinite, their membership (a lever::tribool for a number whose comparisons may not be decided,
# hence logic, of the same stratum), inclusion, equality, intersection, convex hull and difference;
# their cartesian products; the finite unions of disjoint sets and the semiring of sets, the family
# on which a measure is given; the conformance suites (design/decisions.md S20, S80).
lever_add_library(sets DOMAIN foundations STRATUM M0 GENERIC DEPENDS logic)
