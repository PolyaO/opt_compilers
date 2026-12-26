#pragma once

#include <memory>

#include "ast/ast.hpp"
#include "hir/translation_unit.hpp"

namespace hir {

/**
 * Lower an AST to HIR.
 *
 * The AST must already have passed semantic analysis: every expression and
 * declaration node used by the builder must carry its resolved object_type,
 * and all language-level checks are expected to have been performed by the
 * semantic analyzer.
 */
std::unique_ptr<TranslationUnit> build_hir(ast::Ast &ast);

inline std::unique_ptr<TranslationUnit> build(ast::Ast &ast) {
    return build_hir(ast);
}

} // namespace hir
