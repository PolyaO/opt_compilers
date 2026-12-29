# Virtual machine for the target LIR machine.
#
# This directory provides:
#   * the vm.h header with the pseudo-assembler macros (vm/include/vm.h);
#   * the VM runtime (vm/src/vm_runtime.c);
#   * a CMake rule that fetches and builds chibicc inside the build tree;
#   * reusable CMake functions to build programs using vm.h and to build
#     arbitrary .lang programs through the compiler once LIR -> C code
#     generation (compiler -o <out.c>) is available.

enable_language(C)

find_program(VM_GIT_EXECUTABLE NAMES git REQUIRED)
find_program(VM_MAKE_EXECUTABLE NAMES make gmake REQUIRED)

set(VM_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include"
    CACHE INTERNAL "Directory containing vm.h")
set(VM_HEADER "${VM_INCLUDE_DIR}/vm.h"
    CACHE INTERNAL "Path to vm.h")
set(VM_RUNTIME_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/vm_runtime.c"
    CACHE INTERNAL "Path to the VM runtime source")
set(VM_COMPILE_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/cmake/compile_vm_objects.cmake"
    CACHE INTERNAL "CMake script compiling VM objects with matching NREGS")
set(VM_CHECK_EXIT_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/cmake/check_exit_code.cmake"
    CACHE INTERNAL "CMake script checking an executable exit code")

# ---------------------------------------------------------------------------
# chibicc: pinned, fetched and built inside the build tree.
#
# The output of the custom command is the chibicc binary itself.  Therefore a
# repeated build in an existing build tree considers the target up-to-date and
# does nothing, while deleting the build tree makes the binary disappear and
# causes the dependency to be fetched and built again.
# ---------------------------------------------------------------------------
set(CHIBICC_REPOSITORY "https://github.com/rui314/chibicc"
    CACHE STRING "chibicc git repository")
set(CHIBICC_COMMIT "90d1f7f199cc55b13c7fdb5839d1409806633fdb"
    CACHE STRING "Pinned chibicc commit hash")
set(CHIBICC_DIR "${CMAKE_BINARY_DIR}/third_party/chibicc"
    CACHE INTERNAL "Build-tree location of chibicc")
set(CHIBICC_EXECUTABLE "${CHIBICC_DIR}/chibicc"
    CACHE FILEPATH "Path to the built chibicc executable")

file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/third_party")

add_custom_command(
    OUTPUT "${CHIBICC_EXECUTABLE}"
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${CHIBICC_DIR}"
    COMMAND "${VM_GIT_EXECUTABLE}" clone --quiet
            "${CHIBICC_REPOSITORY}" "${CHIBICC_DIR}"
    COMMAND "${VM_GIT_EXECUTABLE}" -C "${CHIBICC_DIR}" checkout --quiet
            "${CHIBICC_COMMIT}"
    COMMAND "${VM_MAKE_EXECUTABLE}" -C "${CHIBICC_DIR}" chibicc
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    COMMENT "Fetching and building chibicc (${CHIBICC_COMMIT})"
    VERBATIM
)
add_custom_target(chibicc ALL DEPENDS "${CHIBICC_EXECUTABLE}")

# ---------------------------------------------------------------------------
# Build the VM runtime standalone as a build-time sanity check.  Programs
# built with the functions below compile their own runtime copy with the same
# NREGS as the generated translation unit.
# ---------------------------------------------------------------------------
set(VM_RUNTIME_OBJECT "${CMAKE_CURRENT_BINARY_DIR}/vm_runtime.o")
add_custom_command(
    OUTPUT "${VM_RUNTIME_OBJECT}"
    COMMAND "${CHIBICC_EXECUTABLE}" -c -o "${VM_RUNTIME_OBJECT}"
            "-I${VM_INCLUDE_DIR}" "-DNREGS=16" "${VM_RUNTIME_SOURCE}"
    DEPENDS "${VM_RUNTIME_SOURCE}" "${VM_HEADER}" chibicc
    WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
    COMMENT "Compiling VM runtime with chibicc"
    VERBATIM
)
add_custom_target(vm_runtime ALL DEPENDS "${VM_RUNTIME_OBJECT}")

