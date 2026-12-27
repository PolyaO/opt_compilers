#pragma once

#include <memory>

namespace hir {
class TranslationUnit;
}

namespace semantics {
class TypeTable;
}

namespace lir {

class TranslationUnit;

/**
 * Build LIR from HIR.
 *
 * The semantic type table is supplied separately by the compiler driver: HIR
 * and LIR are independent consecutive stages, so the LIR builder does not
 * modify or extend the HIR interface.
 */
std::unique_ptr<TranslationUnit>
build_lir(const hir::TranslationUnit &hir, const semantics::TypeTable &types);

} // namespace lir
