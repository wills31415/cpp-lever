# Tests: one executable per file, named after its path (tests/core/contract_observe.cpp ->
# core.contract_observe). Every tests/<library>/*.cpp is a test on its own: adding one touches no
# build file. Only tests that need options are declared, before the automatic registration:
#
#     lever_add_test(<path> [NAME <name>] [SEMANTIC <semantic>] [DEFINITIONS <definition>...]
#                    [TERMINATES [EXPECT <regex>]])
#     lever_add_compile_fail_test(<name> <path> EXPECT <regex> [LABEL <label>] OPTIONS <option>...)
#
# Labels: src=<path> on every test; floating-options on the tests of §4.1 (the refusal tests and
# the undetectable-options variants below), which the CI runs in the Release jobs of the latest
# versions only (charter §7.8).

# Test selection (charter §7.5): LEVER_TEST_SELECTION names a file listing the test sources to
# build (ci/adapters/cpp/select_tests.py, from the include graph), or ALL; unset means all.
set(LEVER_TEST_SELECTION "" CACHE FILEPATH "File listing the test sources to build (CI)")
set(lever_selected ALL)
if(LEVER_TEST_SELECTION)
    file(STRINGS ${LEVER_TEST_SELECTION} lever_selected)
endif()

function(lever_is_selected path variable)
    file(RELATIVE_PATH relative ${PROJECT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/${path})
    if("ALL" IN_LIST lever_selected OR relative IN_LIST lever_selected)
        set(${variable} TRUE PARENT_SCOPE)
    else()
        set(${variable} FALSE PARENT_SCOPE)
    endif()
endfunction()

function(lever_test_options target)
    target_link_libraries(${target} PRIVATE lever::lever)
    set_target_properties(${target} PROPERTIES COMPILE_WARNING_AS_ERROR ${LEVER_WERROR})
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
        # No dialog box on abort(): a terminating test reports on stderr instead of hanging.
        get_target_property(type ${target} TYPE)
        if(type STREQUAL "EXECUTABLE")
            target_sources(${target} PRIVATE ${PROJECT_SOURCE_DIR}/tests/support/windows_abort.cpp)
        endif()
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
    endif()
    # No core dump on abort() under Linux: the system's handler costs half a second per terminating
    # test, and saturates the runner when hundreds of them follow one another (issue #155).
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        get_target_property(type ${target} TYPE)
        if(type STREQUAL "EXECUTABLE")
            target_sources(${target} PRIVATE ${PROJECT_SOURCE_DIR}/tests/support/linux_abort.cpp)
        endif()
    endif()
endfunction()

# Charter §4.1: Clang announces neither -fassociative-math, -freciprocal-math, -fno-signed-zeros,
# -fno-trapping-math nor -ffp-contract=fast (no macro that <lever/notions/core/floating.hpp> could refuse);
# the protected regions of the floating_point_arithmetic, elementary_functions, certified, special_functions, real and complex
# headers keep their results exact (or
# within their published bounds) under them
# (<lever/notions/floating_point_arithmetic/environment.hpp>). Every test of the libraries listed here is therefore built a second
# time with these options, as <name>.undetectable_options (label floating-options), and must pass.
# GCC announces the same options by macros and is refused at compile time instead; MSVC has no
# such options besides /fp:fast, refused too.
set(LEVER_UNDETECTABLE_OPTIONS -fassociative-math -freciprocal-math -fno-signed-zeros -fno-trapping-math
    -ffp-contract=fast)
set(LEVER_UNDETECTABLE_OPTIONS_LIBRARIES floating_point_arithmetic elementary_functions certified special_functions real probability
    complex)
option(LEVER_UNDETECTABLE_OPTIONS_TESTS "Build the tests of charter 4.1 under Clang's undetectable options" ON)
set(lever_undetectable_options_variant FALSE)
if(LEVER_UNDETECTABLE_OPTIONS_TESTS AND CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NOT MSVC)
    set(lever_undetectable_options_variant TRUE)
endif()

function(lever_add_test path)
    cmake_parse_arguments(PARSE_ARGV 1 arg "TERMINATES" "NAME;SEMANTIC;EXPECT" "DEFINITIONS")
    set_property(GLOBAL APPEND PROPERTY LEVER_DECLARED_TESTS ${path})
    lever_is_selected(${path} selected)
    if(NOT selected)
        return()
    endif()
    if(arg_NAME)
        set(name ${arg_NAME})
    else()
        string(REGEX REPLACE "\\.cpp$" "" name ${path})
        string(REPLACE "/" "." name ${name})
    endif()
    set(targets ${name})
    string(REGEX MATCH "^[^/]+" library ${path})
    if(lever_undetectable_options_variant AND library IN_LIST LEVER_UNDETECTABLE_OPTIONS_LIBRARIES)
        list(APPEND targets ${name}.undetectable_options)
    endif()
    foreach(target IN LISTS targets)
        add_executable(${target} ${path})
        lever_test_options(${target})
        target_compile_definitions(${target} PRIVATE ${arg_DEFINITIONS})
        # The source label lets the CI repeat the tests a PR adds or changes (charter §7.3).
        set(labels "src=${path}")
        if(target MATCHES "\\.undetectable_options$")
            target_compile_options(${target} PRIVATE ${LEVER_UNDETECTABLE_OPTIONS})
            list(APPEND labels floating-options)
        endif()
        # A test that names its contract semantic keeps it; the others follow the build's.
        # (Compared as strings: "ignore" is a false constant for if().)
        set(semantic_name "${arg_SEMANTIC}")
        if("${semantic_name}" STREQUAL "")
            set(semantic_name "${LEVER_CONTRACT_SEMANTIC}")
        endif()
        if(NOT "${semantic_name}" STREQUAL "")
            string(TOUPPER ${semantic_name} semantic)
            target_compile_definitions(${target} PRIVATE LEVER_CONTRACT_SEMANTIC=LEVER_CONTRACT_${semantic})
        endif()
        if(arg_TERMINATES)
            set(expect "")
            if(arg_EXPECT)
                set(expect -DEXPECT=${arg_EXPECT})
            endif()
            add_test(NAME ${target} COMMAND ${CMAKE_COMMAND} -DPROGRAM=$<TARGET_FILE:${target}> ${expect}
                     -P ${PROJECT_SOURCE_DIR}/cmake/expect_termination.cmake)
        else()
            add_test(NAME ${target} COMMAND ${target})
        endif()
        set_tests_properties(${target} PROPERTIES LABELS "${labels}")
    endforeach()
endfunction()

# Compile-fail test: the target is excluded from the build; building it must fail with a message
# matching EXPECT. Such tests share the build tree, hence the resource lock.
function(lever_add_compile_fail_test name path)
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "EXPECT;LABEL" "OPTIONS")
    set_property(GLOBAL APPEND PROPERTY LEVER_DECLARED_TESTS ${path})
    lever_is_selected(${path} selected)
    if(NOT selected)
        return()
    endif()
    add_executable(${name} EXCLUDE_FROM_ALL ${path})
    target_link_libraries(${name} PRIVATE lever::lever)
    target_compile_options(${name} PRIVATE ${arg_OPTIONS})
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} -DBUILD_DIR=${PROJECT_BINARY_DIR} -DTARGET=${name}
             -DCONFIG=$<CONFIG> -DEXPECT=${arg_EXPECT} -P ${PROJECT_SOURCE_DIR}/cmake/expect_build_failure.cmake)
    set_tests_properties(${name} PROPERTIES RESOURCE_LOCK build_tree LABELS "src=${path};${arg_LABEL}")
