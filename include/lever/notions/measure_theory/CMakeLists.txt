# Measure theory (generic, M4 Analysis): measures given by their values on a semiring of sets — the
# intervals of the line, the products of sets —, with exact masses in [0, +∞]
# (extended_nonnegative<K>); Lebesgue's, counting and Dirac's measures, sums, nonnegative multiples,
# restrictions, images by affine bijections, the product measure and its powers, the measure of a
# finite union, the convolution; the conformance suite of a measure (design/decisions.md S20, S80 to S83). Generic over the theories: it includes
# algebra (M1) and sets and logic (M0), lower strata, and no concrete type.
lever_add_library(measure_theory DOMAIN analysis STRATUM M4 GENERIC ALIAS meas DEPENDS algebra sets)
