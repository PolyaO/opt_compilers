#include "lir/symbol_table.hpp"

#include <stdexcept>
#include <utility>

namespace lir {

Symbol *SymbolTable::add(Symbol symbol) {
    if (!symbol.valid())
        throw std::invalid_argument("lir::SymbolTable: invalid symbol");
    if (symbols_.contains(symbol.name()))
        throw std::invalid_argument(
            "lir::SymbolTable: duplicate symbol '" + symbol.name() + "'"
        );

    std::string name = symbol.name();
    auto [it, inserted] =
        symbols_.emplace(std::move(name), std::move(symbol));
    (void)inserted;
    return &it->second;
}

Symbol *SymbolTable::find(std::string_view name) {
    auto it = symbols_.find(name);
    if (it == symbols_.end()) return nullptr;
    return &it->second;
}

const Symbol *SymbolTable::find(std::string_view name) const {
    auto it = symbols_.find(name);
    if (it == symbols_.end()) return nullptr;
    return &it->second;
}

bool SymbolTable::contains(std::string_view name) const noexcept {
    return symbols_.find(name) != symbols_.end();
}

} // namespace lir