endfunction()

lever_add_test(core/contract_ignore.cpp SEMANTIC ignore)
lever_add_test(core/contract_observe.cpp SEMANTIC observe)
lever_add_test(core/contract_enforce.cpp SEMANTIC enforce TERMINATES EXPECT "contract violated: 1 \\+ 1 == 3")
lever_add_test(core/contract_enforce.cpp NAME core.contract_quick_enforce SEMANTIC quick_enforce TERMINATES)
lever_add_test(big_integers/subtract_precondition.cpp SEMANTIC enforce TERMINATES EXPECT "contract violated: b <= \\*this")
lever_add_test(big_integers/divide_precondition.cpp SEMANTIC enforce TERMINATES EXPECT "contract violated: !b.is_zero\\(\\)")
lever_add_test(linear_algebra/vector_index_enforce.cpp SEMANTIC enforce TERMINATES EXPECT "contract violated: i < n")
lever_add_test(combinatorics/permutation_index_enforce.cpp SEMANTIC enforce TERMINATES EXPECT "contract violated: i < size\\(\\)")
lever_add_test(combinatorics/word_index_enforce.cpp SEMANTIC enforce TERMINATES EXPECT "contract violated: i < size\\(\\)")
lever_add_test(linear_algebra/matrix_index_enforce.cpp SEMANTIC enforce TERMINATES EXPECT "contract violated: i < rows_ && j < columns_")
lever_add_test(mdarray/index_enforce.cpp SEMANTIC enforce TERMINATES EXPECT "contract violated: extents_\\.contains")
lever_add_test(mdarray/argmin_enforce.cpp SEMANTIC enforce TERMINATES EXPECT "contract violated: n > 0")
lever_add_test(mdarray/signedness_enforce.cpp SEMANTIC enforce TERMINATES EXPECT "contract violated: fits_in")
lever_add_test(mdarray/positions_enforce.cpp SEMANTIC enforce TERMINATES EXPECT "contract violated: position_arithmetic::fits_exactly")
lever_add_test(mdarray/expression_index_enforce.cpp SEMANTIC enforce TERMINATES EXPECT "contract violated: fits<index_alias>")
lever_add_test(integer/divide_precondition.cpp SEMANTIC enforce TERMINATES EXPECT "contract violated: !b.is_zero\\(\\)")
lever_add_test(integer/power_precondition.cpp SEMANTIC enforce TERMINATES EXPECT "contract violated: k >= 0")
lever_add_test(polynomial/degree_precondition.cpp SEMANTIC enforce TERMINATES EXPECT "contract violated: finite_")
lever_add_test(polynomial/divide_precondition.cpp SEMANTIC enforce TERMINATES EXPECT "contract violated: !b.is_zero\\(\\)")
lever_add_test(floating_point_arithmetic/fast_two_sum_precondition.cpp SEMANTIC enforce TERMINATES
               EXPECT "contract violated: detail::fast_two_sum_applies\\(a, b\\)")
