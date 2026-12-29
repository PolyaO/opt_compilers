#include "lir/expander.hpp"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "lir/function.hpp"
#include "lir/instruction.hpp"
#include "lir/label.hpp"
#include "lir/register.hpp"
#include "lir/symbol.hpp"
#include "lir/translation_unit.hpp"

namespace lir {

namespace {

Register physical(Register::Physical reg) { return Register::physical(reg); }

Register zero_reg() { return physical(Register::Physical::Zero); }
Register ra_reg() { return physical(Register::Physical::Ra); }
Register sp_reg() { return physical(Register::Physical::Sp); }
Register a0_reg() { return physical(Register::Physical::A0); }
Register a1_reg() { return physical(Register::Physical::A1); }
Register a2_reg() { return physical(Register::Physical::A2); }
Register a3_reg() { return physical(Register::Physical::A3); }

Register argument_reg(size_t index) {
    switch (index) {
    case 0: return a0_reg();
    case 1: return a1_reg();
    case 2: return a2_reg();
    default: return a3_reg();
    }
}

Operand imm(uint64_t bits) { return Operand::immediate_from_bits(bits); }

Operand memory(Register base, size_t offset) {
    return Operand::memory(base, (int64_t)offset);
}

class FunctionExpander {
  public:
    FunctionExpander(TranslationUnit &unit, Function &function) :
        unit_(unit), function_(function) {}

    void run(bool &needs_memcpy, bool &needs_memset) {
        needs_memcpy_ = false;
        needs_memset_ = false;

        std::vector<Instruction> old_instructions =
            std::move(function_.instructions);
        std::vector<Function::LabelPlacement> old_labels = function_.labels;

        // Keep function_.labels in place while allocating synthetic labels so
        // that new_label() avoids names already used by the original function.
        out_.clear();
        new_labels_.clear();

        std::map<size_t, std::vector<Label>> labels_at;
        for (const auto &placement : old_labels) {
            labels_at[placement.instruction_index].push_back(placement.label);
        }

        for (size_t i = 0; i < old_instructions.size(); ++i) {
            bind_old_labels(labels_at, i);
            expand_instruction(old_instructions[i]);
        }
        bind_old_labels(labels_at, old_instructions.size());

        function_.instructions = std::move(out_);
        function_.labels = std::move(new_labels_);

        needs_memcpy = needs_memcpy_;
        needs_memset = needs_memset_;
    }

  private:
    TranslationUnit &unit_;
    Function &function_;
    std::vector<Instruction> out_;
    std::vector<Function::LabelPlacement> new_labels_;
    bool needs_memcpy_ = false;
    bool needs_memset_ = false;

    Register new_virtual() { return unit_.new_virtual_register(); }

    void emit(Instruction instruction) {
        out_.push_back(std::move(instruction));
    }

    void emit(Opcode opcode) { out_.emplace_back(opcode); }

    void emit(Opcode opcode, std::initializer_list<Operand> operands) {
        out_.emplace_back(opcode, operands);
    }

    void emit_vector(Opcode opcode, std::vector<Operand> operands) {
        out_.emplace_back(opcode, std::move(operands));
    }

    void bind(Label label) {
        new_labels_.push_back(
            Function::LabelPlacement{std::move(label), out_.size()}
        );
    }

    void bind_old_labels(
        const std::map<size_t, std::vector<Label>> &labels_at, size_t index
    ) {
        auto it = labels_at.find(index);
        if (it == labels_at.end()) return;
        for (const Label &label : it->second) bind(label);
    }

    // ------------------------------------------------------------------
    // Constant and address loading
    // ------------------------------------------------------------------

