cmake_minimum_required(VERSION 3.24)
project(HumConsumer LANGUAGES CXX)

find_package(
	Hum
	${HUM_TEST_VERSION}
	EXACT CONFIG REQUIRED
	PATHS "${HUM_TEST_PREFIX}"
	NO_DEFAULT_PATH
)
add_executable(consumer main.cpp)
target_link_libraries(consumer PRIVATE hum::core)

add_executable(dsp_consumer dsp.cpp)
target_link_libraries(dsp_consumer PRIVATE hum::dsp)

add_executable(io_consumer io.cpp)
target_link_libraries(io_consumer PRIVATE hum::io)

enable_testing()
add_test(NAME consumer COMMAND consumer)
add_test(NAME dsp_consumer COMMAND dsp_consumer)
add_test(NAME io_consumer COMMAND io_consumer)
