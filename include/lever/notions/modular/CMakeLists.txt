# Modular arithmetic (M2 Numbers): lever::modular<n>, the integers modulo n, a field
# when n is prime; primality of 64-bit numbers; the Chinese remainders over lever::integer (the
# same stratum). Products of residues on big_integers's double words (the substrate).
lever_add_library(modular DOMAIN numbers STRATUM M2 DEPENDS algebra big_integers integer)
