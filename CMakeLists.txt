cmake_minimum_required(VERSION 3.14)
project(RuleEngine VERSION 1.0.0 LANGUAGES CXX)

# Provides CMAKE_INSTALL_INCLUDEDIR, CMAKE_INSTALL_LIBDIR, etc.
include(GNUInstallDirs)

# Header-only library — no source files to build.
add_library(${PROJECT_NAME} INTERFACE)

# Specify the required C++ standard for consumers.
target_compile_features(${PROJECT_NAME} INTERFACE cxx_std_20)

# Ensure consumers can find the header via #include <RuleEngine.hpp>.
target_include_directories(${PROJECT_NAME} INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

# --- Install header ---
install(
    FILES       ${CMAKE_CURRENT_SOURCE_DIR}/RuleEngine.hpp
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)

# --- Package config (so consumers can use find_package) ---
include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake"
    COMPATIBILITY SameMajorVersion
)

install(
    TARGETS     ${PROJECT_NAME}
    EXPORT      ${PROJECT_NAME}Targets
)

install(
    EXPORT      ${PROJECT_NAME}Targets
    FILE        ${PROJECT_NAME}Targets.cmake
    NAMESPACE   ${PROJECT_NAME}::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}
)

install(
    FILES       "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}
)
