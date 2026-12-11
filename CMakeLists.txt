cmake_minimum_required(VERSION 3.24)

set(HUM_VERSION_OVERRIDE "" CACHE STRING "Explicit Hum semantic version")
set(
	HUM_VERSION_COMMIT_OVERRIDE
	""
	CACHE
		STRING
		"Full Git hash for an explicit version"
)
set(
	HUM_VERSION_DISTANCE_OVERRIDE
	""
	CACHE
		STRING
		"Commit distance for an explicit version"
)
option(HUM_VERSION_DIRTY_OVERRIDE
	"Mark an explicit development version as dirty"
	OFF
)

find_package(Git QUIET)
set(HUM_VERSION_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(HUM_VERSION_HEADER
	"${CMAKE_CURRENT_BINARY_DIR}/generated/core/VersionConfig.hpp"
)
include(cmake/Version.cmake)
hum_detect_version()

project(Hum VERSION "${HUM_VERSION_NUMERIC}" LANGUAGES CXX)

option(BUILD_TESTING "Build tests" ${PROJECT_IS_TOP_LEVEL})
option(HUM_BUILD_TOOLS "Build the Hum command-line tools" OFF)
option(HUM_BUILD_EXAMPLES "Build standalone synthesis examples" OFF)
option(HUM_BUILD_DOCS "Enable Hum documentation targets" OFF)
option(HUM_INSTALL "Generate Hum install rules" ${PROJECT_IS_TOP_LEVEL})
option(HUM_ENABLE_SANITIZERS
	"Enable AddressSanitizer and UndefinedBehaviorSanitizer"
	OFF
)

if(HUM_ENABLE_SANITIZERS)
	if(NOT
		CMAKE_SYSTEM_NAME
		MATCHES
		"^(Linux|Darwin)$"
		OR
		NOT
		CMAKE_CXX_COMPILER_ID
		MATCHES
		"^(GNU|Clang|AppleClang)$"
	)
		message(FATAL_ERROR
			"HUM_ENABLE_SANITIZERS requires GCC or Clang on Linux or macOS"
		)
	endif()
	set(hum_sanitizer_flag -fsanitize=address,undefined)
endif()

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
			"pass a cross-toolchain file with -DCMAKE_TOOLCHAIN_FILE=..."
		)
	endif()
endif()

add_custom_target(hum_refresh_version
	COMMAND "${CMAKE_COMMAND}" "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
		"-DHUM_VERSION_SOURCE_DIR=${HUM_VERSION_SOURCE_DIR}"
		"-DHUM_VERSION_HEADER=${HUM_VERSION_HEADER}"
		"-DHUM_VERSION_OVERRIDE=${HUM_VERSION_OVERRIDE}"
		"-DHUM_VERSION_COMMIT_OVERRIDE=${HUM_VERSION_COMMIT_OVERRIDE}"
		"-DHUM_VERSION_DISTANCE_OVERRIDE=${HUM_VERSION_DISTANCE_OVERRIDE}"
		"-DHUM_VERSION_DIRTY_OVERRIDE=${HUM_VERSION_DIRTY_OVERRIDE}" -P
		"${CMAKE_CURRENT_SOURCE_DIR}/cmake/Version.cmake"
	BYPRODUCTS "${HUM_VERSION_HEADER}"
	VERBATIM
)

function(hum_enable_warnings target)
	if(MSVC)
		target_compile_options(${target} PRIVATE /W4)
	elseif(CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang|AppleClang)$")
		target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
	endif()
endfunction()

function(hum_instrument_target target)
	if(HUM_ENABLE_SANITIZERS)
		target_compile_options(${target}
			PRIVATE
				${hum_sanitizer_flag}
				-fno-sanitize-recover=all
				-fno-omit-frame-pointer
		)
	endif()
endfunction()

add_library(hum_core STATIC)
add_library(hum::core ALIAS hum_core)
add_dependencies(hum_core hum_refresh_version)
target_compile_features(hum_core PUBLIC cxx_std_20)
set_target_properties(hum_core PROPERTIES CXX_EXTENSIONS OFF EXPORT_NAME core)
hum_enable_warnings(hum_core)
hum_instrument_target(hum_core)
if(HUM_ENABLE_SANITIZERS)
	# A static library needs its consumer to link the sanitizer runtimes.
	target_link_options(hum_core INTERFACE ${hum_sanitizer_flag})
endif()
target_sources(hum_core
	PRIVATE
		src/core/AudioBuffer.cpp
		src/core/Version.cpp
	PUBLIC
	FILE_SET HEADERS
	BASE_DIRS
	include
	FILES
	include/hum/core/AudioBuffer.hpp
	include/hum/core/Math.hpp
	include/hum/core/ProcessingContext.hpp
	include/hum/core/SampleRate.hpp
	include/hum/core/Time.hpp
	include/hum/core/Version.hpp
)
target_include_directories(hum_core
	PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/core"
)

