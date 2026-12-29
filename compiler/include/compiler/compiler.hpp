#pragma once

#include <iosfwd>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "ast/ast.hpp"
#include "hir/builder.hpp"
#include "hir/hir.hpp"
#include "lir/builder.hpp"
#include "lir/expander.hpp"
#include "lir/lir.hpp"
#include "parse_driver/parse_driver.hpp"
#include "semantics/semantic_analyzer.hpp"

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

    bool parse_file(const std::string &path);
    bool analyze_semantics();
    bool build_hir();
    bool build_lir();
    bool expand_pseudos();
    bool expand_pseudo_instructions() { return expand_pseudos(); }

    bool has_errors() const noexcept { return !errors_.empty(); }
    const std::vector<CompilerError> &errors() const noexcept {
        return errors_;
    }

    std::string emit_dot() const;
    void emit_dot(std::ostream &out) const;

    void emit_hir(std::ostream &out) const;
    void emit_lir(std::ostream &out) const;
    void emit_vm_c(std::ostream &out) const;
    std::string emit_vm_c() const;

    ast::Ast &ast();
    const ast::Ast &ast() const;

    hir::TranslationUnit &hir();
    const hir::TranslationUnit &hir() const;

    lir::TranslationUnit &lir();
    const lir::TranslationUnit &lir() const;

  private:
    bool parse(std::string_view source, std::string filename = {});
    std::unique_ptr<parser::Parser> parser_;
    std::unique_ptr<semantics::SemanticAnalyzer> semantics_;
    std::unique_ptr<hir::TranslationUnit> hir_;
    std::unique_ptr<lir::TranslationUnit> lir_;
    std::vector<CompilerError> errors_;
};
