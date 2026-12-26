#include <catch2/catch_test_macros.hpp>

#include <string>

#include "language_helpers.hpp"
#include "parse_driver/parse_driver.hpp"
#include "semantics/semantic_analyzer.hpp"

namespace {

void require_semantic_error(
    const std::string &relative_path, const std::string &expected_message
) {
    const std::string path = language_file_path(relative_path);
    parser::Parser parser(read_language_file(relative_path), path);
    REQUIRE(parser.yyparse() == 0);
    REQUIRE_FALSE(parser.has_errors());

    semantics::SemanticAnalyzer analyzer(parser.ast());
    REQUIRE_FALSE(analyzer.analyze());
    REQUIRE_FALSE(analyzer.errors().empty());

    bool found = false;
    for (const auto &error : analyzer.errors()) {
        if (error.message == expected_message) found = true;
    }
    INFO("expected semantic error: " << expected_message);
    for (const auto &error : analyzer.errors()) {
        INFO("actual semantic error: " << error.message);
    }
    REQUIRE(found);
}

} // namespace

TEST_CASE("fail/semantic/use_outside_the_scope.lang", "[language][fail][semantic]") {
    require_semantic_error(
        "fail/semantic/use_outside_the_scope.lang",
        "use of undeclared identifier 'i'"
    );
}

TEST_CASE("fail/semantic/undeclared_identifier.lang", "[language][fail][semantic]") {
    require_semantic_error(
        "fail/semantic/undeclared_identifier.lang",
        "use of undeclared identifier 'missing'"
    );
}

TEST_CASE(
    "fail/semantic/undeclared_global_initializer.lang",
    "[language][fail][semantic]"
) {
    require_semantic_error(
        "fail/semantic/undeclared_global_initializer.lang",
        "use of undeclared identifier 'missing'"
    );
}

TEST_CASE("fail/semantic/redefinition.lang", "[language][fail][semantic]") {
    require_semantic_error(
        "fail/semantic/redefinition.lang", "redefinition of 'value'"
    );
}

TEST_CASE(
    "fail/semantic/duplicate_parameter.lang", "[language][fail][semantic]"
) {
    require_semantic_error(
        "fail/semantic/duplicate_parameter.lang", "redefinition of 'x'"
    );
}

TEST_CASE("fail/semantic/division_by_zero.lang", "[language][fail][semantic]") {
    require_semantic_error(
        "fail/semantic/division_by_zero.lang", "division by zero"
    );
}

TEST_CASE(
    "fail/semantic/break_outside_loop.lang", "[language][fail][semantic]"
) {
    require_semantic_error(
        "fail/semantic/break_outside_loop.lang",
        "break statement outside of a loop"
    );
}

TEST_CASE(
    "fail/semantic/continue_outside_loop.lang", "[language][fail][semantic]"
) {
    require_semantic_error(
        "fail/semantic/continue_outside_loop.lang",
        "continue statement outside of a loop"
    );
}

TEST_CASE(
    "fail/semantic/assignment_to_non_lvalue.lang", "[language][fail][semantic]"
) {
    require_semantic_error(
        "fail/semantic/assignment_to_non_lvalue.lang",
        "assignment to non-lvalue"
    );
}

TEST_CASE(
    "fail/semantic/wrong_argument_count.lang", "[language][fail][semantic]"
) {
    require_semantic_error(
        "fail/semantic/wrong_argument_count.lang",
        "wrong number of arguments to 'add': expected 2, got 1"
    );
}

TEST_CASE(
    "fail/semantic/nested_array_row_too_long.lang", "[language][fail][semantic]"
) {
    require_semantic_error(
        "fail/semantic/nested_array_row_too_long.lang",
        "too many initializers for array"
    );
}
