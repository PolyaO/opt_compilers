#include "compiler/compiler.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace compiler {

Compiler::Compiler() = default;
Compiler::~Compiler() = default;

bool Compiler::parse(std::string_view source, std::string filename) {
    errors_.clear();
    semantics_.reset();
    parser_ = std::make_unique<parser::Parser>(
        std::string(source), std::move(filename)
    );

    int result = parser_->yyparse();

    for (const auto &error : parser_->errors()) {
        errors_.push_back(CompilerError{error.message, error.location});
    }
    if (result != 0 && errors_.empty()) {
        errors_.push_back(
            CompilerError{"syntax error", ast::source_location{}}
        );
    }

    if (result == 0 && parser_->errors().empty()) {
        semantics_ =
            std::make_unique<semantics::SemanticAnalyzer>(parser_->ast());
        semantics_->analyze();
        for (const auto &error : semantics_->errors()) {
            errors_.push_back(CompilerError{error.message, error.location});
        }
    }

    return result == 0 && errors_.empty();
}

bool Compiler::parse_file(const std::string &path) {
    std::ifstream file(path);
    if (!file) {
        errors_.clear();
        parser_.reset();
        semantics_.reset();
        errors_.push_back(
            CompilerError{"can not open file: " + path, ast::source_location{}}
        );
        return false;
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return parse(buffer.str(), path);
}

std::string Compiler::emit_dot() const {
    if (!parser_) return {};
    std::ostringstream out;
    parser_->ast().write_dot(out);
    return out.str();
}

void Compiler::emit_dot(std::ostream &out) const {
    if (!parser_) return;
    parser_->ast().write_dot(out);
}

ast::Ast &Compiler::ast() {
    if (!parser_) throw std::logic_error("Compiler::ast: parse not called");
    return parser_->ast();
}

const ast::Ast &Compiler::ast() const {
    if (!parser_) throw std::logic_error("Compiler::ast: parse not called");
    return parser_->ast();
}

} // namespace compiler
