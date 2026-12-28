#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <vector>

#include "lir/instruction.hpp"
#include "lir/label.hpp"
#include "lir/register.hpp"
#include "lir/symbol.hpp"

namespace lir {

class TranslationUnit;

/**
 * LIR function: a sequence of instructions with local labels.
 */
class Function {
  public:
    struct LabelPlacement {
        Label label;
        size_t instruction_index = 0;

        friend bool
        operator==(const LabelPlacement &, const LabelPlacement &) = default;
    };

    std::string name;
    Symbol symbol;
    std::vector<Instruction> instructions;
    std::vector<LabelPlacement> labels;

    /** Append an instruction to the function body. */
    void emit(Instruction instruction);
    void emit(Opcode opcode);
    void emit(Opcode opcode, std::initializer_list<Operand> operands);
    void emit(Opcode opcode, std::vector<Operand> operands);

    Instruction &instruction(size_t index);
    const Instruction &instruction(size_t index) const;

    /** Allocate a fresh virtual register in the owning translation unit. */
    Register new_virtual_register();

    /** Create a fresh local label with a unique name in this function. */
    Label new_label();

    /**
     * Bind a label to the current end of the instruction sequence.  Throws
     * std::logic_error if the label is already bound.
     */
    void bind_label(Label label);

    bool has_label(const Label &label) const noexcept;
    std::optional<size_t> label_position(const Label &label) const noexcept;

  private:
    friend class TranslationUnit;

    Function(std::string name, Symbol symbol, TranslationUnit *owner);

    TranslationUnit *owner_ = nullptr;
    uint32_t next_label_index_ = 0;
};

} // namespace lir
