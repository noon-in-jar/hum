find_package(GTest CONFIG QUIET)

if(NOT TARGET GTest::gtest_main)
    include(FetchContent)

    set(BUILD_GMOCK OFF)
    set(INSTALL_GTEST OFF)
    set(gtest_force_shared_crt ON)
    FetchContent_Declare(
        googletest
        URL https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.17.0
        URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
    )
    FetchContent_MakeAvailable(googletest)
endif()

include(GoogleTest)

add_executable(hum_core_tests core/VersionTest.cpp)
target_link_libraries(hum_core_tests PRIVATE hum_core GTest::gtest_main)
gtest_discover_tests(hum_core_tests)

set(hum_version_scenarios archive)
if(Git_FOUND)
    list(APPEND hum_version_scenarios tags refresh worktree)
endif()
foreach(scenario IN LISTS hum_version_scenarios)
    add_test(NAME "version.integration.${scenario}"
        COMMAND "${CMAKE_COMMAND}"
            "-Dscenario=${scenario}"
            "-Dhum_source=${PROJECT_SOURCE_DIR}"
            "-Dtest_root=${CMAKE_CURRENT_BINARY_DIR}/version-tests/$<CONFIG>/${scenario}"
            "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
            "-Dgenerator=${CMAKE_GENERATOR}"
            "-Dgenerator_platform=${CMAKE_GENERATOR_PLATFORM}"
            "-Dgenerator_toolset=${CMAKE_GENERATOR_TOOLSET}"
            "-Dconfig=$<CONFIG>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/integration/VersionDetection.cmake"
    )
endforeach()
