add_library(compiler-ast STATIC
    src/types.cpp
)

target_include_directories(compiler-ast PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${GENERATED_DIR}
)
target_include_directories(compiler-ast PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}../semantics/include
    ${GENERATED_DIR}
)

target_link_libraries(compiler-ast PUBLIC compiler-tools compiler-semantics)
add_dependencies(compiler-ast grammar-gen)
