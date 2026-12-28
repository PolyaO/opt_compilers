#pragma once

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string_view>
#include <variant>
#include <vector>

#include "lir/label.hpp"
#include "lir/register.hpp"
#include "lir/symbol.hpp"

namespace lir {

/**
 * All instructions of the target machine and all LIR pseudo-instructions.
 *
 * Pseudo-instructions are marked by is_pseudo_instruction() and must be
 * expanded into base instructions after LIR construction.
 */
enum class Opcode : uint8_t {
    // clang-format off
    // Loading constants and addresses.
    Lui,

    // Arithmetic and logic.
    Add, Sub, And, Or, Xor, Sll, Srl, Sra, Slt, Sltu,
    Addi, Andi, Ori, Xori, Slti, Sltiu, Slli, Srli, Srai,

    // Multiplication and division.
    Mul, Div, Divu, Rem, Remu,

    // Memory.
    Lb, Lbu, Lh, Lhu, Lw, Lwu, Ld,
    Sb, Sh, Sw, Sd,

    // Control flow.
    Beq, Bne, Blt, Bltu, Jal, Jalr, Ecall,

    // Pseudo-instructions: loading constants and addresses.
    Li, La, Lea,

    // Pseudo-instructions: moves and simple operations.
    Mv, Nop, Neg, Not, Seqz, Snez, Sltz, Sgtz,

    // Pseudo-instructions: width normalization.
    SextB, SextH, SextW, ZextB, ZextH, ZextW,

    // Pseudo-instructions: memory copying and initialization.
    Memcopy, Memzero,

    // Pseudo-instructions: branches.
    Beqz, Bnez, Bgt, Bge, Ble, Bgtu, Bgeu, Bleu,

    // Pseudo-instructions: jumps, calls and returns.
    J, Jr, Call, Callr, Ret,

    // Pseudo-instructions: system calls.
    Syscall,
    // clang-format on
};

std::string_view to_string(Opcode opcode) noexcept;

/** Whether the opcode is a base instruction of the target machine. */
bool is_base_instruction(Opcode opcode) noexcept;

/** Whether the opcode is a LIR pseudo-instruction. */
bool is_pseudo_instruction(Opcode opcode) noexcept;

/**
 * Single instruction operand.  Depending on the instruction it is a register,
 * an immediate, a local label, a symbol or a base+offset memory reference.
 */
class Operand {
  public:
    enum class Kind : uint8_t {
        Register,
        Immediate,
        Label,
        Symbol,
        Memory,
    };

    struct Memory {
        Register base;
        int64_t offset = 0;

        friend bool operator==(const Memory &, const Memory &) = default;
    };

    Operand(Register reg);
    Operand(int64_t immediate);
    Operand(Label label);
    Operand(Symbol symbol);
    Operand(Memory memory);

    static Operand immediate_from_bits(uint64_t bits);
    static Operand memory(Register base, int64_t offset = 0);

    Kind kind() const noexcept;

    bool is_register() const noexcept { return kind() == Kind::Register; }
    bool is_immediate() const noexcept { return kind() == Kind::Immediate; }
    bool is_label() const noexcept { return kind() == Kind::Label; }
    bool is_symbol() const noexcept { return kind() == Kind::Symbol; }
    bool is_memory() const noexcept { return kind() == Kind::Memory; }

    const Register &as_register() const;
    int64_t as_immediate() const;
    uint64_t immediate_bits() const;
    const Label &as_label() const;
    const Symbol &as_symbol() const;
    const Memory &as_memory() const;

    friend bool operator==(const Operand &, const Operand &) = default;

  private:
    using Value = std::variant<Register, uint64_t, Label, Symbol, Memory>;
    Value value_;
};

/**
 * Single LIR instruction: an opcode together with operands in assembly order.
 */
class Instruction {
  public:
    explicit Instruction(Opcode opcode);
    Instruction(Opcode opcode, std::initializer_list<Operand> operands);
    Instruction(Opcode opcode, std::vector<Operand> operands);

    Opcode opcode() const noexcept { return opcode_; }
    std::string_view mnemonic() const noexcept { return to_string(opcode_); }
    bool is_pseudo() const noexcept { return is_pseudo_instruction(opcode_); }

    std::span<const Operand> operands() const noexcept { return operands_; }
    size_t operand_count() const noexcept { return operands_.size(); }
    const Operand &operand(size_t index) const;

    friend bool operator==(const Instruction &, const Instruction &) = default;

  private:
    Opcode opcode_;
    std::vector<Operand> operands_;
};

} // namespace lir
