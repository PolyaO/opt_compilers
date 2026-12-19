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

#define FILENAME_TEST_CASE(filename)                    \
    TEST_CASE(filename, "[language][pass][semantic]") { \
        require_semantic_pass(filename);                \
    }

FILENAME_TEST_CASE("pass/semantic/arrays_and_pointers.lang")
FILENAME_TEST_CASE("pass/semantic/assignment_expressions.lang")
FILENAME_TEST_CASE("pass/semantic/check_parentness.lang")
FILENAME_TEST_CASE("pass/semantic/compound_assign.lang")
FILENAME_TEST_CASE("pass/semantic/constant_folding.lang")
FILENAME_TEST_CASE("pass/semantic/control_flow.lang")
FILENAME_TEST_CASE("pass/semantic/for_initializers.lang")
FILENAME_TEST_CASE("pass/semantic/forward_declaration.lang")
FILENAME_TEST_CASE("pass/semantic/function_pointers.lang")
FILENAME_TEST_CASE("pass/semantic/if_else_and_scopes.lang")
FILENAME_TEST_CASE("pass/semantic/initializer_lists.lang")
FILENAME_TEST_CASE("pass/semantic/literals_and_comments.lang")
FILENAME_TEST_CASE("pass/semantic/sizeof_and_calls.lang")
FILENAME_TEST_CASE("pass/semantic/struct_and_members.lang")
FILENAME_TEST_CASE("pass/semantic/structs_and_void.lang")
FILENAME_TEST_CASE("pass/semantic/syscall_use.lang")