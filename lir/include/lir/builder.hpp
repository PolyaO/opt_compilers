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
 * Build the first-stage LIR from HIR.
 *
 * The semantic type table is supplied by the compiler driver because some
 * HIR temporaries do not carry a type label.  The resulting LIR uses an
 * unlimited number of virtual registers and may still contain
 * pseudo-instructions.
 */
std::unique_ptr<TranslationUnit>
build_lir(const hir::TranslationUnit &hir, const semantics::TypeTable &types);

} // namespace lir
