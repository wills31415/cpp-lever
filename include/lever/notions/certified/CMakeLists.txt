# Certified numbers (M2 Numbers): lever::certified<F>, a real number known by an
# enclosure of binary floating-point numbers, rounded outward by floating_point_arithmetic (substrate), born from the
# exact numbers of its stratum (integer, rational), its comparisons three-valued (logic,
# M0: a lower stratum).
lever_add_library(certified DOMAIN numbers STRATUM M2
    DEPENDS floating_point_arithmetic integer logic numbers rational)
