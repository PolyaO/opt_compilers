#include "lir/instruction.hpp"

#include <bit>
#include <stdexcept>
#include <utility>

namespace lir {

std::string_view to_string(Opcode opcode) noexcept {
    switch (opcode) {
    case Opcode::Lui: return "lui";

    case Opcode::Add: return "add";
    case Opcode::Sub: return "sub";
    case Opcode::And: return "and";
    case Opcode::Or: return "or";
    case Opcode::Xor: return "xor";
    case Opcode::Sll: return "sll";
    case Opcode::Srl: return "srl";
    case Opcode::Sra: return "sra";
    case Opcode::Slt: return "slt";
    case Opcode::Sltu: return "sltu";

    case Opcode::Addi: return "addi";
    case Opcode::Andi: return "andi";
    case Opcode::Ori: return "ori";
    case Opcode::Xori: return "xori";
    case Opcode::Slti: return "slti";
    case Opcode::Sltiu: return "sltiu";
    case Opcode::Slli: return "slli";
    case Opcode::Srli: return "srli";
    case Opcode::Srai: return "srai";

    case Opcode::Mul: return "mul";
    case Opcode::Div: return "div";
    case Opcode::Divu: return "divu";
    case Opcode::Rem: return "rem";
    case Opcode::Remu: return "remu";

    case Opcode::Lb: return "lb";
    case Opcode::Lbu: return "lbu";
    case Opcode::Lh: return "lh";
    case Opcode::Lhu: return "lhu";
    case Opcode::Lw: return "lw";
    case Opcode::Lwu: return "lwu";
    case Opcode::Ld: return "ld";
    case Opcode::Sb: return "sb";
    case Opcode::Sh: return "sh";
    case Opcode::Sw: return "sw";
    case Opcode::Sd: return "sd";

    case Opcode::Beq: return "beq";
    case Opcode::Bne: return "bne";
    case Opcode::Blt: return "blt";
    case Opcode::Bltu: return "bltu";
    case Opcode::Jal: return "jal";
    case Opcode::Jalr: return "jalr";
    case Opcode::Ecall: return "ecall";

    case Opcode::Li: return "li";
    case Opcode::La: return "la";
    case Opcode::Lea: return "lea";

    case Opcode::Mv: return "mv";
    case Opcode::Nop: return "nop";
    case Opcode::Neg: return "neg";
    case Opcode::Not: return "not";
    case Opcode::Seqz: return "seqz";
    case Opcode::Snez: return "snez";
    case Opcode::Sltz: return "sltz";
    case Opcode::Sgtz: return "sgtz";

    case Opcode::SextB: return "sext.b";
    case Opcode::SextH: return "sext.h";
    case Opcode::SextW: return "sext.w";
    case Opcode::ZextB: return "zext.b";
    case Opcode::ZextH: return "zext.h";
    case Opcode::ZextW: return "zext.w";

    case Opcode::Memcopy: return "memcopy";
    case Opcode::Memzero: return "memzero";

    case Opcode::Beqz: return "beqz";
    case Opcode::Bnez: return "bnez";
    case Opcode::Bgt: return "bgt";
    case Opcode::Bge: return "bge";
    case Opcode::Ble: return "ble";
    case Opcode::Bgtu: return "bgtu";
    case Opcode::Bgeu: return "bgeu";
    case Opcode::Bleu: return "bleu";

    case Opcode::J: return "j";
    case Opcode::Jr: return "jr";
    case Opcode::Call: return "call";
    case Opcode::Callr: return "callr";
    case Opcode::Ret: return "ret";

    case Opcode::Syscall: return "syscall";
    }
    return "unknown";
}

bool is_base_instruction(Opcode opcode) noexcept {
    switch (opcode) {
    case Opcode::Lui:

    case Opcode::Add:
    case Opcode::Sub:
    case Opcode::And:
    case Opcode::Or:
    case Opcode::Xor:
    case Opcode::Sll:
    case Opcode::Srl:
    case Opcode::Sra:
    case Opcode::Slt:
    case Opcode::Sltu:

    case Opcode::Addi:
    case Opcode::Andi:
    case Opcode::Ori:
    case Opcode::Xori:
    case Opcode::Slti:
    case Opcode::Sltiu:
    case Opcode::Slli:
    case Opcode::Srli:
    case Opcode::Srai:

    case Opcode::Mul:
    case Opcode::Div:
    case Opcode::Divu:
    case Opcode::Rem:
    case Opcode::Remu:

    case Opcode::Lb:
    case Opcode::Lbu:
    case Opcode::Lh:
    case Opcode::Lhu:
    case Opcode::Lw:
    case Opcode::Lwu:
    case Opcode::Ld:
    case Opcode::Sb:
    case Opcode::Sh:
    case Opcode::Sw:
    case Opcode::Sd:

    case Opcode::Beq:
    case Opcode::Bne:
    case Opcode::Blt:
    case Opcode::Bltu:
    case Opcode::Jal:
    case Opcode::Jalr:
    case Opcode::Ecall: return true;
    default: return false;
    }
}

bool is_pseudo_instruction(Opcode opcode) noexcept {
    return !is_base_instruction(opcode);
}

Operand::Operand(Register reg) : value_(reg) {}

Operand::Operand(int64_t immediate) :
    value_(std::bit_cast<uint64_t>(immediate)) {}

Operand::Operand(Label label) : value_(std::move(label)) {}

Operand::Operand(Symbol symbol) : value_(std::move(symbol)) {}

Operand::Operand(Memory memory) : value_(std::move(memory)) {}

Operand Operand::immediate_from_bits(uint64_t bits) {
    return Operand(std::bit_cast<int64_t>(bits));
}

Operand Operand::memory(Register base, int64_t offset) {
    return Operand(Memory{base, offset});
}

Operand::Kind Operand::kind() const noexcept { return (Kind)value_.index(); }

const Register &Operand::as_register() const {
    const auto *value = std::get_if<Register>(&value_);
    if (value == nullptr)
        throw std::logic_error("lir::Operand: operand is not a register");
    return *value;
}

int64_t Operand::as_immediate() const {
    return std::bit_cast<int64_t>(immediate_bits());
}

uint64_t Operand::immediate_bits() const {
    const auto *value = std::get_if<uint64_t>(&value_);
    if (value == nullptr)
        throw std::logic_error("lir::Operand: operand is not an immediate");
    return *value;
}

const Label &Operand::as_label() const {
    const auto *value = std::get_if<Label>(&value_);
    if (value == nullptr)
        throw std::logic_error("lir::Operand: operand is not a label");
    return *value;
}

const Symbol &Operand::as_symbol() const {
    const auto *value = std::get_if<Symbol>(&value_);
    if (value == nullptr)
        throw std::logic_error("lir::Operand: operand is not a symbol");
    return *value;
}

const Operand::Memory &Operand::as_memory() const {
    const auto *value = std::get_if<Memory>(&value_);
    if (value == nullptr)
        throw std::logic_error(
            "lir::Operand: operand is not a memory reference"
        );
    return *value;
}

Instruction::Instruction(Opcode opcode) : opcode_(opcode) {}

Instruction::Instruction(
    Opcode opcode, std::initializer_list<Operand> operands
) : opcode_(opcode), operands_(operands) {}

Instruction::Instruction(Opcode opcode, std::vector<Operand> operands) :
    opcode_(opcode), operands_(std::move(operands)) {}

const Operand &Instruction::operand(size_t index) const {
    if (index >= operands_.size())
        throw std::out_of_range("lir::Instruction: operand index out of range");
    return operands_[index];
}

} // namespace lir
