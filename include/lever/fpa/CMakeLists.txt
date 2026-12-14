# Floating-point arithmetic (L2, substrate): representation, error-free transformations, directed
# rounding and correctly rounded sums for binary32 and binary64. Uses bigint's double-word product.
lever_add_library(fpa DOMAIN numbers LEVEL L2 STRATUM substrate DEPENDS bigint)
