# Complex numbers (M2 Numbers): lever::complex<K>, K[i] = K[X]/(X² + 1) over any ring
# of algebra, and over floating-point, certified and computable numbers. Over float and double, each
# part of a product or a quotient is correctly rounded: exact products and sums (floating_point_arithmetic, the substrate),
# or exact rational arithmetic (rational).
lever_add_library(complex DOMAIN numbers STRATUM M2
    DEPENDS algebra floating_point_arithmetic rational)