    void emit_low32(Register rd, uint32_t value) {
        if (value <= 0x7ffu) {
            emit(Opcode::Ori, {rd, zero_reg(), imm((uint64_t)value)});
            return;
        }

        // Build 32 bits from three chunks of at most 11 bits.  Keeping every
        // immediate in [0, 0x7ff] avoids relying on sign extension of larger
        // immediate fields.
        uint32_t top = value >> 22;
        uint32_t middle = (value >> 11) & 0x7ffu;
        uint32_t low = value & 0x7ffu;

        emit(Opcode::Ori, {rd, zero_reg(), imm((uint64_t)top)});
        emit(Opcode::Slli, {rd, rd, Operand(11)});
        emit(Opcode::Ori, {rd, rd, imm((uint64_t)middle)});
        emit(Opcode::Slli, {rd, rd, Operand(11)});
        emit(Opcode::Ori, {rd, rd, imm((uint64_t)low)});
    }

    void emit_li_base(Register rd, uint64_t bits) {
        if (bits <= 0x7ffULL) {
            emit(Opcode::Ori, {rd, zero_reg(), imm(bits)});
            return;
        }

        if (bits >= 0xfffffffffffff800ULL) {
            emit(Opcode::Addi, {rd, zero_reg(), imm(bits)});
            return;
        }

        uint64_t high32 = bits >> 32;
        uint64_t low32 = bits & 0xffffffffULL;

        if (high32 == 0) {
            emit_low32(rd, (uint32_t)low32);
            return;
        }

        // Lui receives a signed 32-bit value in canonical immediate form.
        uint64_t high_bits = high32 & 0xffffffffULL;
        if ((high_bits & 0x80000000ULL) != 0)
            high_bits |= 0xffffffff00000000ULL;
        emit(Opcode::Lui, {rd, imm(high_bits)});

        if (low32 == 0) return;

        Register low_part = new_virtual();
        emit_low32(low_part, (uint32_t)low32);
        emit(Opcode::Or, {rd, rd, low_part});
    }

    void expand_li(const Instruction &ins) {
        Register rd = ins.operand(0).as_register();
        uint64_t bits = ins.operand(1).immediate_bits();
        emit_li_base(rd, bits);
    }

    void expand_la(const Instruction &ins) {
        Register rd = ins.operand(0).as_register();
        // Symbol addresses are resolved at placement time.  Keep the symbol
        // in the base address-loading instruction as a relocation placeholder.
        emit(Opcode::Lui, {rd, ins.operand(1)});
    }

    void expand_lea(const Instruction &ins) {
        Register rd = ins.operand(0).as_register();
        Register base = ins.operand(1).as_register();
        Operand immediate = ins.operand(2);

        int64_t value = immediate.as_immediate();
        if (value >= -2048 && value <= 2047) {
            emit(Opcode::Addi, {rd, base, immediate});
            return;
        }

        Register delta = new_virtual();
        emit_li_base(delta, immediate.immediate_bits());
        emit(Opcode::Add, {rd, base, delta});
    }

    // ------------------------------------------------------------------
    // Moves, unary pseudo-instructions and normalization
    // ------------------------------------------------------------------

    void expand_mv(const Instruction &ins) {
        emit(Opcode::Addi, {ins.operand(0), ins.operand(1), Operand(0)});
    }

    void expand_nop() {
        emit(Opcode::Addi, {zero_reg(), zero_reg(), Operand(0)});
    }

    void expand_neg(const Instruction &ins) {
        emit(Opcode::Sub, {ins.operand(0), zero_reg(), ins.operand(1)});
    }

    void expand_not(const Instruction &ins) {
        emit(Opcode::Xori, {ins.operand(0), ins.operand(1), Operand(-1)});
    }

    void expand_seqz(const Instruction &ins) {
        emit(Opcode::Sltiu, {ins.operand(0), ins.operand(1), Operand(1)});
    }

    void expand_snez(const Instruction &ins) {
        emit(Opcode::Sltu, {ins.operand(0), zero_reg(), ins.operand(1)});
    }

    void expand_sltz(const Instruction &ins) {
        emit(Opcode::Slt, {ins.operand(0), ins.operand(1), zero_reg()});
    }

    void expand_sgtz(const Instruction &ins) {
        emit(Opcode::Slt, {ins.operand(0), zero_reg(), ins.operand(1)});
    }

