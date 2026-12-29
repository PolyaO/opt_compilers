# Compiles a vm.h-based C source and the VM runtime with chibicc using the
# same NREGS value.  If the source itself defines NREGS (as generated LIR -> C
# files do), that value is extracted and used for both translation units.
#
# Inputs (passed with -D):
#   CHIBICC, INCLUDE_DIR, SOURCE, RUNTIME_SOURCE,
#   PROGRAM_OBJECT, RUNTIME_OBJECT, DEFAULT_NREGS, EXTRA_FLAGS_JOINED

if(NOT DEFINED DEFAULT_NREGS OR DEFAULT_NREGS STREQUAL "")
    set(DEFAULT_NREGS 16)
endif()

set(NREGS_VALUE "${DEFAULT_NREGS}")
if(EXISTS "${SOURCE}")
    file(READ "${SOURCE}" source_contents)
    if(source_contents MATCHES "#define[ \t]+NREGS[ \t]+([0-9]+)")
        set(NREGS_VALUE "${CMAKE_MATCH_1}")
    elseif(source_contents MATCHES "#define[ \t]+NREGS[ \t]+\\(([0-9]+)\\)")
        set(NREGS_VALUE "${CMAKE_MATCH_1}")
    endif()
endif()

set(extra_flags "")
if(DEFINED EXTRA_FLAGS_JOINED AND NOT EXTRA_FLAGS_JOINED STREQUAL "")
    string(REPLACE "|" ";" extra_flags "${EXTRA_FLAGS_JOINED}")
endif()

execute_process(
    COMMAND "${CHIBICC}" -c -o "${PROGRAM_OBJECT}"
            "-I${INCLUDE_DIR}" "-DNREGS=${NREGS_VALUE}" ${extra_flags}
            "${SOURCE}"
    RESULT_VARIABLE program_result
)
if(NOT program_result EQUAL 0)
    message(FATAL_ERROR
        "chibicc failed to compile ${SOURCE} (NREGS=${NREGS_VALUE})")
endif()

execute_process(
    COMMAND "${CHIBICC}" -c -o "${RUNTIME_OBJECT}"
            "-I${INCLUDE_DIR}" "-DNREGS=${NREGS_VALUE}"
            "${RUNTIME_SOURCE}"
    RESULT_VARIABLE runtime_result
)
if(NOT runtime_result EQUAL 0)
    message(FATAL_ERROR
        "chibicc failed to compile the VM runtime (NREGS=${NREGS_VALUE})")
endif()
