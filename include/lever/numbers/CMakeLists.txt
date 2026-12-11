# Named constants (N2, substrate; design/decisions.md S53): the catalogue lever::numbers (pi_v, e_v…)
# with its values in float and double, a table of correct roundings; every other type of numbers
# brings its own (certified<F> in certified, real in real). Needs nothing but the language.
lever_add_library(numbers LEVEL N2 STRATUM substrate)
