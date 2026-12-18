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

TEST_CASE("pass/compile/check_cycles.lang", "[language][pass][compile]") {
    require_compile_pass("pass/compile/check_cycles.lang");
}

TEST_CASE(
    "pass/compile/arithmetic_expressions.lang", "[language][pass][compile]"
) {
    require_compile_pass("pass/compile/arithmetic_expressions.lang");
}

TEST_CASE(
    "pass/compile/bitwise_and_logical.lang", "[language][pass][compile]"
) {
    require_compile_pass("pass/compile/bitwise_and_logical.lang");
}

TEST_CASE("pass/compile/function_calls.lang", "[language][pass][compile]") {
    require_compile_pass("pass/compile/function_calls.lang");
}

TEST_CASE("pass/compile/struct_values.lang", "[language][pass][compile]") {
    require_compile_pass("pass/compile/struct_values.lang");
}

TEST_CASE("pass/compile/arrays_and_grid.lang", "[language][pass][compile]") {
    require_compile_pass("pass/compile/arrays_and_grid.lang");
}

TEST_CASE("pass/compile/global_state.lang", "[language][pass][compile]") {
    require_compile_pass("pass/compile/global_state.lang");
}

TEST_CASE(
    "pass/compile/operator_precedence.lang", "[language][pass][compile]"
) {
    require_compile_pass("pass/compile/operator_precedence.lang");
}

TEST_CASE(
    "pass/compile/casts_and_nullptr.lang", "[language][pass][compile]"
) {
    require_compile_pass("pass/compile/casts_and_nullptr.lang");
}

TEST_CASE("pass/compile/many_arguments.lang", "[language][pass][compile]") {
    require_compile_pass("pass/compile/many_arguments.lang");
}
