# Certified numbers (M2 Numbers): lever::certified<F>, a real number known by an
# enclosure of binary floating-point numbers, rounded outward by fpa (substrate), born from the
# exact numbers of its stratum (integer, rational), its comparisons three-valued (logic,
# M0: a lower stratum).
lever_add_library(certified DOMAIN numbers STRATUM M2 DEPENDS fpa integer logic numbers rational)
