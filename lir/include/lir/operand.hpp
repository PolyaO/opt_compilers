#pragma once

#include <cstdint>
#include <string>
#include <variant>

#include "lir/register.hpp"

namespace lir {

/** A 64-bit immediate/bit pattern. */
struct Immediate {
    uint64_t bits = 0;

    static Immediate from_signed(int64_t value) {
        return Immediate{static_cast<uint64_t>(value)};
    }

    static Immediate from_unsigned(uint64_t value) { return Immediate{value}; }

    int64_t signed_value() const noexcept {
        return static_cast<int64_t>(bits);
    }

    uint64_t unsigned_value() const noexcept { return bits; }

    std::string repr() const {
        // Immediates in LIR denote machine bit patterns.  Printing them as
        // signed values keeps negative offsets and values such as -1 readable.
        return std::to_string(signed_value());
    }

    friend bool operator==(const Immediate &, const Immediate &) = default;
};

/** Memory reference `[base + offset]`. */
struct MemoryOperand {
    Register base;
    int64_t offset = 0;

    std::string repr() const {
        std::string result = "[" + base.repr();
        if (offset > 0) {
            result += " + " + std::to_string(offset);
        } else if (offset < 0) {
            uint64_t magnitude =
                static_cast<uint64_t>(-(offset + 1)) + static_cast<uint64_t>(1);
            result += " - " + std::to_string(magnitude);
        }
        result += "]";
        return result;
    }

    friend bool operator==(const MemoryOperand &, const MemoryOperand &) =
        default;
};

/** Local label inside a function.  Printed as `L<id>`. */
struct Label {
    uint32_t id = 0;

    std::string repr() const { return "L" + std::to_string(id); }

    friend bool operator==(const Label &, const Label &) = default;
};

/** Global symbol reference (function, global object or string constant). */
struct Symbol {
    std::string name;

    std::string repr() const { return name; }

    friend bool operator==(const Symbol &, const Symbol &) = default;
};

using Operand =
    std::variant<Register, Immediate, MemoryOperand, Label, Symbol>;

} // namespace lir
