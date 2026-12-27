add_library(compiler-lir STATIC
    src/builder.cpp
    src/instruction.cpp
    src/translation_unit.cpp
)

target_include_directories(compiler-lir PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(compiler-lir PUBLIC compiler-hir compiler-semantics)
