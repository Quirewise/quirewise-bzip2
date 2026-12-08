cmake_minimum_required(VERSION 3.21)
project(QuirewiseBzip2 VERSION 0.9.0 LANGUAGES C)

# Quirewise bzip2: a standalone bzip2 decompressor with no dependencies.
# Extracted from quirewise-base so the format can evolve and ship on its own.

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(CTest)

option(QUIREWISE_BZIP2_BUILD_SHARED "Build as a shared library" OFF)
option(QUIREWISE_BZIP2_BUILD_TOOL "Build the bunzip2 command line tool" ON)

if(QUIREWISE_BZIP2_BUILD_SHARED)
    set(QW_LIBRARY_TYPE SHARED)
else()
    set(QW_LIBRARY_TYPE STATIC)
endif()

if(NOT TARGET Quirewise::Types)
    if(QUIREWISE_TYPES_SOURCE_DIR)
        add_subdirectory("${QUIREWISE_TYPES_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/quirewise-types")
    else()
        find_package(QuirewiseTypes CONFIG REQUIRED)
    endif()
endif()

add_library(quirewise_bzip2 ${QW_LIBRARY_TYPE} src/bzip2_decode.c)
add_library(Quirewise::Bzip2 ALIAS quirewise_bzip2)
set_target_properties(quirewise_bzip2 PROPERTIES
    EXPORT_NAME Bzip2
    OUTPUT_NAME quirewise_bzip2
    POSITION_INDEPENDENT_CODE ON
    C_STANDARD 11
    C_STANDARD_REQUIRED ON)
target_link_libraries(quirewise_bzip2 PUBLIC Quirewise::Types)
target_compile_features(quirewise_bzip2 PUBLIC c_std_11)
target_include_directories(quirewise_bzip2
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src")
if(MSVC)
    target_compile_options(quirewise_bzip2 PRIVATE /W4)
else()
    target_compile_options(quirewise_bzip2 PRIVATE -Wall -Wextra -Wpedantic
        -Wshadow -Wstrict-prototypes -Wmissing-prototypes)
endif()

if(QUIREWISE_BZIP2_BUILD_TOOL)
    add_executable(bunzip2 tools/bunzip2tool.c)
    target_compile_features(bunzip2 PRIVATE c_std_11)
    target_link_libraries(bunzip2 PRIVATE Quirewise::Bzip2)
    if(MSVC)
        target_compile_options(bunzip2 PRIVATE /W4)
    else()
        target_compile_options(bunzip2 PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    install(TARGETS bunzip2 RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

install(TARGETS quirewise_bzip2 EXPORT QuirewiseBzip2Targets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT QuirewiseBzip2Targets
    NAMESPACE Quirewise::
    FILE QuirewiseBzip2Targets.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/QuirewiseBzip2)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/QuirewiseBzip2Config.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseBzip2Config.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/QuirewiseBzip2)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseBzip2ConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseBzip2Config.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseBzip2ConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/QuirewiseBzip2)

if(BUILD_TESTING)
    function(qw_bzip2_test name source)
        add_executable(${name} ${source})
        target_compile_features(${name} PRIVATE c_std_11)
        target_link_libraries(${name} PRIVATE Quirewise::Bzip2)
        add_test(NAME ${name} COMMAND ${name})
        set_tests_properties(${name} PROPERTIES
            ENVIRONMENT "QW_BZIP2_DATA_DIR=${CMAKE_CURRENT_SOURCE_DIR}/tests/data/bzip2")
    endfunction()

    qw_bzip2_test(quirewise_bzip2_test tests/bzip2_test.c)
    qw_bzip2_test(quirewise_bzip2_fuzz_smoke tests/bzip2_fuzz_smoke.c)

    if(TARGET bunzip2)
        find_package(Python3 COMPONENTS Interpreter QUIET)
        if(Python3_Interpreter_FOUND)
            add_test(NAME quirewise_bzip2_tool
                COMMAND "${Python3_EXECUTABLE}"
                        "${CMAKE_CURRENT_SOURCE_DIR}/tests/bzip2_tool_test.py"
                        "$<TARGET_FILE:bunzip2>"
                        "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/bzip2")
        else()
            message(STATUS "Python3 not found; quirewise_bzip2_tool is skipped")
        endif()
    endif()
endif()
