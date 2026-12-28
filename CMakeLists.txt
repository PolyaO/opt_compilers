cmake_minimum_required(VERSION 3.20)
project(opt_compilers VERSION 0.0.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON CACHE INTERNAL "")

find_package(BISON REQUIRED)
find_package(FLEX REQUIRED)

set(GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
file(MAKE_DIRECTORY "${GENERATED_DIR}")

add_custom_command(
    OUTPUT
        "${GENERATED_DIR}/parse.cpp"
        "${GENERATED_DIR}/parser.hpp"
        "${GENERATED_DIR}/location.hh"
    COMMAND
        "${BISON_EXECUTABLE}"
        -o parse.cpp
        "${CMAKE_CURRENT_SOURCE_DIR}/parser/src/parse.yy"
    WORKING_DIRECTORY "${GENERATED_DIR}"
    DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/parser/src/parse.yy"
        "${CMAKE_CURRENT_SOURCE_DIR}/parser/include/parse_driver/rules.hpp"
    VERBATIM
)

add_custom_command(
    OUTPUT
        "${GENERATED_DIR}/lexer_yy.cpp"
    COMMAND
        "${FLEX_EXECUTABLE}"
        -o lexer_yy.cpp
        "${CMAKE_CURRENT_SOURCE_DIR}/parser/src/lexer.l"
    WORKING_DIRECTORY "${GENERATED_DIR}"
    DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/parser/src/lexer.l"
        "${CMAKE_CURRENT_SOURCE_DIR}/parser/include/parse_driver/lexer.hpp"
    VERBATIM
)

add_custom_target(grammar-gen DEPENDS
    "${GENERATED_DIR}/parse.cpp"
    "${GENERATED_DIR}/parser.hpp"
    "${GENERATED_DIR}/location.hh"
    "${GENERATED_DIR}/lexer_yy.cpp"
)

add_subdirectory(tools)
add_subdirectory(ast)
add_subdirectory(parser)
add_subdirectory(semantics)
add_subdirectory(hir)
add_subdirectory(lir)
add_subdirectory(compiler "${CMAKE_CURRENT_BINARY_DIR}/internal_compiler")

add_executable(compiler main.cpp)
target_link_libraries(compiler PRIVATE compiler-core)

option(TESTING "Build tests" ON)
if(TESTING)
    enable_testing()
endif()

add_subdirectory(vm)

if(TESTING)
    find_package(Catch2 REQUIRED)
    add_subdirectory(tests)
endif()

set(cmp_cmd_file "compile_commands.json")
if (EXISTS ${CMAKE_CURRENT_BINARY_DIR}/${cmp_cmd_file})
    configure_file(${CMAKE_CURRENT_BINARY_DIR}/${cmp_cmd_file}
                   ${CMAKE_CURRENT_SOURCE_DIR}/${cmp_cmd_file}
                   COPYONLY)
endif()