    void expand_shift_pair(
        const Instruction &ins,
        int64_t left,
        int64_t right,
        Opcode shift_left,
        Opcode shift_right
    ) {
        emit(shift_left, {ins.operand(0), ins.operand(1), Operand(left)});
        emit(shift_right, {ins.operand(0), ins.operand(0), Operand(right)});
    }

    // ------------------------------------------------------------------
    // Memory copy and initialization
    // ------------------------------------------------------------------

    size_t immediate_size(const Operand &operand, const char *operation) {
        int64_t value = operand.as_immediate();
        if (value < 0)
            throw std::invalid_argument(
                std::string("lir: negative ") + operation + " size"
            );
        return (size_t)value;
    }

    void emit_register_copy(Register destination, Register source) {
        emit(Opcode::Addi, {destination, source, Operand(0)});
    }

    std::vector<Register> save_caller_saved_registers() {
        static constexpr Register::Physical regs[] = {
            Register::Physical::Ra,
            Register::Physical::A0,
            Register::Physical::A1,
            Register::Physical::A2,
            Register::Physical::A3,
            Register::Physical::T0,
            Register::Physical::T1,
            Register::Physical::T2,
            Register::Physical::T3,
        };
        std::vector<Register> saved;
        saved.reserve(sizeof(regs) / sizeof(regs[0]));
        for (Register::Physical reg : regs) {
            Register copy = new_virtual();
            emit_register_copy(copy, physical(reg));
            saved.push_back(copy);
        }
        return saved;
    }

    void restore_caller_saved_registers(const std::vector<Register> &saved) {
        static constexpr Register::Physical regs[] = {
            Register::Physical::Ra,
            Register::Physical::A0,
            Register::Physical::A1,
            Register::Physical::A2,
            Register::Physical::A3,
            Register::Physical::T0,
            Register::Physical::T1,
            Register::Physical::T2,
            Register::Physical::T3,
        };
        for (size_t i = 0; i < saved.size(); ++i)
            emit_register_copy(physical(regs[i]), saved[i]);
    }

    void emit_call_builtin(const char *name) {
        emit(Opcode::Jal, {ra_reg(), Symbol(name, Symbol::Kind::Function)});
    }

    void call_memcpy_builtin(Register dst, Register src, size_t size) {
        needs_memcpy_ = true;

        // The builtin helper is reached through a call, so it may clobber
        // every caller-saved physical register.  A memory-copy
        // pseudo-instruction must leave registers untouched.
        std::vector<Register> caller_saved = save_caller_saved_registers();

        // Preserve both source registers before writing ABI argument
        // registers, since operands may themselves be physical registers.
        Register saved_dst = new_virtual();
        Register saved_src = new_virtual();
        emit_register_copy(saved_dst, dst);
        emit_register_copy(saved_src, src);

        emit_register_copy(a0_reg(), saved_dst);
        emit_register_copy(a1_reg(), saved_src);
        emit_li_base(a2_reg(), (uint64_t)size);
        emit_call_builtin("__builtin_memcpy");
        restore_caller_saved_registers(caller_saved);
    }

    void call_memset_builtin(Register dst, size_t size) {
        needs_memset_ = true;

        std::vector<Register> caller_saved = save_caller_saved_registers();

        Register saved_dst = new_virtual();
        emit_register_copy(saved_dst, dst);
        emit_register_copy(a0_reg(), saved_dst);
        emit(Opcode::Addi, {a1_reg(), zero_reg(), Operand(0)});
        emit_li_base(a2_reg(), (uint64_t)size);
        emit_call_builtin("__builtin_memset");
        restore_caller_saved_registers(caller_saved);
    }

