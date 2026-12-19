add_library(compiler-semantics STATIC
    src/semantic_analyzer.cpp
    src/type_info.cpp
)

target_include_directories(compiler-semantics PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${GENERATED_DIR}
)

target_link_libraries(compiler-semantics PUBLIC compiler-ast)
