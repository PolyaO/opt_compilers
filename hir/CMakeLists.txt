add_library(compiler-hir STATIC
    src/builder.cpp
    src/constant.cpp
    src/function.cpp
    src/operation.cpp
    src/translation_unit.cpp
    src/value.cpp
)

target_include_directories(compiler-hir PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(compiler-hir PUBLIC compiler-semantics)
