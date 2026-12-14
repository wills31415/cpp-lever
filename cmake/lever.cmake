# Library registration (design/decisions.md S61, charter §5.1): every library declares its domain, its
# technical level and its stratum; the Architecture job checks the double rule on the include graph
# with these metadata.
#
#     lever_add_library(<name> DOMAIN <domain> LEVEL <L0..L5>
#                       STRATUM <M0..M7|P0..P3|substrate|none> [DEPENDS <library>...])
#
# creates the interface target lever::<name>; lever::lever aggregates every library. The library owns
# include/lever/<name>.hpp and everything under include/lever/<name>/. DOMAIN names the field of
# mathematics or of physics the library belongs to: a classification, for the documentation, on
# which no rule of inclusion bears (the domains are listed in ci/project/domains.yml, and
# ci/project/documentation.py checks them). DEPENDS declares the libraries of the same stratum (or
# both outside the strata) that it may include. lever_finalize() writes these metadata to
# ${PROJECT_BINARY_DIR}/lever-libraries.json, the single source of ci/project/double_rule.py.

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

add_library(lever INTERFACE)
add_library(lever::lever ALIAS lever)
target_compile_features(lever INTERFACE cxx_std_23)
set(CMAKE_CXX_EXTENSIONS OFF)
target_include_directories(lever INTERFACE
    $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>
    $<BUILD_INTERFACE:${PROJECT_BINARY_DIR}/generated>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
install(TARGETS lever EXPORT lever-targets)

function(lever_add_library name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "DOMAIN;LEVEL;STRATUM" "DEPENDS")
    if(NOT name MATCHES "^[a-z][a-z0-9_]*$")
        message(FATAL_ERROR "lever_add_library(${name}): the name must match [a-z][a-z0-9_]*")
    endif()
    if(NOT arg_DOMAIN MATCHES "^[a-z][a-z0-9_]*$")
        message(FATAL_ERROR "lever_add_library(${name}): DOMAIN must match [a-z][a-z0-9_]*, got '${arg_DOMAIN}'")
    endif()
    if(NOT arg_LEVEL MATCHES "^L[0-5]$")
        message(FATAL_ERROR "lever_add_library(${name}): LEVEL must be L0..L5, got '${arg_LEVEL}'")
    endif()
    if(NOT arg_STRATUM MATCHES "^(M[0-7]|P[0-3]|substrate|none)$")
        message(FATAL_ERROR "lever_add_library(${name}): unknown STRATUM '${arg_STRATUM}'")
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
    set_property(GLOBAL PROPERTY LEVER_LEVEL_${name} ${arg_LEVEL})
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
        get_property(level GLOBAL PROPERTY LEVER_LEVEL_${name})
        get_property(stratum GLOBAL PROPERTY LEVER_STRATUM_${name})
        get_property(depends GLOBAL PROPERTY LEVER_DEPENDS_${name})
        get_property(declared GLOBAL PROPERTY LEVER_DECLARED_${name})
        # PREPEND and APPEND, not REPLACE "^(.*)$": the regular expression also matches the empty
        # string at the end of each name and doubled the closing quote.
        list(TRANSFORM depends PREPEND "\"")
        list(TRANSFORM depends APPEND "\"")
        list(JOIN depends ", " depends)
        list(APPEND entries "    {\"name\": \"${name}\", \"domain\": \"${domain}\", \"level\": \"${level}\", \"stratum\": \"${stratum}\", \"depends\": [${depends}], \"declared\": \"${declared}\"}")
    endforeach()
    list(JOIN entries ",\n" entries)
    file(CONFIGURE OUTPUT ${PROJECT_BINARY_DIR}/lever-libraries.json @ONLY CONTENT
         "{\n  \"generated\": \"generated\",\n  \"libraries\": [\n${entries}\n  ]\n}\n")
endfunction()

# Generated headers, installation and package (find_package(lever)).
function(lever_finalize)
    configure_file(${PROJECT_SOURCE_DIR}/cmake/version.hpp.in
                   ${PROJECT_BINARY_DIR}/generated/lever/core/version.hpp @ONLY)
    lever_write_libraries()
    install(DIRECTORY ${PROJECT_SOURCE_DIR}/include/lever ${PROJECT_BINARY_DIR}/generated/lever
            DESTINATION ${CMAKE_INSTALL_INCLUDEDIR} FILES_MATCHING PATTERN "*.hpp")
    install(EXPORT lever-targets NAMESPACE lever:: DESTINATION ${CMAKE_INSTALL_DATADIR}/lever/cmake)
    configure_package_config_file(${PROJECT_SOURCE_DIR}/cmake/leverConfig.cmake.in
        ${PROJECT_BINARY_DIR}/leverConfig.cmake INSTALL_DESTINATION ${CMAKE_INSTALL_DATADIR}/lever/cmake)
    write_basic_package_version_file(${PROJECT_BINARY_DIR}/leverConfigVersion.cmake
        COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT)
    install(FILES ${PROJECT_BINARY_DIR}/leverConfig.cmake ${PROJECT_BINARY_DIR}/leverConfigVersion.cmake
            DESTINATION ${CMAKE_INSTALL_DATADIR}/lever/cmake)
endfunction()
