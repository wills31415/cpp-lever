# Special functions (M4 Analysis): erf, erfc, their inverses, lgamma, tgamma,
# digamma, the incomplete gamma and beta functions and their inverses, beta, lbeta and cyl_bessel_i for
# float and double, approximate with published bounds. Built on the elementary functions (same
# stratum: declared) and the substrate.
lever_add_library(special_functions DOMAIN analysis STRATUM M4
    DEPENDS elementary_functions floating_point_arithmetic)
