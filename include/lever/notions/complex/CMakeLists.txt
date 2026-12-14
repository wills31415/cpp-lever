# Complex numbers (L3 Realizations, M2 Numbers): lever::complex<K>, K[i] = K[X]/(X² + 1) over any ring
# of algebra, and over floating-point, certified and computable numbers. Over float and double, each
# part of a product or a quotient is correctly rounded: exact products and sums (fpa, the substrate),
# or exact rational arithmetic (rational, the same stratum: DEPENDS).
lever_add_library(complex DOMAIN numbers LEVEL L3 STRATUM M2 DEPENDS integer rational)
