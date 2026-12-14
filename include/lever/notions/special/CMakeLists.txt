# Special functions (L3 Realizations, M4 Analysis): erf, erfc, their inverses, lgamma, tgamma,
# digamma, the incomplete gamma and beta functions and their inverses, beta, lbeta and cyl_bessel_i for
# float and double, approximate with published bounds. Built on the elementary functions (same
# stratum: declared) and the substrate.
lever_add_library(special DOMAIN analysis LEVEL L3 STRATUM M4 DEPENDS elementary fpa)