lever_add_test(floating_point_arithmetic/two_product_precondition.cpp SEMANTIC enforce TERMINATES
               EXPECT "contract violated: detail::two_product_applies\\(a, b\\)")
lever_add_test(certified/bounds_precondition.cpp SEMANTIC enforce TERMINATES
               EXPECT "contract violated: valid_enclosure\\(low, high\\)")
lever_add_test(generators/xoshiro_state_precondition.cpp SEMANTIC enforce TERMINATES
               EXPECT "contract violated: \\(s0 \\| s1 \\| s2 \\| s3\\) != 0")
lever_add_test(generators/pcg64_increment_precondition.cpp SEMANTIC enforce TERMINATES
               EXPECT "contract violated: \\(odd_increment.low & 1u\\) != 0")
# The narrow contracts of lever::random, one case each (design/decisions.md S16).
lever_add_test(random/preconditions.cpp NAME random.precondition.uniform_below SEMANTIC enforce
               DEFINITIONS LEVER_TEST_CASE=1 TERMINATES EXPECT "contract violated: n != 0")
lever_add_test(random/preconditions.cpp NAME random.precondition.uniform_int SEMANTIC enforce
               DEFINITIONS LEVER_TEST_CASE=2 TERMINATES EXPECT "contract violated: a <= b")
lever_add_test(random/preconditions.cpp NAME random.precondition.bernoulli_ratio SEMANTIC enforce
               DEFINITIONS LEVER_TEST_CASE=3 TERMINATES EXPECT "contract violated: den != 0 && num <= den")
lever_add_test(random/preconditions.cpp NAME random.precondition.bernoulli_double SEMANTIC enforce
               DEFINITIONS LEVER_TEST_CASE=4 TERMINATES EXPECT "contract violated: p >= 0 && p <= 1")
lever_add_test(random/preconditions.cpp NAME random.precondition.uniform_below_integer SEMANTIC enforce
               DEFINITIONS LEVER_TEST_CASE=5 TERMINATES EXPECT "contract violated: I\\(0\\) < n")
