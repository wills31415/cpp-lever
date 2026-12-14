# Computable real numbers (L3 Realizations, M2 Numbers: ℝ by completion, after rational): lever::real,
# a lazy graph evaluated in ball arithmetic at increasing precision, born from the exact numbers of
# its stratum (integer, rational) and read as their enclosure in certified; its
# engine is built on the substrate (bigint, fpa) and its comparisons are three-valued (logic, M0); its
# elementary functions and constants are its own (kernels on its balls; numbers' catalogue, S53).
lever_add_library(real DOMAIN numbers LEVEL L3 STRATUM M2
    DEPENDS bigint certified fpa integer logic numbers rational)
