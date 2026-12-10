cmake_minimum_required(VERSION 3.24)

file(REMOVE_RECURSE "${test_root}")
set(prefix "${test_root}/original prefix")
set(relocated "${test_root}/relocated prefix")

set(config_args)
if(NOT config STREQUAL "")
    list(APPEND config_args --config "${config}")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" --install "${hum_build}"
    --prefix "${prefix}" ${config_args} COMMAND_ERROR_IS_FATAL ANY)
file(RENAME "${prefix}" "${relocated}")

file(GLOB_RECURSE private_headers "${relocated}/*VersionConfig.hpp")
if(private_headers)
    message(FATAL_ERROR "The installed package contains a private generated header")
endif()

set(configure_args -G "${generator}")
if(NOT generator_platform STREQUAL "")
    list(APPEND configure_args -A "${generator_platform}")
endif()
if(NOT generator_toolset STREQUAL "")
    list(APPEND configure_args -T "${generator_toolset}")
endif()
set(consumer_build "${test_root}/consumer")
execute_process(COMMAND "${CMAKE_COMMAND}"
    -S "${CMAKE_CURRENT_LIST_DIR}/consumer" -B "${consumer_build}"
    ${configure_args} "-DCMAKE_BUILD_TYPE=${config}"
    "-DCMAKE_CXX_COMPILER=${compiler}" "-DCMAKE_OSX_ARCHITECTURES=${osx_architectures}"
    "-DHUM_TEST_PREFIX=${relocated}" "-DHUM_TEST_VERSION=${version}"
    COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${CMAKE_COMMAND}" --build "${consumer_build}"
    ${config_args} COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${ctest}" --test-dir "${consumer_build}"
    -C "${config}" --output-on-failure COMMAND_ERROR_IS_FATAL ANY)
