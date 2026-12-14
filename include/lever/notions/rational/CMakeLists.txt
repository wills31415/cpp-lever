# Rational numbers (L3 Realizations, M2 Numbers): the compile-time ratio, and lever::rational, ℚ
# closed and exact over lever::integer; opts in to the fields of algebra (a lower stratum).
lever_add_library(rational DOMAIN numbers LEVEL L3 STRATUM M2 DEPENDS algebra bigint integer)
