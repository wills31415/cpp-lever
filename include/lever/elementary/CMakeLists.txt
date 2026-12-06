# Elementary functions (N3 Realizations, M4 Analysis): correctly rounded exp, log, pow, sin, cos…
# for float and double, on certified numbers (<lever/elementary/certified.hpp>) and on real numbers
# (<lever/elementary/real.hpp>), with the named constants (<lever/elementary/constants.hpp>). Built on
# the substrate (fpa, bigint) and on certified and real (M2, a lower stratum): no DEPENDS needed.
lever_add_library(elementary LEVEL N3 STRATUM M4)
