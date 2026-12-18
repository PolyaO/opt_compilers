#pragma once

#include <iosfwd>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "ast/ast.hpp"
#include "parse_driver/parse_driver.hpp"
#include "semantics/semantic_analyzer.hpp"

namespace compiler {

struct CompilerError {
    std::string message;
    ast::source_location location;
};

class Compiler {
  public:
    Compiler();
    ~Compiler();

    Compiler(const Compiler &) = delete;
    Compiler &operator=(const Compiler &) = delete;

    bool parse(std::string_view source, std::string filename = {});
    bool parse_file(const std::string &path);

    bool has_errors() const noexcept { return !errors_.empty(); }
    const std::vector<CompilerError> &errors() const noexcept {
        return errors_;
    }

    std::string emit_dot() const;
    void emit_dot(std::ostream &out) const;

    ast::Ast &ast();
    const ast::Ast &ast() const;

  private:
    std::unique_ptr<parser::Parser> parser_;
    std::unique_ptr<semantics::SemanticAnalyzer> semantics_;
    std::vector<CompilerError> errors_;
};

} // namespace compiler

using Compiler = compiler::Compiler;
