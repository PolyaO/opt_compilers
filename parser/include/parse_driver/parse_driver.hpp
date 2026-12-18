#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "ast/ast.hpp"
#include "location.hh"

namespace parser {

struct ParseError {
    std::string message;
    yy::location location;
};

class Parser {
  public:
    explicit Parser(std::string source, std::string filename = {});
    ~Parser();

    Parser(const Parser &) = delete;
    Parser &operator=(const Parser &) = delete;
    Parser(Parser &&) = delete;
    Parser &operator=(Parser &&) = delete;

    int yyparse();

    bool has_errors() const noexcept { return !errors_.empty(); }
    const std::vector<ParseError> &errors() const noexcept { return errors_; }
    void add_error(std::string message, const yy::location &location);

    ast::Ast &ast() noexcept { return ast_; }
    const ast::Ast &ast() const noexcept { return ast_; }

    const std::string &source() const noexcept { return source_; }
    const std::string &filename() const noexcept { return filename_; }
    const std::vector<std::string> &source_lines() const noexcept {
        return lines_;
    }

    yy::location location;

  private:
    static std::vector<std::string> split_lines(const std::string &source);

    std::string source_;
    std::string filename_;
    std::vector<std::string> lines_;
    std::vector<ParseError> errors_;
    ast::Ast ast_;
    bool parsing_ = false;
};

} // namespace parser
