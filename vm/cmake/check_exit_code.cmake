# Runs an executable and checks its exit status.
# Inputs: EXECUTABLE, EXPECTED_EXIT_CODE

execute_process(
    COMMAND "${EXECUTABLE}"
    RESULT_VARIABLE result
)
if(NOT result EQUAL EXPECTED_EXIT_CODE)
    message(FATAL_ERROR
        "${EXECUTABLE}: expected exit code ${EXPECTED_EXIT_CODE}, got ${result}")
endif()