    void expand_memcopy(const Instruction &ins) {
        Register dst = ins.operand(0).as_register();
        Register src = ins.operand(1).as_register();
        size_t size = immediate_size(ins.operand(2), "memcopy");

        if (size == 0) return;

        if (size >= 32) {
            call_memcpy_builtin(dst, src, size);
            return;
        }

        size_t offset = 0;
        while (size - offset >= 8) {
            Register word = new_virtual();
            emit(Opcode::Ld, {word, memory(src, offset)});
            emit(Opcode::Sd, {word, memory(dst, offset)});
            offset += 8;
        }

        while (offset < size) {
            Register byte = new_virtual();
            emit(Opcode::Lbu, {byte, memory(src, offset)});
            emit(Opcode::Sb, {byte, memory(dst, offset)});
            ++offset;
        }
    }

    void expand_memzero(const Instruction &ins) {
        Register dst = ins.operand(0).as_register();
        size_t size = immediate_size(ins.operand(1), "memzero");

        if (size == 0) return;

        if (size >= 32) {
            call_memset_builtin(dst, size);
            return;
        }

        size_t offset = 0;
        while (size - offset >= 8) {
            emit(Opcode::Sd, {zero_reg(), memory(dst, offset)});
            offset += 8;
        }

        while (offset < size) {
            emit(Opcode::Sb, {zero_reg(), memory(dst, offset)});
            ++offset;
        }
    }

    // ------------------------------------------------------------------
    // Branches, jumps, calls and returns
    // ------------------------------------------------------------------

    void expand_beqz(const Instruction &ins) {
        emit(Opcode::Beq, {ins.operand(0), zero_reg(), ins.operand(1)});
    }

    void expand_bnez(const Instruction &ins) {
        emit(Opcode::Bne, {ins.operand(0), zero_reg(), ins.operand(1)});
    }

    void expand_bgt(const Instruction &ins) {
        emit(Opcode::Blt, {ins.operand(1), ins.operand(0), ins.operand(2)});
    }

    void expand_bgtu(const Instruction &ins) {
        emit(Opcode::Bltu, {ins.operand(1), ins.operand(0), ins.operand(2)});
    }

    void expand_bge(const Instruction &ins, bool is_unsigned) {
        Label skip = function_.new_label();
        emit(
            is_unsigned ? Opcode::Bltu : Opcode::Blt,
            {ins.operand(0), ins.operand(1), skip}
        );
        emit(Opcode::Jal, {zero_reg(), ins.operand(2)});
        bind(skip);
    }

    void expand_ble(const Instruction &ins, bool is_unsigned) {
        Label skip = function_.new_label();
        emit(
            is_unsigned ? Opcode::Bltu : Opcode::Blt,
            {ins.operand(1), ins.operand(0), skip}
        );
        emit(Opcode::Jal, {zero_reg(), ins.operand(2)});
        bind(skip);
    }

    void expand_j(const Instruction &ins) {
        emit(Opcode::Jal, {zero_reg(), ins.operand(0)});
    }

    void expand_jr(const Instruction &ins) {
        emit(Opcode::Jalr, {zero_reg(), ins.operand(0), Operand(0)});
    }

    void expand_call(const Instruction &ins) {
        emit(Opcode::Jal, {ra_reg(), ins.operand(0)});
    }

    void expand_callr(const Instruction &ins) {
        emit(Opcode::Jalr, {ra_reg(), ins.operand(0), Operand(0)});
    }

    void expand_ret() {
        emit(Opcode::Jalr, {zero_reg(), ra_reg(), Operand(0)});
    }

    // ------------------------------------------------------------------
    // System calls
    // ------------------------------------------------------------------

