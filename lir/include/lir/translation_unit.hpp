#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>

#include "lir/constant.hpp"
#include "lir/function.hpp"
#include "lir/object.hpp"
#include "lir/register.hpp"
#include "lir/symbol.hpp"
#include "lir/symbol_table.hpp"

namespace lir {

/**
 * LIR translation unit.
 *
 * The translation unit owns all functions, global objects, string constants
 * and the symbol table of a single translation unit.  Functions, objects and
 * constants are stored in deques so that pointers to their elements remain
 * stable while the unit grows.
 */
class TranslationUnit {
  public:
    TranslationUnit() = default;
    TranslationUnit(const TranslationUnit &) = delete;
    TranslationUnit &operator=(const TranslationUnit &) = delete;
    TranslationUnit(TranslationUnit &&) = delete;
    TranslationUnit &operator=(TranslationUnit &&) = delete;

    std::deque<Function> functions;
    std::deque<GlobalObject> global_objects;
    std::deque<StringConstant> string_constants;
    SymbolTable symbols;

    /** Allocate a fresh virtual register in the translation unit. */
    Register new_virtual_register();

    /**
     * Add a function and register its symbol.  Throws std::invalid_argument
     * if the name is empty or already occupies a symbol.
     */
    Function *add_function(std::string name);

    /**
     * Add a global object and register its symbol.  Throws
     * std::invalid_argument on an empty/duplicate name, zero or non-power-of-
     * two alignment, or initial data longer than the object size.
     */
    GlobalObject *add_global_object(
        std::string name,
        size_t size,
        size_t alignment = 1,
        std::vector<uint8_t> initial_data = {}
    );

    /**
     * Add a string constant and register its symbol.  If `name` is empty, a
     * unique private name is generated.  Throws std::invalid_argument if an
     * explicit name already occupies a symbol.
     */
    StringConstant *
    add_string_constant(std::string value, std::string name = {});

    Function *find_function(std::string_view name);
    const Function *find_function(std::string_view name) const;

    GlobalObject *find_global_object(std::string_view name);
    const GlobalObject *find_global_object(std::string_view name) const;

    StringConstant *find_string_constant(std::string_view name);
    const StringConstant *find_string_constant(std::string_view name) const;

    Symbol *find_symbol(std::string_view name);
    const Symbol *find_symbol(std::string_view name) const;

    /**
     * Print a deterministic human-readable representation of the translation
     * unit to `out`.
     */
    void dump(std::ostream &out) const;

  private:
    uint32_t next_virtual_index_ = 0;
    uint32_t next_string_index_ = 0;
};

} // namespace lir