lever_add_test(random/preconditions.cpp NAME random.precondition.bernoulli_rational SEMANTIC enforce
               DEFINITIONS LEVER_TEST_CASE=6 TERMINATES EXPECT "contract violated: .*p\\.denominator\\(\\) < p\\.numerator\\(\\)")

# The narrow contracts of lever::sets and lever::measure_theory, one case each (design/decisions.md S20).
foreach(case "1:nan_bound:value == value" "2:unbounded_lower:!which\\.infinite" "3:empty_upper:!empty_")
    string(REGEX MATCH "^([0-9]+):([a-z_]+):(.*)$" _ "${case}")
    lever_add_test(sets/preconditions.cpp NAME sets.precondition.${CMAKE_MATCH_2} SEMANTIC enforce
                   DEFINITIONS LEVER_TEST_CASE=${CMAKE_MATCH_1} TERMINATES EXPECT "contract violated: ${CMAKE_MATCH_3}")
endforeach()
foreach(case "1:negative_mass:!\\(value_ < K\\(0\\)\\)" "2:negative_factor:!\\(value_ < K\\(0\\)\\)"
             "3:zero_slope:!\\(slope_ == K\\(0\\)\\)" "4:infinite_value:!infinite_" "5:nan_point:sets::detail::finite\\(point_\\)")
    string(REGEX MATCH "^([0-9]+):([a-z_]+):(.*)$" _ "${case}")
    lever_add_test(measure_theory/preconditions.cpp NAME measure_theory.precondition.${CMAKE_MATCH_2} SEMANTIC enforce
                   DEFINITIONS LEVER_TEST_CASE=${CMAKE_MATCH_1} TERMINATES EXPECT "contract violated: ${CMAKE_MATCH_3}")
endforeach()

# The narrow contracts of lever::probability, one case per kind (design/decisions.md S23).
foreach(case "1:binomial:q\\.trials >= 0 && q\\.p >= 0 && q\\.p <= 1" "2:geometric:q\\.p > 0 && q\\.p <= 1"
             "3:normal:q\\.stddev > 0" "4:quantile:p >= 0 && p <= 1" "5:discrete_uniform:q\\.lower <= q\\.upper"
             "6:exact_parameter:!\\(q\\.p < P\\(0\\)\\) && !\\(P\\(1\\) < q\\.p\\)" "7:outcome_space:w\\.of\\(\\) == space_"
             "8:expression_space:x\\.of\\(\\) == y\\.of\\(\\)" "9:integer_overflow:a <= largest_of<T>\\(\\) - b"
             "10:gamma:q\\.shape > 0" "11:beta:q\\.alpha > 0" "12:chi_squared:k >= 0x1p-1021"
             "13:student_t:q\\.degrees_of_freedom >= 0x1p-1021" "14:fisher_f:q\\.d1 >= 0x1p-1021"
             "15:monte_carlo:n > 0" "16:covariance_space:x\\.of\\(\\) == y\\.of\\(\\)"
             "17:hypergeometric:q\\.marked <= q\\.population" "18:negative_binomial:P\\(0\\) < q\\.p"
             "19:beta_binomial:P\\(0\\) < q\\.alpha" "20:variable_mass:is_probability\\(law_\\)"
             "21:conditional:K\\(0\\) < mass\\.value\\(\\)" "22:categorical_sum:cumulative_\\.data\\(\\)\\[size\\(\\) - 1\\] == P\\(1\\)"
             "23:categorical_probability:!\\(cumulative_\\.data\\(\\)\\[i\\] < P\\(0\\)\\)"
             "24:categorical_weights:P\\(0\\) < total")
    string(REGEX MATCH "^([0-9]+):([a-z_]+):(.*)$" _ "${case}")
    lever_add_test(probability/preconditions.cpp NAME probability.precondition.${CMAKE_MATCH_2} SEMANTIC enforce
                   DEFINITIONS LEVER_TEST_CASE=${CMAKE_MATCH_1} TERMINATES EXPECT "contract violated: .*${CMAKE_MATCH_3}")
