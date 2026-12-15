# Combinatorics (generic, M3 Finite mathematics; design/decisions.md S75, S76): the finite objects
# that are counted, listed and drawn — lever::permutation, a permutation of {0, …, n − 1}, and the
# numbers that count the classical families (lever::combinatorics::binomial…). Generic: it names no
# number type, and a number of objects is given in the ring that its user chooses.
lever_add_library(combinatorics DOMAIN combinatorics STRATUM M3 GENERIC ALIAS combin
    DEPENDS algebra)
