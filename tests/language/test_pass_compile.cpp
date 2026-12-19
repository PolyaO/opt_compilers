#include <catch2/catch_test_macros.hpp>

#include <string>

#include "compiler/compiler.hpp"
#include "language_helpers.hpp"

namespace {

void require_compile_pass(const std::string &relative_path) {
    compiler::Compiler compiler;
    const std::string path = language_file_path(relative_path);
    INFO("language file: " << path);
    REQUIRE(compiler.parse_file(path));
    REQUIRE_FALSE(compiler.has_errors());
}

} // namespace

#define FILENAME_TEST_CASE(filename)                    \
    TEST_CASE(filename, "[language][pass])[compile]") { \
        require_compile_pass(filename);                 \
    }

FILENAME_TEST_CASE("pass/compile/arithmetic_expressions.lang")
FILENAME_TEST_CASE("pass/compile/arrays_and_grid.lang")
FILENAME_TEST_CASE("pass/compile/bitwise_and_logical.lang")
FILENAME_TEST_CASE("pass/compile/casts_and_nullptr.lang")
FILENAME_TEST_CASE("pass/compile/check_cycles.lang")
FILENAME_TEST_CASE("pass/compile/function_calls.lang")
FILENAME_TEST_CASE("pass/compile/global_state.lang")
FILENAME_TEST_CASE("pass/compile/many_arguments.lang")
FILENAME_TEST_CASE("pass/compile/operator_precedence.lang")
FILENAME_TEST_CASE("pass/compile/struct_values.lang")