#pragma once

#include <iosfwd>
#include <vector>

#include "lir/function.hpp"
#include "lir/global.hpp"

namespace lir {

/** LIR translation unit. */
class TranslationUnit {
  public:
    TranslationUnit() = default;

    std::vector<Function> functions;
    std::vector<GlobalObject> globals;
    std::vector<StringConstant> strings;
    std::vector<SymbolEntry> symbols;

    /** Deterministic human-readable dump used by the compiler driver. */
    void dump(std::ostream &out) const;
};

} // namespace lir
