# Library registration (charter §5.1): every domain declares its technical level and its stratum;
# the Architecture job checks the double rule on the include graph with these metadata.
#
#     lever_add_library(<name> LEVEL <N0..N5> STRATUM <M0..M7|P0..P3|substrate|none>
#                       [DEPENDS <domain>...])
#
# creates the interface target lever::<name>; lever::lever aggregates every domain.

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
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "LEVEL;STRATUM" "DEPENDS")
    if(NOT arg_LEVEL MATCHES "^N[0-5]$")
        message(FATAL_ERROR "lever_add_library(${name}): LEVEL must be N0..N5, got '${arg_LEVEL}'")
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
        target_link_libraries(${target} INTERFACE lever_${dependency})
    endforeach()
    install(TARGETS ${target} EXPORT lever-targets)
    set_property(GLOBAL APPEND PROPERTY LEVER_LIBRARIES ${name})
    set_property(GLOBAL PROPERTY LEVER_LEVEL_${name} ${arg_LEVEL})
    set_property(GLOBAL PROPERTY LEVER_STRATUM_${name} ${arg_STRATUM})
    set_property(GLOBAL PROPERTY LEVER_DEPENDS_${name} "${arg_DEPENDS}")
endfunction()

# Generated headers, installation and package (find_package(lever)).
function(lever_finalize)
    configure_file(${PROJECT_SOURCE_DIR}/cmake/version.hpp.in
                   ${PROJECT_BINARY_DIR}/generated/lever/core/version.hpp @ONLY)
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
