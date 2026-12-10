cmake_minimum_required(VERSION 3.24)

set(HUM_VERSION_OVERRIDE "" CACHE STRING "Explicit Hum semantic version")
set(HUM_VERSION_COMMIT_OVERRIDE "" CACHE STRING "Full Git hash for an explicit version")
set(HUM_VERSION_DISTANCE_OVERRIDE "" CACHE STRING "Commit distance for an explicit version")
option(HUM_VERSION_DIRTY_OVERRIDE "Mark an explicit development version as dirty" OFF)

find_package(Git QUIET)
set(HUM_VERSION_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(HUM_VERSION_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/core/VersionConfig.hpp")
include(cmake/Version.cmake)
hum_detect_version()

project(Hum VERSION "${HUM_VERSION_NUMERIC}" LANGUAGES CXX)

if(DEFINED HUM_LINUX_TARGET_ARCHITECTURE)
    string(TOLOWER "${CMAKE_SYSTEM_PROCESSOR}" hum_target_processor)
    if(hum_target_processor STREQUAL "aarch64")
        set(hum_target_processor "arm64")
    elseif(hum_target_processor STREQUAL "amd64")
        set(hum_target_processor "x86_64")
    endif()
    if(NOT hum_target_processor STREQUAL HUM_LINUX_TARGET_ARCHITECTURE)
        message(FATAL_ERROR
            "This Linux preset targets ${HUM_LINUX_TARGET_ARCHITECTURE}, but CMake "
            "reports ${CMAKE_SYSTEM_PROCESSOR}. Use a matching native compiler or "
            "pass a cross-toolchain file with -DCMAKE_TOOLCHAIN_FILE=...")
    endif()
endif()

add_custom_target(hum_refresh_version
    COMMAND "${CMAKE_COMMAND}"
        "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
        "-DHUM_VERSION_SOURCE_DIR=${HUM_VERSION_SOURCE_DIR}"
        "-DHUM_VERSION_HEADER=${HUM_VERSION_HEADER}"
        "-DHUM_VERSION_OVERRIDE=${HUM_VERSION_OVERRIDE}"
        "-DHUM_VERSION_COMMIT_OVERRIDE=${HUM_VERSION_COMMIT_OVERRIDE}"
        "-DHUM_VERSION_DISTANCE_OVERRIDE=${HUM_VERSION_DISTANCE_OVERRIDE}"
        "-DHUM_VERSION_DIRTY_OVERRIDE=${HUM_VERSION_DIRTY_OVERRIDE}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/Version.cmake"
    BYPRODUCTS "${HUM_VERSION_HEADER}"
    VERBATIM
)

add_library(hum_core STATIC src/core/Version.cpp)
add_dependencies(hum_core hum_refresh_version)
target_compile_features(hum_core PUBLIC cxx_std_20)
target_include_directories(hum_core
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/core"
)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