add_library(hum_dsp STATIC)
add_library(hum::dsp ALIAS hum_dsp)
target_link_libraries(hum_dsp PUBLIC hum::core)
target_compile_features(hum_dsp PUBLIC cxx_std_20)
set_target_properties(hum_dsp PROPERTIES CXX_EXTENSIONS OFF EXPORT_NAME dsp)
hum_enable_warnings(hum_dsp)
hum_instrument_target(hum_dsp)
target_sources(hum_dsp
	PRIVATE
		src/dsp/Automation.cpp
		src/dsp/Biquad.cpp
		src/dsp/Convolution.cpp
		src/dsp/Conversions.cpp
		src/dsp/Dynamics.cpp
		src/dsp/Effects.cpp
		src/dsp/Envelope.cpp
		src/dsp/Fft.cpp
		src/dsp/Gain.cpp
		src/dsp/Generator.cpp
		src/dsp/Iir.cpp
		src/dsp/Instruments.cpp
		src/dsp/Lfo.cpp
		src/dsp/Modulation.cpp
		src/dsp/Oscillator.cpp
		src/dsp/PhysicalModel.cpp
		src/dsp/PitchShift.cpp
		src/dsp/Resampler.cpp
		src/dsp/SamplePlayback.cpp
		src/dsp/Spectrum.cpp
		src/dsp/StateVariableFilter.cpp
		src/dsp/Wavetable.cpp
	PUBLIC
	FILE_SET HEADERS
	BASE_DIRS
	include
	FILES
	include/hum/dsp/Automation.hpp
	include/hum/dsp/Biquad.hpp
	include/hum/dsp/Constants.hpp
	include/hum/dsp/Convolution.hpp
	include/hum/dsp/Conversions.hpp
	include/hum/dsp/Effects.hpp
	include/hum/dsp/Envelope.hpp
	include/hum/dsp/Fft.hpp
	include/hum/dsp/Gain.hpp
	include/hum/dsp/Generator.hpp
	include/hum/dsp/Iir.hpp
	include/hum/dsp/Instruments.hpp
	include/hum/dsp/Interpolation.hpp
	include/hum/dsp/Lfo.hpp
	include/hum/dsp/Math.hpp
	include/hum/dsp/Modulation.hpp
	include/hum/dsp/Oscillator.hpp
	include/hum/dsp/PhysicalModel.hpp
	include/hum/dsp/Processor.hpp
	include/hum/dsp/Random.hpp
	include/hum/dsp/Resampler.hpp
	include/hum/dsp/SamplePlayback.hpp
	include/hum/dsp/Spectrum.hpp
	include/hum/dsp/StateVariableFilter.hpp
	include/hum/dsp/Tempo.hpp
	include/hum/dsp/Wavetable.hpp
	include/hum/dsp/Windows.hpp
)

add_library(hum_io STATIC)
add_library(hum::io ALIAS hum_io)
target_link_libraries(hum_io PUBLIC hum::core)
set_target_properties(hum_io PROPERTIES CXX_EXTENSIONS OFF EXPORT_NAME io)
hum_enable_warnings(hum_io)
hum_instrument_target(hum_io)
target_sources(hum_io
	PRIVATE src/io/WavWriter.cpp
	PUBLIC
	FILE_SET HEADERS
	BASE_DIRS
	include
	FILES
	include/hum/io/WavWriter.hpp
)

add_library(hum_dsl STATIC)
add_library(hum::dsl ALIAS hum_dsl)
target_compile_features(hum_dsl PUBLIC cxx_std_20)
set_target_properties(hum_dsl PROPERTIES CXX_EXTENSIONS OFF EXPORT_NAME dsl)
hum_enable_warnings(hum_dsl)
hum_instrument_target(hum_dsl)
if(HUM_ENABLE_SANITIZERS)
	target_link_options(hum_dsl INTERFACE ${hum_sanitizer_flag})
endif()
target_sources(hum_dsl
	PRIVATE
		src/dsl/Lexer.cpp
		src/dsl/Parser.cpp
		src/dsl/Semantic.cpp
		src/dsl/SourceManager.cpp
	PUBLIC
	FILE_SET HEADERS
	BASE_DIRS
	include
	FILES
	include/hum/dsl/Lexer.hpp
	include/hum/dsl/Parser.hpp
	include/hum/dsl/Semantic.hpp
	include/hum/dsl/ast/Node.hpp
	include/hum/dsl/ast/Nodes.hpp
	include/hum/dsl/SourceManager.hpp
)

if(HUM_BUILD_TOOLS)
	add_executable(hum_cli tools/cli/Main.cpp)
	target_link_libraries(hum_cli PRIVATE hum::core)
	set_target_properties(hum_cli PROPERTIES OUTPUT_NAME hum CXX_EXTENSIONS OFF)
	hum_enable_warnings(hum_cli)
	hum_instrument_target(hum_cli)
endif()

if(HUM_INSTALL)
	include(GNUInstallDirs)
	include(CMakePackageConfigHelpers)

	set(hum_package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/Hum")
	configure_package_config_file(
		cmake/HumConfig.cmake.in
		"${CMAKE_CURRENT_BINARY_DIR}/HumConfig.cmake"
		INSTALL_DESTINATION
		"${hum_package_dir}"
	)
	write_basic_package_version_file(
		"${CMAKE_CURRENT_BINARY_DIR}/HumConfigVersion.cmake"
		COMPATIBILITY
		ExactVersion
	)

	install(
		TARGETS
			hum_core
			hum_dsp
			hum_dsl
			hum_io
		EXPORT HumTargets
		ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
		FILE_SET HEADERS
		DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
	)
	install(EXPORT HumTargets NAMESPACE hum:: DESTINATION "${hum_package_dir}")
	install(
		FILES
			"${CMAKE_CURRENT_BINARY_DIR}/HumConfig.cmake"
			"${CMAKE_CURRENT_BINARY_DIR}/HumConfigVersion.cmake"
		DESTINATION "${hum_package_dir}"
	)
	if(HUM_BUILD_TOOLS)
		install(TARGETS hum_cli RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}")
	endif()
endif()

if(PROJECT_IS_TOP_LEVEL)
	include(CTest)
elseif(BUILD_TESTING)
	enable_testing()
endif()
if(BUILD_TESTING)
	add_subdirectory(tests)
endif()

if(HUM_BUILD_EXAMPLES)
	add_subdirectory(examples/synthesis)
endif()

if(HUM_BUILD_DOCS)
	include(cmake/Docs.cmake)
endif()
