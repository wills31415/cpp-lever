# Probability laws (M5 Branches): the laws as objects — probability measures on the
# line with their masses or densities, distribution functions, quantiles and moments — over double
# (approximate, with published bounds) and over an exact ordered field (lever::rational: exact, and
# then measures of measure_theory); random variables on a probability space, drawn at its outcomes.
# Draws through random (M3), the special functions (M4), measure_theory (M4), sets (M0), the numbers
# of combinatorics (M3: binomial coefficients) and the substrate: all of lower strata
# (design/decisions.md S23, S63).
lever_add_library(probability DOMAIN probability STRATUM M5 ALIAS proba
    DEPENDS algebra big_integers combinatorics elementary_functions floating_point_arithmetic generators
            measure_theory random sets special_functions)
