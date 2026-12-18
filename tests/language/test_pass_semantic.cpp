#include <catch2/catch_test_macros.hpp>

#include <string>

#include "language_helpers.hpp"
#include "parse_driver/parse_driver.hpp"
#include "semantics/semantic_analyzer.hpp"

namespace {

void require_semantic_pass(const std::string &relative_path) {
    const std::string path = language_file_path(relative_path);
    parser::Parser parser(read_language_file(relative_path), path);
    REQUIRE(parser.yyparse() == 0);
    REQUIRE_FALSE(parser.has_errors());

    semantics::SemanticAnalyzer analyzer(parser.ast());
    REQUIRE(analyzer.analyze());
    REQUIRE(analyzer.errors().empty());
}

} // namespace

TEST_CASE("pass/semantic/check_parentness.lang", "[language][pass][semantic]") {
    require_semantic_pass("pass/semantic/check_parentness.lang");
}

TEST_CASE("pass/semantic/constant_folding.lang", "[language][pass][semantic]") {
    require_semantic_pass("pass/semantic/constant_folding.lang");
}

TEST_CASE("pass/semantic/compound_assign.lang", "[language][pass][semantic]") {
    require_semantic_pass("pass/semantic/compound_assign.lang");
}

TEST_CASE(
    "pass/semantic/forward_declaration.lang", "[language][pass][semantic]"
) {
    require_semantic_pass("pass/semantic/forward_declaration.lang");
}

TEST_CASE("pass/semantic/control_flow.lang", "[language][pass][semantic]") {
    require_semantic_pass("pass/semantic/control_flow.lang");
}

TEST_CASE(
    "pass/semantic/if_else_and_scopes.lang", "[language][pass][semantic]"
) {
    require_semantic_pass("pass/semantic/if_else_and_scopes.lang");
}

TEST_CASE(
    "pass/semantic/struct_and_members.lang", "[language][pass][semantic]"
) {
    require_semantic_pass("pass/semantic/struct_and_members.lang");
}

TEST_CASE(
    "pass/semantic/arrays_and_pointers.lang", "[language][pass][semantic]"
) {
    require_semantic_pass("pass/semantic/arrays_and_pointers.lang");
}

TEST_CASE(
    "pass/semantic/sizeof_and_calls.lang", "[language][pass][semantic]"
) {
    require_semantic_pass("pass/semantic/sizeof_and_calls.lang");
}

TEST_CASE(
    "pass/semantic/literals_and_comments.lang", "[language][pass][semantic]"
) {
    require_semantic_pass("pass/semantic/literals_and_comments.lang");
}

TEST_CASE(
    "pass/semantic/assignment_expressions.lang", "[language][pass][semantic]"
) {
    require_semantic_pass("pass/semantic/assignment_expressions.lang");
}

TEST_CASE(
    "pass/semantic/for_initializers.lang", "[language][pass][semantic]"
) {
    require_semantic_pass("pass/semantic/for_initializers.lang");
}

TEST_CASE(
    "pass/semantic/initializer_lists.lang", "[language][pass][semantic]"
) {
    require_semantic_pass("pass/semantic/initializer_lists.lang");
}

TEST_CASE(
    "pass/semantic/macros_and_include.lang", "[language][pass][semantic]"
) {
    require_semantic_pass("pass/semantic/macros_and_include.lang");
}

TEST_CASE(
    "pass/semantic/function_pointers.lang", "[language][pass][semantic]"
) {
    require_semantic_pass("pass/semantic/function_pointers.lang");
}

TEST_CASE(
    "pass/semantic/structs_and_void.lang", "[language][pass][semantic]"
) {
    require_semantic_pass("pass/semantic/structs_and_void.lang");
}
