find_package(GTest 1.17.0 EXACT CONFIG QUIET)

if(NOT TARGET GTest::gtest_main)
	include(FetchContent)

	set(BUILD_GMOCK OFF)
	set(INSTALL_GTEST OFF)
	set(gtest_force_shared_crt ON)
	FetchContent_Declare(
		googletest
		URL
		https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.17.0
		URL_HASH
		SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
	)
	FetchContent_MakeAvailable(googletest)
endif()

include(GoogleTest)

add_executable(hum_core_tests core/AudioBufferTest.cpp core/VersionTest.cpp core/TimeTest.cpp)
foreach(header IN ITEMS AudioBuffer Math ProcessingContext SampleRate Time)
	set(header_check "${CMAKE_CURRENT_BINARY_DIR}/Core${header}Header.cpp")
	file(GENERATE OUTPUT "${header_check}" CONTENT "#include <hum/core/${header}.hpp>\n")
	target_sources(hum_core_tests PRIVATE "${header_check}")
endforeach()
target_link_libraries(hum_core_tests PRIVATE hum_core GTest::gtest_main)
hum_enable_warnings(hum_core_tests)
hum_instrument_target(hum_core_tests)
gtest_discover_tests(hum_core_tests)

add_executable(hum_dsp_tests dsp/AutomationTest.cpp dsp/EnvelopeTest.cpp dsp/EffectsTest.cpp dsp/ModulationTest.cpp dsp/ConstantsTest.cpp dsp/ConversionsTest.cpp dsp/FftTest.cpp dsp/FiltersTest.cpp dsp/GeneratorsTest.cpp
	dsp/InterpolationTest.cpp dsp/MathTest.cpp dsp/OscillatorTest.cpp dsp/ProcessorTest.cpp dsp/RandomTest.cpp dsp/ResamplerTest.cpp
	dsp/SynthesisTest.cpp dsp/TempoTest.cpp dsp/WindowsTest.cpp)
foreach(header IN ITEMS Automation Biquad Conversions Convolution Effects Envelope Fft Gain Generator Iir Instruments Interpolation Lfo Math Modulation Oscillator PhysicalModel Processor Random Resampler SamplePlayback Spectrum StateVariableFilter Tempo Wavetable Windows)
	set(header_check "${CMAKE_CURRENT_BINARY_DIR}/${header}Header.cpp")
	file(GENERATE OUTPUT "${header_check}" CONTENT "#include <hum/dsp/${header}.hpp>\n")
	target_sources(hum_dsp_tests PRIVATE "${header_check}")
endforeach()
target_link_libraries(hum_dsp_tests PRIVATE hum::dsp GTest::gtest_main)
set_target_properties(hum_dsp_tests PROPERTIES CXX_EXTENSIONS OFF)
hum_enable_warnings(hum_dsp_tests)
hum_instrument_target(hum_dsp_tests)
gtest_discover_tests(hum_dsp_tests)

add_executable(hum_dsl_contract_tests dsl/ContractTest.cpp dsl/LexerTest.cpp dsl/ParserTest.cpp dsl/SemanticTest.cpp)
target_link_libraries(hum_dsl_contract_tests PRIVATE hum::dsl hum::dsp GTest::gtest_main)
set_target_properties(hum_dsl_contract_tests PROPERTIES CXX_EXTENSIONS OFF)
hum_enable_warnings(hum_dsl_contract_tests)
hum_instrument_target(hum_dsl_contract_tests)
gtest_discover_tests(hum_dsl_contract_tests)

add_executable(hum_realtime_tests realtime/AllocationProbe.cpp realtime/ProcessingAllocationTest.cpp)
target_link_libraries(hum_realtime_tests PRIVATE hum::dsp GTest::gtest_main)
set_target_properties(hum_realtime_tests PROPERTIES CXX_EXTENSIONS OFF)
hum_enable_warnings(hum_realtime_tests)
hum_instrument_target(hum_realtime_tests)
gtest_discover_tests(hum_realtime_tests)

add_executable(hum_io_tests io/WavWriterTest.cpp)
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/WavWriterHeader.cpp"
	CONTENT "#include <hum/io/WavWriter.hpp>\n")
target_sources(hum_io_tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/WavWriterHeader.cpp")
target_link_libraries(hum_io_tests PRIVATE hum::io GTest::gtest_main)
set_target_properties(hum_io_tests PROPERTIES CXX_EXTENSIONS OFF)
hum_enable_warnings(hum_io_tests)
hum_instrument_target(hum_io_tests)
gtest_discover_tests(hum_io_tests)

if(HUM_BUILD_TOOLS)
	add_test(
		NAME tools.version
		COMMAND "${CMAKE_COMMAND}" "-Dcli=$<TARGET_FILE:hum_cli>"
			"-Demulator=$<TARGET_PROPERTY:hum_cli,CROSSCOMPILING_EMULATOR>" -P
			"${CMAKE_CURRENT_SOURCE_DIR}/integration/CliVersion.cmake"
	)
endif()

if(HUM_INSTALL AND NOT CMAKE_CROSSCOMPILING)
	add_test(
		NAME package.installed_consumer
		COMMAND "${CMAKE_COMMAND}" "-Dhum_build=${PROJECT_BINARY_DIR}"
			"-Dtest_root=${CMAKE_CURRENT_BINARY_DIR}/package-tests/$<CONFIG>"
			"-Dgenerator=${CMAKE_GENERATOR}"
			"-Dgenerator_platform=${CMAKE_GENERATOR_PLATFORM}"
			"-Dgenerator_toolset=${CMAKE_GENERATOR_TOOLSET}"
			"-Dcompiler=${CMAKE_CXX_COMPILER}"
			"-Dosx_architectures=${CMAKE_OSX_ARCHITECTURES}" "-Dconfig=$<CONFIG>"
			"-Dversion=${PROJECT_VERSION}" "-Dctest=${CMAKE_CTEST_COMMAND}" -P
			"${CMAKE_CURRENT_SOURCE_DIR}/integration/InstalledPackage.cmake"
	)
endif()

set(hum_version_scenarios archive)
if(Git_FOUND)
	list(APPEND hum_version_scenarios tags refresh worktree)
endif()
foreach(scenario IN LISTS hum_version_scenarios)
	add_test(
		NAME "version.integration.${scenario}"
		COMMAND "${CMAKE_COMMAND}" "-Dscenario=${scenario}"
			"-Dhum_source=${PROJECT_SOURCE_DIR}"
			"-Dtest_root=${CMAKE_CURRENT_BINARY_DIR}/version-tests/$<CONFIG>/${scenario}"
			"-DGIT_EXECUTABLE=${GIT_EXECUTABLE}" "-Dgenerator=${CMAKE_GENERATOR}"
			"-Dgenerator_platform=${CMAKE_GENERATOR_PLATFORM}"
			"-Dgenerator_toolset=${CMAKE_GENERATOR_TOOLSET}" "-Dconfig=$<CONFIG>" -P
			"${CMAKE_CURRENT_SOURCE_DIR}/integration/VersionDetection.cmake"
	)
endforeach()
