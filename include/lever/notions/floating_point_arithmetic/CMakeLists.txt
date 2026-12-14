# Floating-point arithmetic (substrate): representation, error-free transformations, directed
# rounding and correctly rounded sums for binary32 and binary64. Uses big_integers's double-word product.
lever_add_library(floating_point_arithmetic DOMAIN numbers STRATUM substrate ALIAS fpa
    DEPENDS big_integers)