    void expand_syscall(const Instruction &ins) {
        if (ins.operand_count() == 0)
            throw std::invalid_argument(
                "lir: syscall pseudo-instruction has no result operand"
            );

        Register result = ins.operand(0).as_register();
        std::vector<Register> arguments;
        arguments.reserve(ins.operand_count() - 1);
        for (size_t i = 1; i < ins.operand_count(); ++i)
            arguments.push_back(ins.operand(i).as_register());

        // Preserve the original argument registers: the pseudo-instruction
        // must only produce its result register, while ecall itself only
        // modifies a0.
        std::vector<Register> original;
        original.reserve(4);
        for (size_t i = 0; i < 4; ++i) {
            Register copy = new_virtual();
            emit_register_copy(copy, argument_reg(i));
            original.push_back(copy);
        }

        // Stack arguments are written first so that writing the register
        // arguments cannot clobber a register still needed by a stack store.
        for (size_t i = 4; i < arguments.size(); ++i) {
            size_t stack_offset = (i - 4) * 8;
            emit(Opcode::Sd, {arguments[i], memory(sp_reg(), stack_offset)});
        }

        size_t register_count = arguments.size() < 4 ? arguments.size() : 4;
        std::vector<Register> saved;
        saved.reserve(register_count);
        for (size_t i = 0; i < register_count; ++i) {
            Register copy = new_virtual();
            emit_register_copy(copy, arguments[i]);
            saved.push_back(copy);
        }

        for (size_t i = 0; i < register_count; ++i) {
            emit_register_copy(argument_reg(i), saved[i]);
        }

        emit(Opcode::Ecall);
        emit_register_copy(result, a0_reg());

        for (size_t i = 0; i < 4; ++i) {
            if (result.valid() && result.is_physical()
                && result.id() == argument_reg(i).id())
                continue;
            emit_register_copy(argument_reg(i), original[i]);
        }
    }

    // ------------------------------------------------------------------
    // Dispatch
    // ------------------------------------------------------------------

