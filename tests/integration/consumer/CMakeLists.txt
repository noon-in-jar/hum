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

enable_testing()
add_test(NAME consumer COMMAND consumer)
