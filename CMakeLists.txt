cmake_minimum_required(VERSION 3.24)

project(Hum LANGUAGES CXX)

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

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
