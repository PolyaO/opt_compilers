add_library(compiler-core STATIC
    src/compiler.cpp
)

target_include_directories(compiler-core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${GENERATED_DIR}
)

target_link_libraries(compiler-core PUBLIC
    compiler-parser
    compiler-semantics
    compiler-hir
    compiler-lir
)
