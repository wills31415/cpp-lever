# Floating-point arithmetic (N2, substrate): representation, error-free transformations, directed
# rounding and correctly rounded sums for binary32 and binary64. Uses bigint's double-word product.
lever_add_library(fpa LEVEL N2 STRATUM substrate DEPENDS bigint)
