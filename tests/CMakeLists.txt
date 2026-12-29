set(EMPTY_SRC "${CMAKE_CURRENT_BINARY_DIR}/empty.cpp")
file(WRITE "${EMPTY_SRC}"
     "// Intentionally empty: satisfies add_executable() source requirement.\n")

function(add_module_test PATH NAME)
    file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/${PATH}/*.cpp")
    if(NOT TEST_SOURCES)
        return()
    endif()

    add_library(${NAME}_objs OBJECT ${TEST_SOURCES})
    target_link_libraries(${NAME}_objs PUBLIC
        compiler-tools Catch2::Catch2 compiler-core)
    target_include_directories(${NAME}_objs PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR})

    add_executable(${NAME} "${EMPTY_SRC}")
    target_link_libraries(${NAME} PRIVATE
        ${NAME}_objs Catch2::Catch2WithMain)
    add_test(NAME ${NAME} COMMAND ${NAME})

    set_property(GLOBAL APPEND PROPERTY ALL_TEST_OBJECT_LIBS ${NAME}_objs)
endfunction()

add_module_test(tools/ograph ograph_tests)
add_module_test(tools/otree otree_tests)
add_module_test(language language_tests)
target_compile_definitions(language_tests_objs PRIVATE
    LANGUAGE_TEST_DIR="${CMAKE_CURRENT_SOURCE_DIR}/language")

get_property(ALL_TEST_OBJECT_LIBS GLOBAL PROPERTY ALL_TEST_OBJECT_LIBS)
if(ALL_TEST_OBJECT_LIBS)
    add_executable(all_tests "${EMPTY_SRC}")
    target_link_libraries(all_tests PRIVATE
        ${ALL_TEST_OBJECT_LIBS} Catch2::Catch2WithMain)
endif()

if(VM_BUILD_LANG_PROGRAMS)
    set(VM_LANG_EXPECTED_arithmetic_expressions 5)
    set(VM_LANG_EXPECTED_arrays_and_grid 12)
    set(VM_LANG_EXPECTED_bitwise_and_logical 55)
    set(VM_LANG_EXPECTED_casts_and_nullptr 65)
    set(VM_LANG_EXPECTED_check_cycles 6)
    set(VM_LANG_EXPECTED_function_calls 27)
    set(VM_LANG_EXPECTED_global_state 7)
    set(VM_LANG_EXPECTED_many_arguments 21)
    set(VM_LANG_EXPECTED_operator_precedence 61)
    set(VM_LANG_EXPECTED_struct_values 6)

    file(GLOB LANG_PROGRAM_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/language/pass/compile/*.lang")
    foreach(LANG_SOURCE ${LANG_PROGRAM_SOURCES})
        get_filename_component(LANG_NAME "${LANG_SOURCE}" NAME_WE)
        vm_add_lang_program(vm_lang_${LANG_NAME} "${LANG_SOURCE}")
        if(DEFINED VM_LANG_EXPECTED_${LANG_NAME})
            add_test(
                NAME vm_lang_${LANG_NAME}_run
                COMMAND "${CMAKE_COMMAND}"
                    "-DEXECUTABLE=$<TARGET_FILE:vm_lang_${LANG_NAME}>"
                    "-DEXPECTED_EXIT_CODE=${VM_LANG_EXPECTED_${LANG_NAME}}"
                    -P "${VM_CHECK_EXIT_SCRIPT}"
            )
        endif()
    endforeach()
endif()
