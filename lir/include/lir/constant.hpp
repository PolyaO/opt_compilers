#pragma once

#include <cstddef>
#include <string>

#include "lir/symbol.hpp"

namespace lir {

/**
 * String constant placed in static memory.  The stored value is the literal
 * contents without the trailing null byte; the data placed into memory is
 * null-terminated.
 */
class StringConstant {
  public:
    const std::string &name() const noexcept { return name_; }
    const Symbol &symbol() const noexcept { return symbol_; }

    const std::string &value() const noexcept { return value_; }

    /** Null-terminated bytes to be placed in static memory. */
    std::string data() const;

    /** Size of the null-terminated representation in bytes. */
    size_t size() const noexcept { return value_.size() + 1; }
    size_t alignment() const noexcept { return 1; }

  private:
    friend class TranslationUnit;

    StringConstant(std::string name, std::string value, Symbol symbol);

    std::string name_;
    std::string value_;
    Symbol symbol_;
};

} // namespace lir
