file(MAKE_DIRECTORY "${output}/single" "${output}/waveforms")
execute_process(COMMAND "${sine}" "${output}/single/sine.wav" COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${waveforms}" "${output}/waveforms" COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${sine}" "${output}" RESULT_VARIABLE rejected)
if(NOT rejected STREQUAL "1")
	message(FATAL_ERROR "Sine example did not report failure when writing to a directory")
endif()

set(files single/sine waveforms/sine waveforms/triangle waveforms/sawtooth waveforms/square waveforms/pulse)
foreach(name IN LISTS files)
	set(wav "${output}/${name}.wav")
	file(SIZE "${wav}" size)
	file(READ "${wav}" header LIMIT 44 HEX)
	if(NOT size EQUAL 192044 OR NOT header STREQUAL
	   "5249464624ee020057415645666d7420100000000100010080bb000000770100020010006461746100ee0200")
		message(FATAL_ERROR "Unexpected PCM format or duration for ${wav}")
	endif()
endforeach()

if(python)
	execute_process(COMMAND "${python}" "${CMAKE_CURRENT_LIST_DIR}/ReadSynthesisWav.py" "${output}"
		COMMAND_ERROR_IS_FATAL ANY)
endif()
