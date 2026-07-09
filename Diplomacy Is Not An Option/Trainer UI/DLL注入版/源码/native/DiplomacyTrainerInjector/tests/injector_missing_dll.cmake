execute_process(
    COMMAND "${INJECTOR_EXE}" --pid 1 --dll definitely_missing.dll
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error_output
)

if(result EQUAL 0)
    message(FATAL_ERROR "Injector unexpectedly succeeded: ${output}${error_output}")
endif()

string(FIND "${output}" "\"code\":\"dll_missing\"" code_position)
if(code_position EQUAL -1)
    message(FATAL_ERROR "Injector did not return dll_missing JSON. Output: ${output}${error_output}")
endif()