endforeach()
# Charter §4.1: in an environment that flushes subnormals to zero, floating_point_arithmetic, the elementary functions,
# certified numbers and the special functions refuse to run; one case per kind of entry point. The
# test switches the processor's mode: x86-64 and ARM64 only (tests/support/flush.hpp).
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|AMD64|amd64|arm64|aarch64|ARM64)$")
    foreach(case "1:two_sum" "2:add" "3:successor" "4:sum")
        string(REGEX MATCH "^([0-9]+):([a-z_]+)$" _ "${case}")
        lever_add_test(floating_point_arithmetic/subnormals_refused.cpp NAME floating_point_arithmetic.subnormals_refused.${CMAKE_MATCH_2}
                       DEFINITIONS LEVER_TEST_CASE=${CMAKE_MATCH_1}
                       TERMINATES EXPECT "flushes subnormal numbers to zero")
    endforeach()
    foreach(case "1:exp" "2:sin" "3:pow")
        string(REGEX MATCH "^([0-9]+):([a-z_]+)$" _ "${case}")
        lever_add_test(elementary_functions/subnormals_refused.cpp NAME elementary_functions.subnormals_refused.${CMAKE_MATCH_2}
                       DEFINITIONS LEVER_TEST_CASE=${CMAKE_MATCH_1}
                       TERMINATES EXPECT "flushes subnormal numbers to zero")
    endforeach()
    foreach(case "1:add" "2:less" "3:rational")
        string(REGEX MATCH "^([0-9]+):([a-z_]+)$" _ "${case}")
        lever_add_test(certified/subnormals_refused.cpp NAME certified.subnormals_refused.${CMAKE_MATCH_2}
                       DEFINITIONS LEVER_TEST_CASE=${CMAKE_MATCH_1}
                       TERMINATES EXPECT "flushes subnormal numbers to zero")
    endforeach()
    foreach(case "1:erfc" "2:tgamma" "3:gamma_q" "4:ibeta" "5:cyl_bessel_i")
        string(REGEX MATCH "^([0-9]+):([a-z_]+)$" _ "${case}")
        lever_add_test(special_functions/subnormals_refused.cpp NAME special_functions.subnormals_refused.${CMAKE_MATCH_2}
                       DEFINITIONS LEVER_TEST_CASE=${CMAKE_MATCH_1}
                       TERMINATES EXPECT "flushes subnormal numbers to zero")
    endforeach()
    foreach(case "1:normal" "2:geometric" "3:gamma" "4:beta")
        string(REGEX MATCH "^([0-9]+):([a-z_]+)$" _ "${case}")
        lever_add_test(probability/subnormals_refused.cpp NAME probability.subnormals_refused.${CMAKE_MATCH_2}
                       DEFINITIONS LEVER_TEST_CASE=${CMAKE_MATCH_1}
                       TERMINATES EXPECT "flushes subnormal numbers to zero")
    endforeach()
    foreach(case "1:read" "2:floating")
        string(REGEX MATCH "^([0-9]+):([a-z_]+)$" _ "${case}")
        lever_add_test(real/subnormals_refused.cpp NAME real.subnormals_refused.${CMAKE_MATCH_2}
                       DEFINITIONS LEVER_TEST_CASE=${CMAKE_MATCH_1}
                       TERMINATES EXPECT "flushes subnormal numbers to zero")
    endforeach()
else()
    set_property(GLOBAL APPEND PROPERTY LEVER_DECLARED_TESTS floating_point_arithmetic/subnormals_refused.cpp elementary_functions/subnormals_refused.cpp
                 certified/subnormals_refused.cpp special_functions/subnormals_refused.cpp real/subnormals_refused.cpp
                 probability/subnormals_refused.cpp)
endif()

# Mixing a floating-point value with an integer is refused, and the message says why (the name of
# the deleted overload's parameter; MSVC is only required to name the deleted function).
lever_add_compile_fail_test(integer.floating_mix_refused integer/floating_mix_refused.cpp
                            EXPECT "floating_point_values_do_not_mix_with_exact_integers|attempting to reference a deleted function")
lever_add_compile_fail_test(modular.floating_mix_refused modular/floating_mix_refused.cpp
                            EXPECT "floating_point_values_do_not_mix_with_residues|attempting to reference a deleted function")
lever_add_compile_fail_test(rational.floating_mix_refused rational/floating_mix_refused.cpp
                            EXPECT "floating_point_values_do_not_mix_with_exact_rationals|attempting to reference a deleted function")
lever_add_compile_fail_test(certified.floating_mix_refused certified/floating_mix_refused.cpp
                            EXPECT "floating_point_values_do_not_mix_with_certified_numbers|attempting to reference a deleted function")
