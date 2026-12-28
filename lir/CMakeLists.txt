add_library(compiler-lir STATIC
    src/constant.cpp
    src/function.cpp
    src/instruction.cpp
    src/label.cpp
    src/object.cpp
    src/register.cpp
    src/symbol.cpp
    src/symbol_table.cpp
    src/translation_unit.cpp
)

target_include_directories(compiler-lir PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
