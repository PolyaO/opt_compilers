#include "lir/vm_codegen.hpp"

#include <algorithm>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "lir/instruction.hpp"
#include "lir/translation_unit.hpp"

namespace lir {

namespace {

std::string map_name(std::string_view name) {
    std::string result;
    result.reserve(name.size() + 5);
    result += "__vm_";
    for (char c : name) result.push_back(c == '.' ? '_' : c);
    return result;
}

std::string hex_bits(uint64_t bits) {
    std::ostringstream out;
    out << "0x" << std::hex << std::setfill('0') << std::setw(16) << bits
        << "ULL";
    return out.str();
}

std::string hex_lui_imm(uint64_t bits) {
    std::ostringstream out;
    out << "0x" << std::hex << std::setfill('0') << std::setw(8)
        << (uint32_t)bits << "ULL";
    return out.str();
}

std::string format_immediate(int64_t value) {
    if (value == std::numeric_limits<int64_t>::min())
        return "(-9223372036854775807LL - 1)";
    return std::to_string(value);
}

[[noreturn]] void
fail(const Instruction &instruction, const std::string &message) {
    throw std::runtime_error(
        "lir codegen: instruction '" + std::string(instruction.mnemonic())
        + "': " + message
    );
}

void require_count(const Instruction &instruction, size_t count) {
    if (instruction.operand_count() != count)
        fail(
            instruction,
            "expected " + std::to_string(count) + " operands, got "
                + std::to_string(instruction.operand_count())
        );
}

const Register &require_register(const Instruction &instruction, size_t index) {
    const Operand &operand = instruction.operand(index);
    if (!operand.is_register())
        fail(
            instruction,
            "operand " + std::to_string(index) + " must be a register"
        );
    return operand.as_register();
}

int64_t require_immediate(const Instruction &instruction, size_t index) {
    const Operand &operand = instruction.operand(index);
    if (!operand.is_immediate())
        fail(
            instruction,
            "operand " + std::to_string(index) + " must be an immediate"
        );
    return operand.as_immediate();
}

const Label &require_label(const Instruction &instruction, size_t index) {
    const Operand &operand = instruction.operand(index);
    if (!operand.is_label())
        fail(
            instruction,
            "operand " + std::to_string(index) + " must be a label"
        );
    return operand.as_label();
}

const Symbol &require_symbol(const Instruction &instruction, size_t index) {
    const Operand &operand = instruction.operand(index);
    if (!operand.is_symbol())
        fail(
            instruction,
            "operand " + std::to_string(index) + " must be a symbol"
        );
    return operand.as_symbol();
}

const Operand::Memory &
require_memory(const Instruction &instruction, size_t index) {
    const Operand &operand = instruction.operand(index);
    if (!operand.is_memory())
        fail(
            instruction,
            "operand " + std::to_string(index) + " must be a memory reference"
        );
    const Operand::Memory &memory = operand.as_memory();
    if (!memory.base.valid())
        fail(instruction, "memory reference has an invalid base register");
    return memory;
}

void emit_instruction(std::ostream &out, const Instruction &instruction) {
    const Opcode opcode = instruction.opcode();

    auto emit_rrr = [&](std::string_view macro) {
        require_count(instruction, 3);
        const Register &rd = require_register(instruction, 0);
        const Register &rs1 = require_register(instruction, 1);
        const Register &rs2 = require_register(instruction, 2);
        out << "    " << macro << "(" << rd.id() << ", " << rs1.id() << ", "
            << rs2.id() << ");\n";
    };

    auto emit_rri = [&](std::string_view macro) {
        require_count(instruction, 3);
        const Register &rd = require_register(instruction, 0);
        const Register &rs1 = require_register(instruction, 1);
        int64_t imm = require_immediate(instruction, 2);
        out << "    " << macro << "(" << rd.id() << ", " << rs1.id() << ", "
            << format_immediate(imm) << ");\n";
    };

    auto emit_load = [&](std::string_view macro) {
        require_count(instruction, 2);
        const Register &rd = require_register(instruction, 0);
        const Operand::Memory &memory = require_memory(instruction, 1);
        out << "    " << macro << "(" << rd.id() << ", " << memory.base.id()
            << ", " << format_immediate(memory.offset) << ");\n";
    };

    auto emit_store = [&](std::string_view macro) {
        require_count(instruction, 2);
        const Register &value = require_register(instruction, 0);
        const Operand::Memory &memory = require_memory(instruction, 1);
        out << "    " << macro << "(" << value.id() << ", "
            << memory.base.id() << ", " << format_immediate(memory.offset)
            << ");\n";
    };

    auto emit_branch = [&](std::string_view macro) {
        require_count(instruction, 3);
        const Register &rs1 = require_register(instruction, 0);
        const Register &rs2 = require_register(instruction, 1);
        const Label &label = require_label(instruction, 2);
        out << "    " << macro << "(" << rs1.id() << ", " << rs2.id() << ", "
            << map_name(label.name()) << ");\n";
    };

    switch (opcode) {
    case Opcode::Lui: {
        require_count(instruction, 2);
        const Register &rd = require_register(instruction, 0);
        const Operand &target = instruction.operand(1);
        if (target.is_symbol()) {
            out << "    LA(" << rd.id() << ", "
                << map_name(target.as_symbol().name()) << ");\n";
        } else if (target.is_immediate()) {
            out << "    LUI(" << rd.id() << ", "
                << hex_lui_imm(target.immediate_bits()) << ");\n";
        } else {
            fail(instruction, "operand 1 must be a symbol or an immediate");
        }
        return;
    }

    case Opcode::Add: emit_rrr("ADD"); return;
    case Opcode::Sub: emit_rrr("SUB"); return;
    case Opcode::And: emit_rrr("AND"); return;
    case Opcode::Or: emit_rrr("OR"); return;
    case Opcode::Xor: emit_rrr("XOR"); return;
    case Opcode::Sll: emit_rrr("SLL"); return;
    case Opcode::Srl: emit_rrr("SRL"); return;
    case Opcode::Sra: emit_rrr("SRA"); return;
    case Opcode::Slt: emit_rrr("SLT"); return;
    case Opcode::Sltu: emit_rrr("SLTU"); return;

    case Opcode::Addi: emit_rri("ADDI"); return;
    case Opcode::Andi: emit_rri("ANDI"); return;
    case Opcode::Ori: emit_rri("ORI"); return;
    case Opcode::Xori: emit_rri("XORI"); return;
    case Opcode::Slti: emit_rri("SLTI"); return;
    case Opcode::Sltiu: emit_rri("SLTIU"); return;
    case Opcode::Slli: emit_rri("SLLI"); return;
    case Opcode::Srli: emit_rri("SRLI"); return;
    case Opcode::Srai: emit_rri("SRAI"); return;

    case Opcode::Mul: emit_rrr("MUL"); return;
    case Opcode::Div: emit_rrr("DIV"); return;
    case Opcode::Divu: emit_rrr("DIVU"); return;
    case Opcode::Rem: emit_rrr("REM"); return;
    case Opcode::Remu: emit_rrr("REMU"); return;

    case Opcode::Lb: emit_load("LB"); return;
    case Opcode::Lbu: emit_load("LBU"); return;
    case Opcode::Lh: emit_load("LH"); return;
    case Opcode::Lhu: emit_load("LHU"); return;
    case Opcode::Lw: emit_load("LW"); return;
    case Opcode::Lwu: emit_load("LWU"); return;
    case Opcode::Ld: emit_load("LD"); return;

    case Opcode::Sb: emit_store("SB"); return;
    case Opcode::Sh: emit_store("SH"); return;
    case Opcode::Sw: emit_store("SW"); return;
    case Opcode::Sd: emit_store("SD"); return;

    case Opcode::Beq: emit_branch("BEQ"); return;
    case Opcode::Bne: emit_branch("BNE"); return;
    case Opcode::Blt: emit_branch("BLT"); return;
    case Opcode::Bltu: emit_branch("BLTU"); return;

    case Opcode::Jal: {
        require_count(instruction, 2);
        const Register &rd = require_register(instruction, 0);
        const Operand &target = instruction.operand(1);
        if (rd.id() == (RegisterId)Register::Physical::Ra
            && target.is_symbol()) {
            out << "    CALL(" << map_name(target.as_symbol().name())
                << ");\n";
        } else if (rd.id() == (RegisterId)Register::Physical::Zero
                   && target.is_label()) {
            out << "    J(" << map_name(target.as_label().name()) << ");\n";
        } else {
            fail(
                instruction,
                "unsupported form; expected jal ra, symbol or jal zero, label"
            );
        }
        return;
    }

    case Opcode::Jalr: {
        require_count(instruction, 3);
        const Register &rd = require_register(instruction, 0);
        const Register &rs1 = require_register(instruction, 1);
        int64_t immediate = require_immediate(instruction, 2);
        if (immediate != 0)
            fail(instruction, "jalr immediate must be zero");
        if (rd.id() == (RegisterId)Register::Physical::Ra) {
            out << "    CALLR(" << rs1.id() << ");\n";
        } else if (rd.id() == (RegisterId)Register::Physical::Zero
                   && rs1.id() == (RegisterId)Register::Physical::Ra) {
            out << "    RET();\n";
        } else {
            fail(
                instruction,
                "unsupported form; expected jalr ra, rs, 0 or jalr zero, ra, 0"
            );
        }
        return;
    }

    case Opcode::Ecall: {
        require_count(instruction, 0);
        out << "    ECALL();\n";
        return;
    }

    /* These two pseudo-instructions are accepted explicitly by the VM code
     * generator mapping, although the normal pipeline expands them first. */
    case Opcode::Li: {
        require_count(instruction, 2);
        const Register &rd = require_register(instruction, 0);
        const Operand &operand = instruction.operand(1);
        if (!operand.is_immediate())
            fail(instruction, "operand 1 must be an immediate");
        out << "    LI(" << rd.id() << ", "
            << hex_bits(operand.immediate_bits()) << ");\n";
        return;
    }

    case Opcode::La: {
        require_count(instruction, 2);
        const Register &rd = require_register(instruction, 0);
        const Symbol &symbol = require_symbol(instruction, 1);
        out << "    LA(" << rd.id() << ", " << map_name(symbol.name())
            << ");\n";
        return;
    }

    default: break;
    }

    if (instruction.is_pseudo())
        fail(instruction, "pseudo-instruction was not expanded");
    fail(instruction, "unsupported instruction");
}

uint32_t maximum_register_id(const TranslationUnit &unit) {
    uint32_t maximum = 0;
    bool found = false;

    auto visit = [&](const Register &reg) {
        if (!reg.valid()) return;
        if (!found || reg.id() > maximum) maximum = reg.id();
        found = true;
    };

    for (const Function &function : unit.functions) {
        for (const Instruction &instruction : function.instructions) {
            for (const Operand &operand : instruction.operands()) {
                switch (operand.kind()) {
                case Operand::Kind::Register:
                    visit(operand.as_register());
                    break;
                case Operand::Kind::Memory:
                    visit(operand.as_memory().base);
                    break;
                default: break;
                }
            }
        }
    }

    if (!found) return 0;
    return maximum;
}

void emit_global_object(std::ostream &out, const GlobalObject &object) {
    if (object.size() == 0)
        throw std::runtime_error(
            "lir codegen: global object '" + object.name() + "' has zero size"
        );
    if (object.alignment() > 1)
        out << "_Alignas(" << object.alignment() << ") ";
    out << "unsigned char " << map_name(object.name()) << "["
        << object.size() << "]";
    if (!object.initial_data().empty()) {
        out << " = {";
        for (size_t i = 0; i < object.initial_data().size(); ++i) {
            if (i != 0) out << ", ";
            out << (unsigned int)object.initial_data()[i];
        }
        out << "}";
    }
    out << ";\n";
}

void emit_string_constant(std::ostream &out, const StringConstant &constant) {
    std::string data = constant.data();
    if (data.empty()) data.push_back('\0');
    out << "unsigned char " << map_name(constant.name()) << "[" << data.size()
        << "] = {";
    for (size_t i = 0; i < data.size(); ++i) {
        if (i != 0) out << ", ";
        out << (unsigned int)(unsigned char)data[i];
    }
    out << "};\n";
}

void emit_function(std::ostream &out, const Function &function) {
    out << "void " << map_name(function.name) << "(void) {\n";

    std::map<size_t, std::vector<const Label *>> labels_at;
    for (const auto &placement : function.labels)
        labels_at[placement.instruction_index].push_back(&placement.label);

    for (size_t index = 0; index <= function.instructions.size(); ++index) {
        auto found = labels_at.find(index);
        if (found != labels_at.end()) {
            for (const Label *label : found->second)
                out << "    LABEL(" << map_name(label->name()) << ");\n";
        }
        if (index < function.instructions.size())
            emit_instruction(out, function.instructions[index]);
    }

    out << "}\n";
}

} // namespace

std::string generate_vm_c(const TranslationUnit &unit) {
    const Function *main_function = unit.find_function("main");
    if (main_function == nullptr)
        throw std::runtime_error(
            "lir codegen: translation unit has no 'main' function"
        );

    const uint32_t max_reg = maximum_register_id(unit);
    uint64_t nregs = 16;
    if (max_reg >= 15) nregs = (uint64_t)max_reg + 1;
    if (nregs < 16) nregs = 16;

    std::ostringstream out;
    out << "#undef NREGS\n";
    out << "#define NREGS " << nregs << "\n";
    out << "#include \"vm.h\"\n\n";

    for (const Function &function : unit.functions)
        out << "void " << map_name(function.name) << "(void);\n";

    if (!unit.functions.empty()
        || !unit.global_objects.empty() || !unit.string_constants.empty())
        out << '\n';

    for (const GlobalObject &object : unit.global_objects)
        emit_global_object(out, object);
    for (const StringConstant &constant : unit.string_constants)
        emit_string_constant(out, constant);

    if (!unit.global_objects.empty() || !unit.string_constants.empty())
        out << '\n';

    for (const Function &function : unit.functions)
        emit_function(out, function);

    out << "\nVM_MAIN(" << map_name(main_function->name) << ")\n";
    return out.str();
}

void emit_vm_c(const TranslationUnit &unit, std::ostream &out) {
    std::string generated = generate_vm_c(unit);
    out << generated;
}

} // namespace lir
