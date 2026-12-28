#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "lir/symbol.hpp"

namespace lir {

/**
 * Global object placed in the static data area.  It is described by its
 * size, natural alignment and initial bytes; bytes beyond the initial data
 * are zero-initialized.
 */
class GlobalObject {
  public:
    const std::string &name() const noexcept { return name_; }
    const Symbol &symbol() const noexcept { return symbol_; }

    size_t size() const noexcept { return size_; }
    size_t alignment() const noexcept { return alignment_; }

    const std::vector<uint8_t> &initial_data() const noexcept {
        return initial_data_;
    }
    std::vector<uint8_t> &initial_data() noexcept { return initial_data_; }

  private:
    friend class TranslationUnit;

    GlobalObject(
        std::string name,
        size_t size,
        size_t alignment,
        std::vector<uint8_t> initial_data,
        Symbol symbol
    );

    std::string name_;
    size_t size_ = 0;
    size_t alignment_ = 1;
    std::vector<uint8_t> initial_data_;
    Symbol symbol_;
};

} // namespace lir
