# Combinatorics (generic, M3 Finite mathematics; design/decisions.md S75 to S78): the finite objects
# that are counted, listed and drawn — lever::permutation, lever::combinatorics::word and subset, the
# numbers that count the classical families (lever::combinatorics::binomial…), and the classes of
# objects (permutations, derangements, words, arrangements, combinations, subsets), with their
# conformance suites. Generic: it names no number type, and a number of objects is given in the ring
# that its user chooses.
lever_add_library(combinatorics DOMAIN combinatorics STRATUM M3 GENERIC ALIAS combin
    DEPENDS algebra)
