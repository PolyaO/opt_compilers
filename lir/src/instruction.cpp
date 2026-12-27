#include "lir/instruction.hpp"

#include <string>
#include <utility>

namespace lir {

namespace {

std::string format_operand(const Operand &operand) {
    return std::visit(
        [](const auto &value) -> std::string { return value.repr(); }, operand
    );
}

} // namespace

std::string_view opcode_mnemonic(Opcode opcode) noexcept {
    switch (opcode) {
    case Opcode::Lui: return "lui";
    case Opcode::Auipc: return "auipc";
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
    case Opcode::Bge: return "bge";
    case Opcode::Bltu: return "bltu";
    case Opcode::Bgeu: return "bgeu";
    case Opcode::Jal: return "jal";
    case Opcode::Jalr: return "jalr";
    case Opcode::Ecall: return "ecall";
    case Opcode::Ebreak: return "ebreak";
    case Opcode::Li: return "li";
    case Opcode::La: return "la";
    case Opcode::Lea: return "lea";
    case Opcode::Lelem: return "lelem";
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
    case Opcode::Copy: return "copy";
    case Opcode::Memzero: return "memzero";
    case Opcode::Beqz: return "beqz";
    case Opcode::Bnez: return "bnez";
    case Opcode::Bgt: return "bgt";
    case Opcode::Ble: return "ble";
    case Opcode::Bgtu: return "bgtu";
    case Opcode::Bleu: return "bleu";
    case Opcode::J: return "j";
    case Opcode::Jr: return "jr";
    case Opcode::Call: return "call";
    case Opcode::Callr: return "callr";
    case Opcode::Ret: return "ret";
    case Opcode::Syscall: return "syscall";
    case Opcode::Label: return "label";
    }
    return "unknown";
}

std::string Instruction::format() const {
    if (opcode_ == Opcode::Label) {
        if (!operands_.empty()) {
            if (const auto *label = std::get_if<Label>(&operands_.front()))
                return label->repr() + ":";
        }
        return "label:";
    }

    std::string result(opcode_mnemonic(opcode_));
    for (size_t i = 0; i < operands_.size(); ++i) {
        result += (i == 0 ? " " : ", ");
        result += format_operand(operands_[i]);
    }
    return result;
}

} // namespace lir
