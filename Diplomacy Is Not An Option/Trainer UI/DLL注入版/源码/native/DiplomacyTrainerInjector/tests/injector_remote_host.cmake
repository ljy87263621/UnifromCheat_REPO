execute_process(
    COMMAND powershell -NoProfile -ExecutionPolicy Bypass -Command
        "$p = Start-Process -FilePath '${HOST_EXE}' -PassThru -WindowStyle Hidden; Write-Output $p.Id"
    OUTPUT_VARIABLE host_pid_output
    ERROR_VARIABLE host_start_error
    RESULT_VARIABLE start_result
)

if(NOT start_result EQUAL 0)
    message(FATAL_ERROR "Failed to start host: ${host_start_error}")
endif()

string(STRIP "${host_pid_output}" host_pid)
if(NOT host_pid MATCHES "^[0-9]+$")
    message(FATAL_ERROR "Could not read host pid: ${host_pid_output}")
endif()

execute_process(COMMAND powershell -NoProfile -ExecutionPolicy Bypass -Command "Start-Sleep -Milliseconds 250")

execute_process(
    COMMAND "${INJECTOR_EXE}" --pid "${host_pid}" --dll "${TRAINER_DLL}" --timeout-ms 5000 --shutdown-after-health
    RESULT_VARIABLE inject_result
    OUTPUT_VARIABLE inject_output
    ERROR_VARIABLE inject_error
    TIMEOUT 10
)

execute_process(COMMAND taskkill /PID "${host_pid}" /T /F OUTPUT_QUIET ERROR_QUIET)

if(NOT inject_result EQUAL 0)
    message(FATAL_ERROR "Injector failed. Output=${inject_output} Error=${inject_error}")
endif()

string(FIND "${inject_output}" "\"ok\":true" ok_position)
string(FIND "${inject_output}" "\"healthOk\":true" health_position)
string(FIND "${inject_output}" "\"shutdownOk\":true" shutdown_position)
if(ok_position EQUAL -1 OR health_position EQUAL -1 OR shutdown_position EQUAL -1)
    message(FATAL_ERROR "Injector did not report full health/shutdown success: ${inject_output}${inject_error}")
endif()