# ---------------------------------------------------------------------------
# vm_add_c_executable(<target> <source.c> [NREGS <n>]
#                     [COMPILE_OPTIONS ...] [LINK_OPTIONS ...])
#
# Compiles a C file written against vm.h together with the VM runtime using
# chibicc (without optimization, with the same NREGS and include path), then
# links the resulting object files with the system C driver and libc.
# ---------------------------------------------------------------------------
function(vm_add_c_executable target source)
    cmake_parse_arguments(ARG "" "NREGS;OUTPUT_DIR"
        "COMPILE_OPTIONS;LINK_OPTIONS;DEPENDS" ${ARGN})

    if(NOT DEFINED ARG_NREGS OR ARG_NREGS STREQUAL "")
        set(ARG_NREGS 16)
    endif()

    if(NOT IS_ABSOLUTE "${source}")
        set(source "${CMAKE_CURRENT_SOURCE_DIR}/${source}")
    endif()

    if(ARG_OUTPUT_DIR)
        set(out_dir "${ARG_OUTPUT_DIR}")
    else()
        set(out_dir "${CMAKE_CURRENT_BINARY_DIR}/vm_${target}")
    endif()
    file(MAKE_DIRECTORY "${out_dir}")

    set(program_object "${out_dir}/${target}.o")
    set(runtime_object "${out_dir}/${target}_runtime.o")
    set(extra_flags_joined "")
    if(ARG_COMPILE_OPTIONS)
        list(JOIN ARG_COMPILE_OPTIONS "|" extra_flags_joined)
    endif()

    add_custom_command(
        OUTPUT "${program_object}" "${runtime_object}"
        COMMAND "${CMAKE_COMMAND}"
                "-DCHIBICC=${CHIBICC_EXECUTABLE}"
                "-DINCLUDE_DIR=${VM_INCLUDE_DIR}"
                "-DSOURCE=${source}"
                "-DRUNTIME_SOURCE=${VM_RUNTIME_SOURCE}"
                "-DPROGRAM_OBJECT=${program_object}"
                "-DRUNTIME_OBJECT=${runtime_object}"
                "-DDEFAULT_NREGS=${ARG_NREGS}"
                "-DEXTRA_FLAGS_JOINED=${extra_flags_joined}"
                -P "${VM_COMPILE_SCRIPT}"
        DEPENDS "${source}" "${VM_RUNTIME_SOURCE}" "${VM_HEADER}"
                chibicc ${ARG_DEPENDS}
        WORKING_DIRECTORY "${out_dir}"
        COMMENT "Compiling ${source} and VM runtime with chibicc"
        VERBATIM
    )

    set_source_files_properties(
        "${program_object}" "${runtime_object}"
        PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE
    )

    add_executable(${target} "${program_object}" "${runtime_object}")
    set_target_properties(${target} PROPERTIES LINKER_LANGUAGE C)
    add_dependencies(${target} chibicc)
    if(ARG_LINK_OPTIONS)
        target_link_options(${target} PRIVATE ${ARG_LINK_OPTIONS})
    endif()

    set(${target}_EXECUTABLE "$<TARGET_FILE:${target}>" PARENT_SCOPE)
endfunction()

# ---------------------------------------------------------------------------
# vm_add_lang_program(<target> <source.lang> [NREGS <n>]
#                     [COMPILER <path>] [COMPILER_OPTIONS ...]
#                     [COMPILE_OPTIONS ...] [LINK_OPTIONS ...])
#
# Rule for an arbitrary .lang file -> executable:
#
#   .lang --(compiler ... -o out.c)--> out.c
#         --(chibicc + vm runtime)--> executable
#
# The future compiler code generation is expected to accept
#   <compiler> [options] -o <output.c> <input.lang>
# and emit a C translation unit that includes vm.h and uses VM_MAIN(...).
# Extra compiler arguments (for example existing positional output paths)
# can be supplied through COMPILER_OPTIONS or VM_LANG_COMPILER_OPTIONS.
# ---------------------------------------------------------------------------
set(VM_LANG_COMPILER_OPTIONS ""
    CACHE STRING "Extra arguments passed to the compiler before -o when building .lang programs")

function(vm_add_lang_program target source)
    cmake_parse_arguments(ARG "" "NREGS;COMPILER;OUTPUT_C"
        "COMPILER_OPTIONS;COMPILE_OPTIONS;LINK_OPTIONS" ${ARGN})

    if(NOT DEFINED ARG_NREGS OR ARG_NREGS STREQUAL "")
        set(ARG_NREGS 16)
    endif()

    if(NOT IS_ABSOLUTE "${source}")
        set(source "${CMAKE_CURRENT_SOURCE_DIR}/${source}")
    endif()

    if(ARG_COMPILER)
        set(compiler_command "${ARG_COMPILER}")
        set(compiler_target "")
    elseif(TARGET compiler)
        set(compiler_command "$<TARGET_FILE:compiler>")
        set(compiler_target compiler)
    else()
        message(FATAL_ERROR
            "vm_add_lang_program(${target}): no compiler target and no "
            "COMPILER argument was provided")
    endif()

    if(ARG_OUTPUT_C)
        set(generated_c "${ARG_OUTPUT_C}")
    else()
        set(generated_c "${CMAKE_CURRENT_BINARY_DIR}/${target}.vm.c")
    endif()

    set(generator_dependencies "${source}")
    if(compiler_target)
        list(APPEND generator_dependencies "${compiler_target}")
    endif()

    add_custom_command(
        OUTPUT "${generated_c}"
        COMMAND "${compiler_command}"
                ${VM_LANG_COMPILER_OPTIONS}
                ${ARG_COMPILER_OPTIONS}
                -o "${generated_c}" "${source}"
        DEPENDS ${generator_dependencies}
        WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
        COMMENT "Generating VM C code for ${source}"
        VERBATIM
    )

    vm_add_c_executable(${target} "${generated_c}"
        NREGS "${ARG_NREGS}"
        COMPILE_OPTIONS ${ARG_COMPILE_OPTIONS}
        LINK_OPTIONS ${ARG_LINK_OPTIONS}
        DEPENDS "${generated_c}"
    )
    if(compiler_target)
        add_dependencies(${target} ${compiler_target})
    endif()

    set(${target}_EXECUTABLE "$<TARGET_FILE:${target}>" PARENT_SCOPE)
endfunction()

# When compiler code generation (LIR -> C via -o) is implemented, setting
# VM_BUILD_LANG_PROGRAMS=ON builds every compile-pass .lang test program with
# the rule above.
option(VM_BUILD_LANG_PROGRAMS
    "Build .lang programs through compiler -o and the VM" ON)

# Convenience aliases.
function(vm_add_program target source)
    vm_add_lang_program(${target} ${source} ${ARGN})
endfunction()

function(vm_add_lang_executable target source)
    vm_add_lang_program(${target} ${source} ${ARGN})
endfunction()

# ---------------------------------------------------------------------------
# VM tests
# ---------------------------------------------------------------------------
if(TESTING)
    add_subdirectory(tests)
endif()
