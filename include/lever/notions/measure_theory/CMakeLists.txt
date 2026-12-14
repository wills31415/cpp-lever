# Measure theory (L4 Constructions, M4 Analysis): measures on the line given by their values on the
# intervals, with exact masses in [0, +∞] (extended_nonnegative<K>); Lebesgue's, counting and Dirac's
# measures, sums, nonnegative multiples, restrictions and images by affine bijections; the
# conformance suite of a measure (design/decisions.md S20). Generic over the theories: it includes
# algebra (M1) and sets and logic (M0), lower strata, and no L3 type.
lever_add_library(measure_theory DOMAIN analysis LEVEL L4 STRATUM M4 DEPENDS algebra sets)