lever_add_compile_fail_test(real.floating_mix_refused real/floating_mix_refused.cpp
                            EXPECT "floating_point_values_do_not_mix_with_real_numbers|attempting to reference a deleted function")
# A special function without a correctly rounded version is called with lever::approximate: the call
# without the tag asks for the reference and is refused (design/decisions.md S27).
lever_add_compile_fail_test(special_functions.untagged_refused special_functions/untagged_refused.cpp
                            EXPECT "erf_has_no_correctly_rounded_version_yet_ask_for_lever_approximate|attempting to reference a deleted function")
# An approximate function or draw of a law over double is asked for with lever::approximate; without
# it the reference is asked for and refused (design/decisions.md S27).
lever_add_compile_fail_test(probability.untagged_cdf_refused probability/untagged_cdf_refused.cpp
                            EXPECT "cdf_of_a_law_over_double_is_approximate_ask_for_lever_approximate|attempting to reference a deleted function")
lever_add_compile_fail_test(probability.untagged_draw_refused probability/untagged_draw_refused.cpp
                            EXPECT "this_law_has_no_exact_draw_ask_for_lever_approximate|attempting to reference a deleted function")
# A name closes its axes: a named expression of the index notation whose axes cannot be closed is
# refused (design/decisions.md S26).
lever_add_compile_fail_test(mdarray.named_expression_refused mdarray/named_expression_refused.cpp
                            EXPECT "a_name_closes_its_axes_and_this_expression_cannot_be_closed|attempting to reference a deleted function")
# The net N1: Clang warns when an expression returned borrows a local array (S39); GCC sees nothing.
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    lever_add_compile_fail_test(mdarray.lifetime_returned mdarray/lifetime_returned.cpp
                                OPTIONS -Werror=return-stack-address
                                EXPECT "address of stack memory associated with local variable 'x' returned")
else()
    set_property(GLOBAL APPEND PROPERTY LEVER_DECLARED_TESTS mdarray/lifetime_returned.cpp)
endif()
# The hole N1 leaves, caught by AddressSanitizer (S40): registered only in builds under it.
if(CMAKE_CXX_FLAGS MATCHES "sanitize=address")
    lever_add_test(mdarray/lifetime_sanitized.cpp TERMINATES EXPECT "heap-use-after-free")
else()
    set_property(GLOBAL APPEND PROPERTY LEVER_DECLARED_TESTS mdarray/lifetime_sanitized.cpp)
endif()
# An axis absent on the left that appears once on the right is never summed silently (guard 1 of
# the index notation, design/decisions.md S21).
lever_add_compile_fail_test(mdarray.axis_summed_once_refused mdarray/axis_summed_once_refused.cpp
                            EXPECT "an_axis_absent_on_the_left_appears_once_on_the_right|attempting to reference a deleted function")
# A sum of truth values is refused (the sixth rule of the index notation), and a mask is not one
# truth value (design/decisions.md S22).
lever_add_compile_fail_test(mdarray.truth_sum_refused mdarray/truth_sum_refused.cpp
                            EXPECT "a_sum_of_truth_values_is_refused_use_lever_count_all_or_any|attempting to reference a deleted function")
lever_add_compile_fail_test(mdarray.mask_truth_value_refused mdarray/mask_truth_value_refused.cpp
                            EXPECT "an_expression_is_not_one_truth_value_reduce_it_with_all_any_or_count|an expression is not one truth value|attempting to reference a deleted function")

# Charter §4.1: every detectable value-changing option is refused, one test per option. Each
# entry is "<name>:<options>"; GCC applies -fassociative-math only with -fno-signed-zeros
# -fno-trapping-math, hence the combination.
if(MSVC)
    set(cases "fp_fast:/fp:fast")
else()
    set(cases "fast_math:-ffast-math" "finite_math_only:-ffinite-math-only")
    if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        list(APPEND cases "associative_math:-fassociative-math -fno-signed-zeros -fno-trapping-math"
                          "reciprocal_math:-freciprocal-math" "no_signed_zeros:-fno-signed-zeros")
    endif()
