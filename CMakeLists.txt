cmake_minimum_required(VERSION 3.20)
project(polk-compiler VERSION 0.0.1 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON CACHE INTERNAL "")

add_subdirectory(tools)
# add_subdirectory(lexer)
# add_subdirectory(ast)
# add_subdirectory(parser)
# add_subdirectory(semantics)
# add_subdirectory(app)

option(TESTING "Build tests" ON)
if(TESTING)
    enable_testing()                 # без этого ctest не увидит add_test
    find_package(Catch2 REQUIRED)
    add_subdirectory(tests)          # вся логика тестов — в tests/CMakeLists.txt
endif()

# compile commands
set(cmp_cmd_file "compile_commands.json")
if (EXISTS ${CMAKE_CURRENT_BINARY_DIR}/${cmp_cmd_file})
    configure_file(${CMAKE_CURRENT_BINARY_DIR}/${cmp_cmd_file}
                   ${CMAKE_CURRENT_SOURCE_DIR}/${cmp_cmd_file}
                   COPYONLY)
endif()
