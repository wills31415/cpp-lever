# Elementary functions (N3 Realizations, M4 Analysis): correctly rounded exp, log, pow, sin, cos…
# for float and double, on families (lever_map), complex numbers and enclosures through the protocols
# of core (design/decisions.md S53), without including those domains. Built on the substrate (fpa,
# bigint, numbers): no DEPENDS needed.
lever_add_library(elementary LEVEL N3 STRATUM M4)
