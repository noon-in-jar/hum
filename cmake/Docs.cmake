find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)
find_program(HUM_MRDOCS_EXECUTABLE NAMES mrdocs REQUIRED)

execute_process(
	COMMAND "${HUM_MRDOCS_EXECUTABLE}" --version
	RESULT_VARIABLE hum_mrdocs_status
	OUTPUT_VARIABLE hum_mrdocs_version
)
set(hum_mrdocs_minimum "2026.9.4")
if(NOT hum_mrdocs_status STREQUAL "0"
	OR NOT hum_mrdocs_version MATCHES "Release: ([0-9]+\\.[0-9]+\\.[0-9]+)([\r\n]|$)")
	message(FATAL_ERROR "Could not determine the Mr.Docs release from ${HUM_MRDOCS_EXECUTABLE}")
endif()
if(CMAKE_MATCH_1 VERSION_LESS hum_mrdocs_minimum)
	message(FATAL_ERROR "Hum documentation requires Mr.Docs release ${hum_mrdocs_minimum} or newer (found ${CMAKE_MATCH_1})")
endif()

set(hum_docs_source "${PROJECT_SOURCE_DIR}/docs")
set(hum_docs_build "${PROJECT_BINARY_DIR}/docs")
set(hum_docs_reference "${hum_docs_build}/reference")
set(hum_docs_content "${hum_docs_build}/content")
set(hum_docs_site "${hum_docs_build}/pages/api")
configure_file("${hum_docs_source}/mkdocs.yml" "${hum_docs_build}/mkdocs.yml" @ONLY)

configure_file("${hum_docs_source}/add_reference_navigation.py"
	"${hum_docs_build}/add_reference_navigation.py" COPYONLY)

add_custom_target(hum_api_docs
	COMMAND "${CMAKE_COMMAND}" -E rm -rf "${hum_docs_reference}"
	COMMAND "${HUM_MRDOCS_EXECUTABLE}" "${hum_docs_source}/mrdocs.yml"
		"--output=${hum_docs_reference}"
	VERBATIM
)

add_executable(hum_version_example "${PROJECT_SOURCE_DIR}/examples/Version.cpp")
target_link_libraries(hum_version_example PRIVATE hum::core)
hum_enable_warnings(hum_version_example)
hum_instrument_target(hum_version_example)

if(BUILD_TESTING)
	add_test(NAME docs.version_example COMMAND hum_version_example)
endif()

add_custom_target(hum_docs
	COMMAND "${CMAKE_COMMAND}" -E rm -rf "${hum_docs_content}"
	COMMAND "${CMAKE_COMMAND}" -E copy_directory "${hum_docs_source}" "${hum_docs_content}"
	COMMAND "${CMAKE_COMMAND}" -E copy_directory "${hum_docs_reference}" "${hum_docs_content}/reference"
	COMMAND "${CMAKE_COMMAND}" -E make_directory "${hum_docs_content}/branding/logos"
	COMMAND "${CMAKE_COMMAND}" -E copy
		"${PROJECT_SOURCE_DIR}/branding/logos/hum-horizontal.svg"
		"${PROJECT_SOURCE_DIR}/branding/logos/hum-horizontal-light.svg"
		"${PROJECT_SOURCE_DIR}/branding/logos/hum-app-icon.svg"
		"${hum_docs_content}/branding/logos"
	COMMAND "${CMAKE_COMMAND}" -E copy_directory "${PROJECT_SOURCE_DIR}/branding/icons" "${hum_docs_content}/branding/icons"
	COMMAND "${CMAKE_COMMAND}" -E copy
		"${PROJECT_SOURCE_DIR}/branding/colors.css"
		"${PROJECT_SOURCE_DIR}/branding/waveform-grid.svg"
		"${hum_docs_content}/branding"
	COMMAND "${Python3_EXECUTABLE}" -m mkdocs build --strict --config-file "${hum_docs_build}/mkdocs.yml"
	COMMAND "${Python3_EXECUTABLE}" "${hum_docs_source}/check_links.py" "${hum_docs_site}"
		https://noon-in-jar.github.io/hum/api/
	DEPENDS hum_api_docs hum_version_example
	VERBATIM
)
