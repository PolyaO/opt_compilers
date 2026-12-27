#pragma once

#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "lir/operand.hpp"

namespace lir {

/** LIR opcodes: base target instructions and pseudoinstructions. */
enum class Opcode : uint8_t {
    // Base instructions.
    Lui,
    Auipc,
    Add,
    Sub,
    And,
    Or,
    Xor,
    Sll,
    Srl,
    Sra,
    Slt,
    Sltu,
    Addi,
    Andi,
    Ori,
    Xori,
    Slti,
    Sltiu,
    Slli,
    Srli,
    Srai,
    Mul,
    Div,
    Divu,
    Rem,
    Remu,
    Lb,
    Lbu,
    Lh,
    Lhu,
    Lw,
    Lwu,
    Ld,
    Sb,
    Sh,
    Sw,
    Sd,
    Beq,
    Bne,
    Blt,
    Bge,
    Bltu,
    Bgeu,
    Jal,
    Jalr,
    Ecall,
    Ebreak,

    // Pseudoinstructions.  They are intentionally kept in LIR until the
    // pseudoinstruction-expansion pass.
    Li,
    La,
    Lea,
    Lelem,
    Mv,
    Nop,
    Neg,
    Not,
    Seqz,
    Snez,
    Sltz,
    Sgtz,
    SextB,
    SextH,
    SextW,
    ZextB,
    ZextH,
    ZextW,
    Copy,
    Memzero,
    Beqz,
    Bnez,
    Bgt,
    Ble,
    Bgtu,
    Bleu,
    J,
    Jr,
    Call,
    Callr,
    Ret,
    Syscall,

    // Meta-instruction used for label definitions in the textual LIR.
    Label,
};

std::string_view opcode_mnemonic(Opcode opcode) noexcept;

/** A single LIR instruction in textual operand order. */
class Instruction {
  public:
    Instruction(Opcode opcode, std::vector<Operand> operands = {}) :
        opcode_(opcode), operands_(std::move(operands)) {}

    Instruction(Opcode opcode, std::initializer_list<Operand> operands) :
        opcode_(opcode), operands_(operands) {}

    Opcode opcode() const noexcept { return opcode_; }

    const std::vector<Operand> &operands() const noexcept { return operands_; }

    std::string format() const;

    friend bool operator==(const Instruction &, const Instruction &) = default;

  private:
    Opcode opcode_;
    std::vector<Operand> operands_;
};

} // namespace lir