    void expand_instruction(const Instruction &ins) {
        switch (ins.opcode()) {
        case Opcode::Li: expand_li(ins); return;
        case Opcode::La: expand_la(ins); return;
        case Opcode::Lea: expand_lea(ins); return;

        case Opcode::Mv: expand_mv(ins); return;
        case Opcode::Nop: expand_nop(); return;
        case Opcode::Neg: expand_neg(ins); return;
        case Opcode::Not: expand_not(ins); return;
        case Opcode::Seqz: expand_seqz(ins); return;
        case Opcode::Snez: expand_snez(ins); return;
        case Opcode::Sltz: expand_sltz(ins); return;
        case Opcode::Sgtz: expand_sgtz(ins); return;

        case Opcode::SextB:
            expand_shift_pair(ins, 56, 56, Opcode::Slli, Opcode::Srai);
            return;
        case Opcode::SextH:
            expand_shift_pair(ins, 48, 48, Opcode::Slli, Opcode::Srai);
            return;
        case Opcode::SextW:
            expand_shift_pair(ins, 32, 32, Opcode::Slli, Opcode::Srai);
            return;
        case Opcode::ZextB:
            expand_shift_pair(ins, 56, 56, Opcode::Slli, Opcode::Srli);
            return;
        case Opcode::ZextH:
            expand_shift_pair(ins, 48, 48, Opcode::Slli, Opcode::Srli);
            return;
        case Opcode::ZextW:
            expand_shift_pair(ins, 32, 32, Opcode::Slli, Opcode::Srli);
            return;

        case Opcode::Memcopy: expand_memcopy(ins); return;
        case Opcode::Memzero: expand_memzero(ins); return;

        case Opcode::Beqz: expand_beqz(ins); return;
        case Opcode::Bnez: expand_bnez(ins); return;
        case Opcode::Bgt: expand_bgt(ins); return;
        case Opcode::Bge: expand_bge(ins, false); return;
        case Opcode::Ble: expand_ble(ins, false); return;
        case Opcode::Bgtu: expand_bgtu(ins); return;
        case Opcode::Bgeu: expand_bge(ins, true); return;
        case Opcode::Bleu: expand_ble(ins, true); return;

        case Opcode::J: expand_j(ins); return;
        case Opcode::Jr: expand_jr(ins); return;
        case Opcode::Call: expand_call(ins); return;
        case Opcode::Callr: expand_callr(ins); return;
        case Opcode::Ret: expand_ret(); return;
        case Opcode::Syscall: expand_syscall(ins); return;

        default:
            if (is_base_instruction(ins.opcode())) {
                emit(ins);
                return;
            }
            throw std::logic_error(
                "lir: unsupported pseudo-instruction '"
                + std::string(ins.mnemonic()) + "'"
            );
        }
    }
};

void add_memcpy_helper(TranslationUnit &unit) {
    if (unit.find_function("__builtin_memcpy") != nullptr) return;
    if (unit.find_symbol("__builtin_memcpy") != nullptr)
        throw std::logic_error(
            "lir: symbol '__builtin_memcpy' already exists and is not a "
            "function"
        );

    Function *function = unit.add_function("__builtin_memcpy");
    Register dst = function->new_virtual_register();
    Register src = function->new_virtual_register();
    Register count = function->new_virtual_register();
    Register byte = function->new_virtual_register();
    Label loop = function->new_label();
    Label done = function->new_label();

    // a0 = dst, a1 = src, a2 = count.  Keep a0 unchanged as the return value.
    function->emit(Opcode::Addi, {dst, a0_reg(), Operand(0)});
    function->emit(Opcode::Addi, {src, a1_reg(), Operand(0)});
    function->emit(Opcode::Addi, {count, a2_reg(), Operand(0)});

    function->bind_label(loop);
    function->emit(Opcode::Beq, {count, zero_reg(), done});
    function->emit(Opcode::Lbu, {byte, Operand::memory(src, 0)});
    function->emit(Opcode::Sb, {byte, Operand::memory(dst, 0)});
    function->emit(Opcode::Addi, {dst, dst, Operand(1)});
    function->emit(Opcode::Addi, {src, src, Operand(1)});
    function->emit(Opcode::Addi, {count, count, Operand(-1)});
    function->emit(Opcode::Jal, {zero_reg(), loop});
    function->bind_label(done);
    function->emit(Opcode::Jalr, {zero_reg(), ra_reg(), Operand(0)});
}

void add_memset_helper(TranslationUnit &unit) {
    if (unit.find_function("__builtin_memset") != nullptr) return;
    if (unit.find_symbol("__builtin_memset") != nullptr)
        throw std::logic_error(
            "lir: symbol '__builtin_memset' already exists and is not a "
            "function"
        );

    Function *function = unit.add_function("__builtin_memset");
    Register dst = function->new_virtual_register();
    Register value = function->new_virtual_register();
    Register count = function->new_virtual_register();
    Label loop = function->new_label();
    Label done = function->new_label();

    // a0 = dst, a1 = value, a2 = count.  Keep a0 unchanged as return value.
    function->emit(Opcode::Addi, {dst, a0_reg(), Operand(0)});
    function->emit(Opcode::Addi, {value, a1_reg(), Operand(0)});
    function->emit(Opcode::Addi, {count, a2_reg(), Operand(0)});

    function->bind_label(loop);
    function->emit(Opcode::Beq, {count, zero_reg(), done});
    function->emit(Opcode::Sb, {value, Operand::memory(dst, 0)});
    function->emit(Opcode::Addi, {dst, dst, Operand(1)});
    function->emit(Opcode::Addi, {count, count, Operand(-1)});
    function->emit(Opcode::Jal, {zero_reg(), loop});
    function->bind_label(done);
    function->emit(Opcode::Jalr, {zero_reg(), ra_reg(), Operand(0)});
}

} // namespace

void expand_pseudo_instructions(TranslationUnit &unit) {
    bool needs_memcpy = false;
    bool needs_memset = false;

    for (Function &function : unit.functions) {
        bool function_needs_memcpy = false;
        bool function_needs_memset = false;
        FunctionExpander expander(unit, function);
        expander.run(function_needs_memcpy, function_needs_memset);
        if (function_needs_memcpy) needs_memcpy = true;
        if (function_needs_memset) needs_memset = true;
    }

    if (needs_memcpy) add_memcpy_helper(unit);
    if (needs_memset) add_memset_helper(unit);
}

} // namespace lir
