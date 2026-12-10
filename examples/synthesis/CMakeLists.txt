add_library(hum_synthesis_render STATIC Render.cpp)
target_link_libraries(hum_synthesis_render PUBLIC hum::dsp hum::io)
set_target_properties(hum_synthesis_render PROPERTIES CXX_EXTENSIONS OFF)
hum_enable_warnings(hum_synthesis_render)
hum_instrument_target(hum_synthesis_render)

foreach(example IN ITEMS sine waveforms)
	set(target "hum_synthesis_${example}")
	add_executable("${target}" "${example}.cpp")
	target_link_libraries("${target}" PRIVATE hum_synthesis_render)
	set_target_properties("${target}" PROPERTIES CXX_EXTENSIONS OFF)
	hum_enable_warnings("${target}")
	hum_instrument_target("${target}")
endforeach()

if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
	find_package(Python3 QUIET COMPONENTS Interpreter)
	if(Python3_Interpreter_FOUND)
		set(synthesis_reader "${Python3_EXECUTABLE}")
	else()
		set(synthesis_reader "")
	endif()
	add_test(NAME examples.synthesis
		COMMAND "${CMAKE_COMMAND}"
			"-Dsine=$<TARGET_FILE:hum_synthesis_sine>"
			"-Dwaveforms=$<TARGET_FILE:hum_synthesis_waveforms>"
			"-Doutput=${CMAKE_CURRENT_BINARY_DIR}/smoke/$<CONFIG>"
			"-Dpython=${synthesis_reader}"
			-P "${PROJECT_SOURCE_DIR}/tests/integration/Synthesis.cmake")
endif()