endif()
# The refusal is checked through core's header, and through those of floating_point_arithmetic,
# elementary_functions, certified, special_functions, real and probability, which must include it.
foreach(library core floating_point_arithmetic elementary_functions certified special_functions real probability)
    foreach(case IN LISTS cases)
        string(REGEX MATCH "^([a-z_]+):(.*)$" _ "${case}")
        separate_arguments(options NATIVE_COMMAND "${CMAKE_MATCH_2}")
        # The refusal must name the first option of the case, not merely any refused option.
        list(GET options 0 refused)
        lever_add_compile_fail_test(${library}.floating_refused.${CMAKE_MATCH_1} ${library}/floating_refused.cpp
                                    OPTIONS ${options} EXPECT "C\\+\\+ LEVER refuses ${refused}"
                                    LABEL floating-options)
    endforeach()
endforeach()

# The compile-time ratio (design/decisions.md S7a): leaving the range or dividing by zero during
# constant evaluation is a compile error naming the cause; arithmetic at run time is refused. Each
# entry is "<case>:<name>:<expected message>".
foreach(case "1:sum:ratio_overflows_std_int64" "2:product:ratio_overflows_std_int64"
             "3:literal:ratio_overflows_std_int64" "4:division_by_zero:ratio_division_by_zero"
             "5:zero_denominator:ratio_division_by_zero" "6:run_time:constant expression")
    string(REGEX MATCH "^([0-9]+):([a-z_]+):(.*)$" _ "${case}")
    lever_add_compile_fail_test(rational.ratio_refused.${CMAKE_MATCH_2} rational/ratio_refused.cpp
                                OPTIONS -DLEVER_TEST_CASE=${CMAKE_MATCH_1} EXPECT "${CMAKE_MATCH_3}")
endforeach()

# Statistical tests (charter §2.2 rank 4, §7.3 R5; tests/support/statistics.hpp, design/decisions.md
# S16). The hypotheses of the session are counted here: each entry is "<path>:<hypotheses>", and the
# family-wise level of the session, LEVER_STATISTICAL_ALPHA, is shared among the executables in
# proportion to their hypotheses (Holm's procedure within each). An executable fails if it tests
# another number of hypotheses than it declares. The total counts every declared test, selected or
# not: the level of a test does not depend on the selection.
set(LEVER_STATISTICAL_ALPHA 0.001)
# The probability laws' tests are split by family (issue #56): each stays far below ctest's per-test
# limit in the slowest configuration (MSVC's debug build with AddressSanitizer), and ctest runs them
# in parallel.
set(LEVER_STATISTICAL_TESTS "random/statistics.cpp:21" "probability/statistics_discrete.cpp:8"
    "probability/statistics_exact_binomial.cpp:1" "probability/statistics_exact_geometric.cpp:1"
    "probability/statistics_exact_bernoulli.cpp:1" "probability/statistics_continuous.cpp:3"
    "probability/statistics_gamma.cpp:9"
    "probability/statistics_variables.cpp:3" "probability/statistics_exact_hypergeometric.cpp:1"
    "probability/statistics_exact_negative_binomial.cpp:1" "probability/statistics_exact_beta_binomial.cpp:1")
set(lever_statistical_family 0)
foreach(entry IN LISTS LEVER_STATISTICAL_TESTS)
    string(REGEX MATCH "^(.+):([0-9]+)$" _ "${entry}")
    math(EXPR lever_statistical_family "${lever_statistical_family} + ${CMAKE_MATCH_2}")
endforeach()
foreach(entry IN LISTS LEVER_STATISTICAL_TESTS)
    string(REGEX MATCH "^(.+):([0-9]+)$" _ "${entry}")
    lever_add_test(${CMAKE_MATCH_1} DEFINITIONS LEVER_STATISTICAL_HYPOTHESES=${CMAKE_MATCH_2}
                   LEVER_STATISTICAL_FAMILY=${lever_statistical_family} LEVER_STATISTICAL_ALPHA=${LEVER_STATISTICAL_ALPHA})
endforeach()

