add_library(compiler-parser STATIC
    src/parse_driver.cpp
    src/parser_impl.cpp
    ${GENERATED_DIR}/parse.cpp
    ${GENERATED_DIR}/lexer_yy.cpp
)

target_include_directories(compiler-parser PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${GENERATED_DIR}
)

target_link_libraries(compiler-parser PUBLIC compiler-ast)
add_dependencies(compiler-parser grammar-gen)
