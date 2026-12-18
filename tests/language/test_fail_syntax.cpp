#include <catch2/catch_test_macros.hpp>

#include <string>

#include "language_helpers.hpp"
#include "parse_driver/parse_driver.hpp"

namespace {

void require_syntax_error(
    const std::string &relative_path, const std::string &expected_message
) {
    const std::string path = language_file_path(relative_path);
    parser::Parser parser(read_language_file(relative_path), path);
    REQUIRE(parser.yyparse() != 0);
    REQUIRE(parser.has_errors());

    bool found = false;
    for (const auto &error : parser.errors()) {
        if (error.message == expected_message) found = true;
    }
    INFO("expected parser error: " << expected_message);
    for (const auto &error : parser.errors()) {
        INFO("actual parser error: " << error.message);
    }
    REQUIRE(found);
}

} // namespace

TEST_CASE("fail/syntax/unclosed_brace.lang", "[language][fail][syntax]") {
    require_syntax_error(
        "fail/syntax/unclosed_brace.lang",
        "syntax error: unexpected end of file"
    );
}

TEST_CASE("fail/syntax/unclosed_parenthesis.lang", "[language][fail][syntax]") {
    require_syntax_error(
        "fail/syntax/unclosed_parenthesis.lang",
        "syntax error: unexpected token `;`"
    );
}

TEST_CASE("fail/syntax/missing_semicolon.lang", "[language][fail][syntax]") {
    require_syntax_error(
        "fail/syntax/missing_semicolon.lang",
        "syntax error: unexpected token `return`"
    );
}

TEST_CASE("fail/syntax/invalid_expression.lang", "[language][fail][syntax]") {
    require_syntax_error(
        "fail/syntax/invalid_expression.lang",
        "syntax error: unexpected token `;`"
    );
}

TEST_CASE("fail/syntax/unexpected_token.lang", "[language][fail][syntax]") {
    require_syntax_error(
        "fail/syntax/unexpected_token.lang",
        "syntax error: unexpected token `)`"
    );
}

TEST_CASE("fail/syntax/invalid_number.lang", "[language][fail][syntax]") {
    require_syntax_error(
        "fail/syntax/invalid_number.lang", "invalid numeric literal"
    );
}

TEST_CASE("fail/syntax/invalid_octal.lang", "[language][fail][syntax]") {
    require_syntax_error(
        "fail/syntax/invalid_octal.lang", "invalid numeric literal"
    );
}

TEST_CASE("fail/syntax/invalid_binary.lang", "[language][fail][syntax]") {
    require_syntax_error(
        "fail/syntax/invalid_binary.lang", "invalid numeric literal"
    );
}

TEST_CASE("fail/syntax/unterminated_string.lang", "[language][fail][syntax]") {
    require_syntax_error(
        "fail/syntax/unterminated_string.lang", "unterminated string literal"
    );
}

TEST_CASE("fail/syntax/block_comment.lang", "[language][fail][syntax]") {
    require_syntax_error(
        "fail/syntax/block_comment.lang",
        "syntax error: unexpected token `/`"
    );
}

TEST_CASE(
    "fail/syntax/initializer_in_return.lang", "[language][fail][syntax]"
) {
    require_syntax_error(
        "fail/syntax/initializer_in_return.lang",
        "syntax error: unexpected token `[`"
    );
}

TEST_CASE(
    "fail/syntax/initializer_in_assignment.lang", "[language][fail][syntax]"
) {
    require_syntax_error(
        "fail/syntax/initializer_in_assignment.lang",
        "syntax error: unexpected token `[`"
    );
}

TEST_CASE(
    "fail/syntax/initializer_multiple_trailing_commas.lang",
    "[language][fail][syntax]"
) {
    require_syntax_error(
        "fail/syntax/initializer_multiple_trailing_commas.lang",
        "syntax error: unexpected token `,`"
    );
}

TEST_CASE("fail/syntax/for_init_assignment.lang", "[language][fail][syntax]") {
    require_syntax_error(
        "fail/syntax/for_init_assignment.lang",
        "syntax error: unexpected token `identifier`"
    );
}

TEST_CASE("fail/syntax/for_init_expression.lang", "[language][fail][syntax]") {
    require_syntax_error(
        "fail/syntax/for_init_expression.lang",
        "syntax error: unexpected token `identifier`"
    );
}

TEST_CASE("fail/syntax/for_init_mixed.lang", "[language][fail][syntax]") {
    require_syntax_error(
        "fail/syntax/for_init_mixed.lang",
        "syntax error: unexpected token `identifier`"
    );
}

TEST_CASE("fail/syntax/empty_char.lang", "[language][fail][syntax]") {
    require_syntax_error(
        "fail/syntax/empty_char.lang", "empty character literal"
    );
}

TEST_CASE("fail/syntax/unexpected_ternary.lang", "[language][fail][syntax]") {
    require_syntax_error(
        "fail/syntax/unexpected_ternary.lang", "unexpected character '?'"
    );
}

TEST_CASE("fail/syntax/unexpected_character.lang", "[language][fail][syntax]") {
    require_syntax_error(
        "fail/syntax/unexpected_character.lang", "unexpected character '@'"
    );
}
