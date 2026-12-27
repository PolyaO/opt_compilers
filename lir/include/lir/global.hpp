#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace lir {

/**
 * Global object placed in the static data area.
 *
 * As in HIR, global initializers are executed in the prologue of `main`, so
 * the static image of a global object is zero-initialized.  `initial_data` is
 * reserved for a later placement pass and is empty when the object is simply
 * zero-filled.
 */
struct GlobalObject {
    std::string name;
    size_t size = 0;
    size_t alignment = 1;
    std::vector<uint8_t> initial_data;
};

/** Immutable string literal in the static data area (NUL-terminated). */
struct StringConstant {
    std::string symbol;
    std::string value;
    size_t size = 0; // value.size() + 1 for the terminating NUL
    size_t alignment = 1;
};

/** Entry of the LIR symbol table. */
struct SymbolEntry {
    enum class Kind : uint8_t { Function, GlobalObject, StringConstant };

    std::string name;
    Kind kind = Kind::Function;
};

} // namespace lir
