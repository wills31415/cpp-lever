# Random draws (M3; design/decisions.md S63): draws with an exact law — uniform integers without
# bias, uniform reals rounded down, Bernoulli trials of a rational or binary64 parameter, uniform
# permutations, uniform objects of the classes of combinatorics (design/decisions.md S79) — from any
# generator of the substrate; over unbounded integers and exact fractions by the protocols of the core. Their object, a draw in a finite set, needs no limit and no measure: the
# stratum of the finite constructions, whatever the domain (probability).
lever_add_library(random DOMAIN probability STRATUM M3 ALIAS rnd
    DEPENDS big_integers combinatorics generators)
