# Probability laws (L3 Realizations, M6 Randomness): the laws as objects — probability measures on the
# line with their masses or densities, distribution functions, quantiles and moments — over double
# (approximate, with published bounds) and over an exact ordered field (lever::rational: exact, and
# then measures of measure_theory); random variables on a probability space, drawn at its outcomes.
# Draws through random (M3), the special functions (M4), measure_theory (M4), sets (M0) and the
# substrate: all of lower strata (design/decisions.md S23, S63).
lever_add_library(probability DOMAIN probability LEVEL L3 STRATUM M6
    DEPENDS algebra bigint elementary fpa generators measure_theory random sets special)