# The incomplete gamma and beta functions, their inverses and I_ν take up to 16 million of Clang's
# steps in constant evaluation (an inverse of the incomplete beta function: a Newton iteration over
# continued fractions), beyond Clang's default limit for that inverse (2^20 steps) and perhaps beyond
# MSVC's for every family (design/decisions.md S18); GCC's default (2^33 operations) suffices. Their
# tests check a stride of the vectors in constant evaluation, so they raise the limits; so do those
# of the gamma family of laws, which call them (S24).
set(lever_long_constant_evaluation special_functions/incomplete_gamma.cpp special_functions/beta.cpp special_functions/bessel.cpp
    probability/vectors_gamma.cpp probability/gamma_family.cpp)
if(MSVC)
    set_source_files_properties(${lever_long_constant_evaluation} PROPERTIES COMPILE_OPTIONS /constexpr:steps1000000000)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    set_source_files_properties(${lever_long_constant_evaluation} PROPERTIES COMPILE_OPTIONS -fconstexpr-steps=100000000)
endif()

# Every other test source is an ordinary test.
file(GLOB_RECURSE sources RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
get_property(declared GLOBAL PROPERTY LEVER_DECLARED_TESTS)
foreach(source IN LISTS sources)
    if(NOT source MATCHES "^(support|package)/" AND NOT source IN_LIST declared)
        lever_add_test(${source})
    endif()
endforeach()

# Examples (docs/): examples/<library>/<task>.cpp, each built and run as the test
# example.<library>.<task>, selected by the include graph like a test (ci/adapters/cpp/select_tests.py).
# An example checks what it shows and returns nonzero when a result differs.
file(GLOB_RECURSE lever_examples RELATIVE ${PROJECT_SOURCE_DIR} CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/examples/*.cpp)
foreach(path IN LISTS lever_examples)
    if(NOT ("ALL" IN_LIST lever_selected OR path IN_LIST lever_selected))
        continue()
    endif()
    string(REGEX REPLACE "\\.cpp$" "" name ${path})
    string(REPLACE "/" "." name ${name})
    string(REGEX REPLACE "^examples\\." "example." name ${name})
    add_executable(${name} ${PROJECT_SOURCE_DIR}/${path})
    lever_test_options(${name})
    if(NOT "${LEVER_CONTRACT_SEMANTIC}" STREQUAL "")
        string(TOUPPER ${LEVER_CONTRACT_SEMANTIC} semantic)
        target_compile_definitions(${name} PRIVATE LEVER_CONTRACT_SEMANTIC=LEVER_CONTRACT_${semantic})
    endif()
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES LABELS "src=${path};example")
endforeach()

# Reals are safe between threads (design/decisions.md S17): this test runs threads.
find_package(Threads REQUIRED)
foreach(target real.threads real.threads.undetectable_options)
    if(TARGET ${target})
        target_link_libraries(${target} PRIVATE Threads::Threads)
    endif()
endforeach()
# The R2 test of mdarray runs the leaves of its reductions on threads (design/decisions.md S19).
if(TARGET mdarray.reproducibility)
    target_link_libraries(mdarray.reproducibility PRIVATE Threads::Threads)
endif()

# Architecture job (charter §7.3): every header compiles on its own, without PCH.
option(LEVER_CHECK_HEADERS "Compile every header on its own" OFF)
if(LEVER_CHECK_HEADERS)
    # The notions (*.hpp) and the public headers, which have no extension (design/decisions.md S62).
    file(GLOB_RECURSE headers RELATIVE ${PROJECT_SOURCE_DIR}/include CONFIGURE_DEPENDS
         ${PROJECT_SOURCE_DIR}/include/lever/*.hpp)
    file(GLOB public RELATIVE ${PROJECT_SOURCE_DIR}/include CONFIGURE_DEPENDS ${PROJECT_SOURCE_DIR}/include/lever/*)
    foreach(header IN LISTS public)
        if(NOT IS_DIRECTORY ${PROJECT_SOURCE_DIR}/include/${header})
            list(APPEND headers ${header})
        endif()
    endforeach()
    set(units "")
    foreach(header IN LISTS headers)
        string(MAKE_C_IDENTIFIER ${header} unit)
        set(unit ${CMAKE_CURRENT_BINARY_DIR}/headers/${unit}.cpp)
        file(CONFIGURE OUTPUT ${unit} CONTENT "#include <${header}>\n#include <${header}>\n")
        list(APPEND units ${unit})
    endforeach()
    add_library(headers_standalone OBJECT ${units})
    lever_test_options(headers_standalone)
endif()
