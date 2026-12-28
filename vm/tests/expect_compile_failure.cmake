# Runs chibicc expecting a compilation failure (used for NREGS < 16).
execute_process(
    COMMAND "${CHIBICC}" -c -o "${CMAKE_CURRENT_BINARY_DIR}/nregs_fail.o"
            "-I${INCLUDE_DIR}" "-DNREGS=15" "${SOURCE}"
    RESULT_VARIABLE result
    OUTPUT_QUIET
    ERROR_QUIET
)
if(result EQUAL 0)
    message(FATAL_ERROR "compilation with NREGS=15 unexpectedly succeeded")
endif()
