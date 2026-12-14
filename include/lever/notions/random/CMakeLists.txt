# Random draws (L3 Realizations, M6 Randomness): draws with an exact law — uniform integers without
# bias, uniform reals rounded down, Bernoulli trials of a rational or binary64 parameter, uniform
# permutations — from any generator of the substrate; over lever::integer and lever::rational in
# headers of their own. Integers and rationals are of a lower stratum: no DEPENDS needed.
lever_add_library(random DOMAIN probability LEVEL L3 STRATUM M6)
