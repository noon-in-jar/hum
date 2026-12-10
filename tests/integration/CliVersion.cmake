cmake_minimum_required(VERSION 3.24)

execute_process(COMMAND ${emulator} "${cli}" --version
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
if(NOT status STREQUAL "0" OR NOT error STREQUAL ""
    OR NOT output MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+(-[0-9A-Za-z.-]+)?([+][0-9A-Za-z.-]+)?\n$")
    message(FATAL_ERROR "Unexpected hum --version result (${status})\n${output}${error}")
endif()

execute_process(COMMAND ${emulator} "${cli}" --invalid
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
if(NOT status STREQUAL "1" OR NOT output STREQUAL ""
    OR NOT error STREQUAL "Usage: hum --version\n")
    message(FATAL_ERROR "Unexpected hum --invalid result (${status})\n${output}${error}")
endif()
