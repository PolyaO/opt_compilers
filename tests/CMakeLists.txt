# Пустой файл — нужен только чтобы add_executable() принял хоть один source.
# Содержимое — пустой TU, никакого main() там нет.
set(EMPTY_SRC "${CMAKE_CURRENT_BINARY_DIR}/empty.cpp")
file(WRITE "${EMPTY_SRC}"
     "// Intentionally empty: satisfies add_executable() source requirement.\n")

function(add_module_test PATH NAME)
    file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/${PATH}/*.cpp")
    if(NOT TEST_SOURCES)
        return()
    endif()

    # OBJECT, а не STATIC: .o файлы с тест-кейсами НЕ будут выброшены линкером
    # (в статической библиотеке .o без внешних ссылок может быть отброшен,
    # а вместе с ним и регистрация TEST_CASE через static-инициализатор).
    add_library(${NAME}_objs OBJECT ${TEST_SOURCES})
    target_link_libraries(${NAME}_objs PUBLIC
        polk-compiler-tools Catch2::Catch2)     # Catch2 без Main — там нет main()
    target_include_directories(${NAME}_objs PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR})

    # Гранулярный бинарник. Связываем ${NAME}_objs через target_link_libraries —
    # CMake сам добавит его .o в executable и заодно пропагирует include-пути.
    add_executable(${NAME} "${EMPTY_SRC}")
    target_link_libraries(${NAME} PRIVATE
        ${NAME}_objs Catch2::Catch2WithMain)
    add_test(NAME ${NAME} COMMAND ${NAME})

    set_property(GLOBAL APPEND PROPERTY ALL_TEST_OBJECT_LIBS ${NAME}_objs)
endfunction()

add_module_test(tools/ograph ograph_tests)
add_module_test(tools/otree  otree_tests)
# add_module_test(lexer/...   lexer_tests)
# ...

get_property(ALL_TEST_OBJECT_LIBS GLOBAL PROPERTY ALL_TEST_OBJECT_LIBS)
if(ALL_TEST_OBJECT_LIBS)
    add_executable(all_tests "${EMPTY_SRC}")
    target_link_libraries(all_tests PRIVATE
        ${ALL_TEST_OBJECT_LIBS} Catch2::Catch2WithMain)
endif()
