# Library registration (design/decisions.md S61, charter §5.1): every library declares its domain, its
# stratum, whether it is generic, and what it depends on; the Architecture job checks the double rule
# on the include graph with these metadata.
#
#     lever_add_library(<name> DOMAIN <domain> STRATUM <M0..M5|P0..P3|substrate|none>
#                       [GENERIC] [ALIAS <alias>] [DEPENDS <library>...])
#
# creates the interface target lever::<name>; lever::lever aggregates every library. The library owns
# its public header include/lever/<name> (without extension, the only one a user includes) and its
# notions, everything under include/lever/notions/<name>/ (design/decisions.md S62). DOMAIN names the field of
# mathematics or of physics the library belongs to: a classification, for the documentation, on
# which no rule of inclusion bears (the domains are listed in ci/project/domains.yml, and
# ci/project/documentation.py checks them). GENERIC marks a library of the strata that names no
# concrete type of numbers: it is written over the theories, and includes no library of the strata
# that is not generic, except on a line marked `// lever: specialization` (design/decisions.md S66).
# ALIAS gives the one alias of the library's namespace lever::<name>, when that name is long or
# cannot be used as it is (`namespace meas = lever::measure_theory;`): an alias is defined by the
# user, never by the library, and ci/project/documentation.py checks that the documentation, the
# examples and the tests use this one and no other (design/decisions.md S73).
# DEPENDS declares every library whose headers its own
# include, the core excepted (every library may include it): the target lever::<name> links them, and
# the Architecture job checks the declaration against the includes, both ways (design/decisions.md
# S64; `ci/project/double_rule.py --write` writes it). lever_finalize() writes these metadata to
# ${PROJECT_BINARY_DIR}/lever-libraries.json, the single source of ci/project/double_rule.py.

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

add_library(lever INTERFACE)
add_library(lever::lever ALIAS lever)
target_compile_features(lever INTERFACE cxx_std_23)
set(CMAKE_CXX_EXTENSIONS OFF)
target_include_directories(lever INTERFACE
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
install(TARGETS lever EXPORT lever-targets)

function(lever_add_library name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "GENERIC" "DOMAIN;STRATUM;ALIAS" "DEPENDS")
    if(arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "lever_add_library(${name}): unknown arguments '${arg_UNPARSED_ARGUMENTS}'")
    endif()
    if(NOT name MATCHES "^[a-z][a-z0-9_]*$")
        message(FATAL_ERROR "lever_add_library(${name}): the name must match [a-z][a-z0-9_]*")
    endif()
    if(NOT arg_DOMAIN MATCHES "^[a-z][a-z0-9_]*$")
        message(FATAL_ERROR "lever_add_library(${name}): DOMAIN must match [a-z][a-z0-9_]*, got '${arg_DOMAIN}'")
    endif()
    if(NOT arg_STRATUM MATCHES "^(M[0-5]|P[0-3]|substrate|none)$")
        message(FATAL_ERROR "lever_add_library(${name}): unknown STRATUM '${arg_STRATUM}'")
    endif()
    if(DEFINED arg_ALIAS AND NOT arg_ALIAS MATCHES "^[a-z][a-z0-9_]*$")
        message(FATAL_ERROR "lever_add_library(${name}): ALIAS must match [a-z][a-z0-9_]*, got '${arg_ALIAS}'")
    endif()
    set(target lever_${name})
    add_library(${target} INTERFACE)
    add_library(lever::${name} ALIAS ${target})
    set_target_properties(${target} PROPERTIES EXPORT_NAME ${name})
    target_link_libraries(${target} INTERFACE lever)
    foreach(dependency IN LISTS arg_DEPENDS)
        if(NOT dependency MATCHES "^[a-z][a-z0-9_]*$")
            message(FATAL_ERROR "lever_add_library(${name}): invalid DEPENDS '${dependency}'")
        endif()
        target_link_libraries(${target} INTERFACE lever_${dependency})
    endforeach()
    install(TARGETS ${target} EXPORT lever-targets)
    set_property(GLOBAL APPEND PROPERTY LEVER_LIBRARIES ${name})
    set_property(GLOBAL PROPERTY LEVER_DOMAIN_${name} ${arg_DOMAIN})
    if(arg_GENERIC)
        set_property(GLOBAL PROPERTY LEVER_GENERIC_${name} true)
    else()
        set_property(GLOBAL PROPERTY LEVER_GENERIC_${name} false)
    endif()
    set_property(GLOBAL PROPERTY LEVER_STRATUM_${name} ${arg_STRATUM})
    set_property(GLOBAL PROPERTY LEVER_DEPENDS_${name} "${arg_DEPENDS}")
    file(RELATIVE_PATH declared ${PROJECT_SOURCE_DIR} ${CMAKE_CURRENT_LIST_FILE})
    set_property(GLOBAL PROPERTY LEVER_DECLARED_${name} ${declared})
endfunction()

# The libraries' metadata for the double rule check, sorted by name.
function(lever_write_libraries)
    get_property(names GLOBAL PROPERTY LEVER_LIBRARIES)
    list(SORT names)
    set(entries "")
    foreach(name IN LISTS names)
        get_property(domain GLOBAL PROPERTY LEVER_DOMAIN_${name})
        get_property(generic GLOBAL PROPERTY LEVER_GENERIC_${name})
        get_property(stratum GLOBAL PROPERTY LEVER_STRATUM_${name})
        get_property(depends GLOBAL PROPERTY LEVER_DEPENDS_${name})
        get_property(declared GLOBAL PROPERTY LEVER_DECLARED_${name})
        # PREPEND and APPEND, not REPLACE "^(.*)$": the regular expression also matches the empty
        # string at the end of each name and doubled the closing quote.
        list(TRANSFORM depends PREPEND "\"")
        list(TRANSFORM depends APPEND "\"")
        list(JOIN depends ", " depends)
        list(APPEND entries "    {\"name\": \"${name}\", \"domain\": \"${domain}\", \"stratum\": \"${stratum}\", \"generic\": ${generic}, \"depends\": [${depends}], \"declared\": \"${declared}\"}")
    endforeach()
    list(JOIN entries ",\n" entries)
    file(CONFIGURE OUTPUT ${PROJECT_BINARY_DIR}/lever-libraries.json @ONLY CONTENT
         "{\n  \"libraries\": [\n${entries}\n  ]\n}\n")
endfunction()

# Installation and package (find_package(lever)). Nothing is generated: the headers are the files of
# the repository, usable with a bare include path (design/decisions.md S62).
function(lever_finalize)
    lever_write_libraries()
    install(DIRECTORY ${PROJECT_SOURCE_DIR}/include/lever DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
            PATTERN "CMakeLists.txt" EXCLUDE)
    install(EXPORT lever-targets NAMESPACE lever:: DESTINATION ${CMAKE_INSTALL_DATADIR}/lever/cmake)
    configure_package_config_file(${PROJECT_SOURCE_DIR}/cmake/leverConfig.cmake.in
        ${PROJECT_BINARY_DIR}/leverConfig.cmake INSTALL_DESTINATION ${CMAKE_INSTALL_DATADIR}/lever/cmake)
    write_basic_package_version_file(${PROJECT_BINARY_DIR}/leverConfigVersion.cmake
        COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT)
    install(FILES ${PROJECT_BINARY_DIR}/leverConfig.cmake ${PROJECT_BINARY_DIR}/leverConfigVersion.cmake
            DESTINATION ${CMAKE_INSTALL_DATADIR}/lever/cmake)
endfunction()
