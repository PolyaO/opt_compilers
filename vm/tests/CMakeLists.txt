vm_add_c_executable(vm_generated_sample generated_sample.c NREGS 16)
add_test(NAME vm_generated_sample
    COMMAND $<TARGET_FILE:vm_generated_sample>)

vm_add_c_executable(vm_virtual_registers virtual_registers_sample.c NREGS 64)
add_test(NAME vm_virtual_registers
    COMMAND $<TARGET_FILE:vm_virtual_registers>)

vm_add_c_executable(vm_runtime_wrappers runtime_wrappers.c NREGS 16)
add_test(NAME vm_runtime_wrappers
    COMMAND $<TARGET_FILE:vm_runtime_wrappers>)

vm_add_c_executable(vm_ecall_stack_args ecall_stack_args.c NREGS 16)
add_test(NAME vm_ecall_stack_args
    COMMAND $<TARGET_FILE:vm_ecall_stack_args>)

vm_add_c_executable(vm_main_args main_args.c NREGS 16)
add_test(NAME vm_main_args
    COMMAND $<TARGET_FILE:vm_main_args> one two)

vm_add_c_executable(vm_trap_division trap_division.c NREGS 16)
add_test(NAME vm_trap_division
    COMMAND $<TARGET_FILE:vm_trap_division>)
set_tests_properties(vm_trap_division PROPERTIES WILL_FAIL TRUE)

# NREGS smaller than 16 must fail to compile.
add_test(
    NAME vm_nregs_too_small
    COMMAND "${CMAKE_COMMAND}"
        -DCHIBICC=${CHIBICC_EXECUTABLE}
        -DSOURCE=${VM_RUNTIME_SOURCE}
        -DINCLUDE_DIR=${VM_INCLUDE_DIR}
        -P "${CMAKE_CURRENT_SOURCE_DIR}/expect_compile_failure.cmake"
)
