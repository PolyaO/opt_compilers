#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <string_view>

#include "lir/symbol.hpp"

namespace lir {

/**
 * Table of symbols of a LIR translation unit.  Symbols are unique by name
 * and are kept in deterministic (lexicographic) order.
 */
class SymbolTable {
  public:
    using Container = std::map<std::string, Symbol, std::less<>>;

    /**
     * Insert a new symbol.  Throws std::invalid_argument if the symbol is
     * invalid or a symbol with the same name already exists.
     */
    Symbol *add(Symbol symbol);

    Symbol *find(std::string_view name);
    const Symbol *find(std::string_view name) const;
    bool contains(std::string_view name) const noexcept;

    size_t size() const noexcept { return symbols_.size(); }
    bool empty() const noexcept { return symbols_.empty(); }

    Container::iterator begin() noexcept { return symbols_.begin(); }
    Container::iterator end() noexcept { return symbols_.end(); }
    Container::const_iterator begin() const noexcept {
        return symbols_.begin();
    }
    Container::const_iterator end() const noexcept { return symbols_.end(); }

  private:
    Container symbols_;
};

} // namespace lir
