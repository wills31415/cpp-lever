# Physical quantities (generic, P0 Metrology): dimensions, quantity<D, K> over any field K, the
# SI's coherent units. Includes core, algebra and the compile-time ratio of `rational` (a named
# specialization: exponents in ℚ).
lever_add_library(quantity DOMAIN metrology STRATUM P0 GENERIC DEPENDS algebra rational)
