# Elementary functions (M4 Analysis): correctly rounded exp, log, pow, sin, cos…
# for float and double, on families (lever_map), complex numbers and enclosures through the protocols
# of core (design/decisions.md S53), without including those libraries. Built on the substrate (floating_point_arithmetic,
# big_integers, numbers).
lever_add_library(elementary_functions DOMAIN analysis STRATUM M4
    DEPENDS big_integers floating_point_arithmetic logic numbers)
