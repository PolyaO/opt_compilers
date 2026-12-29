#include "compiler/compiler.hpp"

#include <exception>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

#include "lir/vm_codegen.hpp"

Compiler::Compiler() = default;
Compiler::~Compiler() = default;

bool Compiler::parse(std::string_view source, std::string filename) {
    errors_.clear();
    semantics_.reset();
    hir_.reset();
    lir_.reset();
    parser_ = std::make_unique<parser::Parser>(
        std::string(source), std::move(filename)
    );

    auto result = parser_->yyparse();

    for (const auto &error : parser_->errors()) {
        errors_.push_back(CompilerError{error.message, error.location});
    }
    if (result && errors_.empty()) {
        errors_.push_back(
            CompilerError{"syntax error", ast::source_location{}}
        );
    }
    return !result && errors_.empty();
}

bool Compiler::analyze_semantics() {
    if (errors_.empty()) {
        semantics_ =
            std::make_unique<semantics::SemanticAnalyzer>(parser_->ast());
        semantics_->analyze();
        for (const auto &error : semantics_->errors()) {
            errors_.push_back(CompilerError{error.message, error.location});
        }
    }
    return errors_.empty();
}

bool Compiler::build_hir() {
    if (!errors_.empty()) return false;
    if (semantics_ == nullptr) return false;
    lir_.reset();
    hir_ = hir::build_hir(parser_->ast());
    if (hir_ == nullptr) {
        errors_.push_back(
            CompilerError{"HIR build failed", ast::source_location{}}
        );
        return false;
    }
    return true;
}

bool Compiler::build_lir() {
    if (!errors_.empty()) return false;
    if (hir_ == nullptr || parser_ == nullptr) {
        errors_.push_back(
            CompilerError{"LIR build failed", ast::source_location{}}
        );
        return false;
    }
    lir_.reset();
    try {
        lir_ = lir::build_lir(*hir_, parser_->ast().type_table());
    } catch (const std::exception &error) {
        errors_.push_back(
            CompilerError{
                std::string("LIR build failed: ") + error.what(),
                ast::source_location{}
            }
        );
        return false;
    }
    if (lir_ == nullptr) {
        errors_.push_back(
            CompilerError{"LIR build failed", ast::source_location{}}
        );
        return false;
    }
    return true;
}

bool Compiler::expand_pseudos() {
    if (!errors_.empty()) return false;
    if (lir_ == nullptr) {
        errors_.push_back(
            CompilerError{
                "LIR expansion failed: LIR not built", ast::source_location{}
            }
        );
        return false;
    }
    try {
        lir::expand_pseudo_instructions(*lir_);
    } catch (const std::exception &error) {
        errors_.push_back(
            CompilerError{
                std::string("LIR expansion failed: ") + error.what(),
                ast::source_location{}
            }
        );
        return false;
    }
    return true;
}

bool Compiler::parse_file(const std::string &path) {
    std::ifstream file(path);
    if (!file) {
        errors_.clear();
        parser_.reset();
        semantics_.reset();
        hir_.reset();
        lir_.reset();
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

void Compiler::emit_hir(std::ostream &out) const {
    if (hir_ == nullptr) return;
    hir_->dump(out);
}

void Compiler::emit_lir(std::ostream &out) const {
    if (lir_ == nullptr) return;
    lir_->dump(out);
}

std::string Compiler::emit_vm_c() const {
    if (lir_ == nullptr) return {};
    return lir::generate_vm_c(*lir_);
}

void Compiler::emit_vm_c(std::ostream &out) const {
    if (lir_ == nullptr) return;
    lir::emit_vm_c(*lir_, out);
}

ast::Ast &Compiler::ast() {
    if (!parser_) throw std::logic_error("Compiler::ast: parse not called");
    return parser_->ast();
}

const ast::Ast &Compiler::ast() const {
    if (!parser_) throw std::logic_error("Compiler::ast: parse not called");
    return parser_->ast();
}

hir::TranslationUnit &Compiler::hir() {
    if (hir_ == nullptr) throw std::logic_error("Compiler::hir: HIR not built");
    return *hir_;
}

const hir::TranslationUnit &Compiler::hir() const {
    if (hir_ == nullptr) throw std::logic_error("Compiler::hir: HIR not built");
    return *hir_;
}

lir::TranslationUnit &Compiler::lir() {
    if (lir_ == nullptr) throw std::logic_error("Compiler::lir: LIR not built");
    return *lir_;
}

const lir::TranslationUnit &Compiler::lir() const {
    if (lir_ == nullptr) throw std::logic_error("Compiler::lir: LIR not built");
    return *lir_;
}
