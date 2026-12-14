# Elementary functions (L3 Realizations, M4 Analysis): correctly rounded exp, log, pow, sin, cos…
# for float and double, on families (lever_map), complex numbers and enclosures through the protocols
# of core (design/decisions.md S53), without including those libraries. Built on the substrate (fpa,
# bigint, numbers).
lever_add_library(elementary DOMAIN analysis LEVEL L3 STRATUM M4 DEPENDS bigint fpa logic numbers)
