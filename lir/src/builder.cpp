#include "lir/builder.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "hir/hir.hpp"
#include "lir/lir.hpp"
#include "semantics/type_info.hpp"

namespace lir {

namespace {

using HK = hir::Instruction::Kind;
using HirInstruction = hir::Instruction;
using hir::Object;
using hir::ValueId;

size_t align_up(size_t value, size_t alignment) {
    if (alignment <= 1) return value;
    size_t rem = value % alignment;
    return rem == 0 ? value : value + (alignment - rem);
}

Register::Physical argument_register(int index) {
    switch (index) {
    case 0: return Register::Physical::A0;
    case 1: return Register::Physical::A1;
    case 2: return Register::Physical::A2;
    default: return Register::Physical::A3;
    }
}

class LirBuilder {
  public:
    LirBuilder(
        const hir::TranslationUnit &hir, const semantics::TypeTable &types
    ) : hir_(hir), tb_(types), unit_(std::make_unique<TranslationUnit>()) {}

    std::unique_ptr<TranslationUnit> build() {
        infer_types();
        build_data_and_symbols();

        for (const hir::Function &function : hir_.functions)
            build_function(function);

        return std::move(unit_);
    }

  private:
    const hir::TranslationUnit &hir_;
    const semantics::TypeTable &tb_;
    std::unique_ptr<TranslationUnit> unit_;

    std::unordered_map<const hir::Constant *, std::string> string_symbols_;
    std::unordered_map<const Object *, std::string> global_symbols_;
    std::unordered_map<ValueId, semantics::object_type> temp_types_;

    // Per-function state.
    const hir::Function *current_function_ = nullptr;
    semantics::object_type return_type_;
    bool return_aggregate_ = false;
    int64_t hidden_return_slot_ = 0;
    bool has_hidden_return_slot_ = false;
    std::unordered_map<const Object *, int64_t> object_slots_;
    std::unordered_map<ValueId, int64_t> aggregate_slots_;
    std::unordered_map<ValueId, Register> temp_regs_;
    std::map<uint32_t, Label> hir_labels_;
    std::vector<Instruction> body_;
    std::vector<std::pair<Label, size_t>> body_labels_;
    int64_t cursor_ = -16;
    size_t max_outgoing_ = 0;
    uint32_t next_synthetic_label_ = 0;

    // ------------------------------------------------------------------
    // Type helpers
    // ------------------------------------------------------------------

    semantics::object_type builtin(std::string_view name) const {
        semantics::object_type type;
        type.type_id = tb_.get_id(name);
        return type;
    }

    semantics::object_type int32_type() const { return builtin("int32_t"); }
    semantics::object_type uint64_type() const { return builtin("uint64_t"); }

    semantics::object_type
    builtin_integer_type(size_t bytes, bool is_signed) const {
        std::string_view name;
        switch (bytes) {
        case 1: name = is_signed ? "int8_t" : "uint8_t"; break;
        case 2: name = is_signed ? "int16_t" : "uint16_t"; break;
        case 4: name = is_signed ? "int32_t" : "uint32_t"; break;
        default: name = is_signed ? "int64_t" : "uint64_t"; break;
        }
        return builtin(name);
    }

    bool is_integer(const semantics::object_type &type) const {
        return type.is_integer(tb_);
    }

    bool is_pointer_like(const semantics::object_type &type) const {
        return type.is_pointer(tb_) || type.is_array(tb_);
    }

    bool is_aggregate(const semantics::object_type &type) const {
        return type.is_aggregate(tb_);
    }

    bool is_signed_integer(const semantics::object_type &type) const {
        return type.is_integer(tb_) && tb_.get(type.type_id).is_signed;
    }

    size_t type_size(const semantics::object_type &type) const {
        if (type.is_function(tb_)) return 8;
        size_t size = type.size_of(tb_);
        return size == 0 ? 1 : size;
    }

    size_t type_alignment(const semantics::object_type &type) const {
        size_t alignment = type.align_of(tb_);
        return alignment == 0 ? 1 : alignment;
    }

    const semantics::object_type &value_type(ValueId id) const {
        const hir::Value &value = hir_.value(id);
        if (value.is_object()) return value.as_object().type;
        if (value.is_constant()) return value.as_constant().type;
        if (value.is_function()) return value.as_function().type;

        auto it = temp_types_.find(id);
        if (it != temp_types_.end()) return it->second;

        throw std::runtime_error(
            "lir builder: HIR value v" + std::to_string(id)
            + " has no associated type"
        );
    }

    std::optional<semantics::object_type>
    function_signature_type(const semantics::object_type &type) const {
        if (type.is_function(tb_)) return type;
        if (type.is_pointer(tb_)) {
            semantics::object_type pointee = type.pointee_type(tb_);
            if (pointee.is_function(tb_)) return pointee;
        }
        return std::nullopt;
    }

    semantics::object_type common_arithmetic_type(
        const semantics::object_type &left, const semantics::object_type &right
    ) const {
        const semantics::type_info &li = tb_.get(left.type_id);
        const semantics::type_info &ri = tb_.get(right.type_id);
        size_t lsize = li.size;
        size_t rsize = ri.size;
        size_t size = std::max(lsize, rsize);
        bool is_signed;
        if (lsize == rsize) is_signed = li.is_signed && ri.is_signed;
        else if (lsize > rsize) is_signed = li.is_signed;
        else is_signed = ri.is_signed;
        return builtin_integer_type(size, is_signed);
    }

    semantics::object_type
    pointer_result_type(const semantics::object_type &type) const {
        if (type.is_array(tb_)) {
            semantics::object_type element = type.pointee_type(tb_);
            element.insert_pointer(false);
            return element;
        }
        return type;
    }

    semantics::object_type
    ptr_to_elem_result_type(const semantics::object_type &base_type) const {
        if (base_type.is_array(tb_)) {
            semantics::object_type element = base_type.pointee_type(tb_);
            element.insert_pointer(false);
            return element;
        }
        if (base_type.is_pointer(tb_)) {
            semantics::object_type element = base_type.pointee_type(tb_);
            if (element.is_array(tb_)) element = element.pointee_type(tb_);
            element.insert_pointer(false);
            return element;
        }
        semantics::object_type result = base_type;
        result.insert_pointer(false);
        return result;
    }

    // ------------------------------------------------------------------
    // Type inference for HIR temporary values
    // ------------------------------------------------------------------

    semantics::object_type
    infer_instruction_type(const HirInstruction &ins) const {
        switch (ins.kind()) {
        case HK::PtrTo: {
            semantics::object_type type = value_type(ins.base());
            type.insert_pointer(false);
            return type;
        }
        case HK::PtrToElm:
            return ptr_to_elem_result_type(value_type(ins.base()));
        case HK::PtrToFld: {
            semantics::object_type struct_type = value_type(ins.base());
            if (struct_type.is_pointer(tb_))
                struct_type = struct_type.pointee_type(tb_);
            if (!struct_type.is_struct(tb_))
                throw std::runtime_error(
                    "lir builder: ptrToFld base is not a structure"
                );
            const semantics::type_info &info = tb_.get(struct_type.type_id);
            uint32_t field = ins.field_index();
            if (field >= info.fields.size())
                throw std::runtime_error(
                    "lir builder: ptrToFld field index is out of range"
                );
            semantics::object_type result = info.fields[field].type;
            result.insert_pointer(false);
            return result;
        }
        case HK::Load: {
            semantics::object_type pointer_type = value_type(ins.pointer());
            if (pointer_type.is_pointer(tb_))
                return pointer_type.pointee_type(tb_);
            if (pointer_type.is_array(tb_))
                return pointer_type.pointee_type(tb_);
            throw std::runtime_error(
                "lir builder: load operand is not a pointer"
            );
        }
        case HK::Add:
        case HK::Sub: {
            semantics::object_type lhs_type = value_type(ins.lhs());
            semantics::object_type rhs_type = value_type(ins.rhs());
            if (is_pointer_like(lhs_type) && is_integer(rhs_type))
                return pointer_result_type(lhs_type);
            if (ins.kind() == HK::Add && is_integer(lhs_type)
                && is_pointer_like(rhs_type))
                return pointer_result_type(rhs_type);
            return common_arithmetic_type(lhs_type, rhs_type);
        }
        case HK::Mul:
        case HK::Div:
        case HK::Mod:
            return common_arithmetic_type(
                value_type(ins.lhs()), value_type(ins.rhs())
            );
        case HK::And:
        case HK::Or:
        case HK::Xor:
        case HK::Shl:
        case HK::Shr: return value_type(ins.lhs());
        case HK::LogicalAnd:
        case HK::LogicalOr: return int32_type();
        case HK::Neg:
        case HK::BitNot: return value_type(ins.operand(0));
        case HK::LogicalNot: return int32_type();
        case HK::Eq:
        case HK::Ne:
        case HK::Lt:
        case HK::Le:
        case HK::Gt:
        case HK::Ge: return int32_type();
        case HK::Call: {
            semantics::object_type callee_type = value_type(ins.callee());
            auto signature = function_signature_type(callee_type);
            if (!signature.has_value())
                throw std::runtime_error(
                    "lir builder: call target is not a function"
                );
            return tb_.get(signature->type_id).return_type;
        }
        case HK::Syscall: return uint64_type();
        case HK::Cast: return ins.cast_type();
        case HK::Store:
        case HK::Assign:
        case HK::Return:
        case HK::Label:
        case HK::Jump:
        case HK::Branch: break;
        }
        throw std::runtime_error(
            "lir builder: cannot infer type for HIR instruction"
        );
    }

    void infer_types() {
        temp_types_.reserve(hir_.values.size());
        for (const hir::Function &function : hir_.functions) {
            for (const HirInstruction &ins : function.instructions) {
                if (!ins.has_result()) continue;
                temp_types_[ins.result_id()] = infer_instruction_type(ins);
            }
        }
    }

    // ------------------------------------------------------------------
    // Global data and symbols
    // ------------------------------------------------------------------

    const std::string &symbol_for_global(const Object &object) const {
        auto it = global_symbols_.find(&object);
        if (it == global_symbols_.end())
            throw std::runtime_error(
                "lir builder: global object has no symbol"
            );
        return it->second;
    }

    const std::string &symbol_for_string(const hir::Constant &constant) const {
        auto it = string_symbols_.find(&constant);
        if (it == string_symbols_.end())
            throw std::runtime_error(
                "lir builder: string constant was not registered"
            );
        return it->second;
    }

    void build_data_and_symbols() {
        size_t unnamed_globals = 0;
        for (const Object &object : hir_.objects) {
            if (!object.is_global) continue;
            std::string name = object.name;
            if (name.empty())
                name = ".global" + std::to_string(unnamed_globals++);
            global_symbols_.emplace(&object, name);
            unit_->add_global_object(
                name, type_size(object.type), type_alignment(object.type)
            );
        }

        for (const hir::Constant &constant : hir_.constants) {
            if (!constant.is_string()) continue;
            StringConstant *string_constant =
                unit_->add_string_constant(constant.as_string());
            string_symbols_.emplace(&constant, string_constant->name());
        }
    }

    // ------------------------------------------------------------------
    // Frame layout and virtual helpers
    // ------------------------------------------------------------------

    Register physical(Register::Physical reg) const {
        return Register::physical(reg);
    }

    Register fp() const { return physical(Register::Physical::Bp); }
    Register sp() const { return physical(Register::Physical::Sp); }
    Register ra() const { return physical(Register::Physical::Ra); }
    Register t0() const { return physical(Register::Physical::T0); }
    Register a0() const { return physical(Register::Physical::A0); }

    Register new_virtual() { return unit_->new_virtual_register(); }

    Operand mem(Register base, int64_t offset) {
        return Operand::memory(base, offset);
    }

    void emit(Opcode opcode, std::initializer_list<Operand> operands) {
        body_.emplace_back(opcode, operands);
    }

    void emit_vector(Opcode opcode, std::vector<Operand> operands) {
        body_.emplace_back(opcode, std::move(operands));
    }

    void append(
        std::vector<Instruction> &out,
        Opcode opcode,
        std::initializer_list<Operand> operands
    ) {
        out.emplace_back(opcode, operands);
    }

    int64_t allocate_slot(size_t size, size_t alignment) {
        if (size == 0) size = 1;
        if (alignment == 0) alignment = 1;
        int64_t offset = cursor_ - (int64_t)size;
        int64_t a = (int64_t)alignment;
        int64_t rem = offset % a;
        if (rem != 0) offset -= (rem > 0 ? rem : a + rem);
        cursor_ = offset;
        return offset;
    }

    int64_t slot_for_object(const Object &object) {
        auto it = object_slots_.find(&object);
        if (it != object_slots_.end()) return it->second;
        int64_t slot =
            allocate_slot(type_size(object.type), type_alignment(object.type));
        object_slots_.emplace(&object, slot);
        return slot;
    }

    int64_t slot_for_aggregate_temp(ValueId id) {
        auto it = aggregate_slots_.find(id);
        if (it != aggregate_slots_.end()) return it->second;
        const semantics::object_type &type = value_type(id);
        int64_t slot = allocate_slot(type_size(type), type_alignment(type));
        aggregate_slots_.emplace(id, slot);
        return slot;
    }

    Label label_for_hir(uint32_t index) {
        auto it = hir_labels_.find(index);
        if (it != hir_labels_.end()) return it->second;
        Label label("L" + std::to_string(index));
        hir_labels_.emplace(index, label);
        return label;
    }

    Label make_synthetic_label() {
        return Label(".L_syn_" + std::to_string(next_synthetic_label_++));
    }

    void bind_in_body(Label label) {
        body_labels_.emplace_back(std::move(label), body_.size());
    }

    // ------------------------------------------------------------------
    // Load/store helpers
    // ------------------------------------------------------------------

    Opcode load_opcode_for_type(const semantics::object_type &type) const {
        size_t size = type_size(type);
        bool is_signed = is_signed_integer(type);
        if (size <= 1) return is_signed ? Opcode::Lb : Opcode::Lbu;
        if (size <= 2) return is_signed ? Opcode::Lh : Opcode::Lhu;
        if (size <= 4) return is_signed ? Opcode::Lw : Opcode::Lwu;
        return Opcode::Ld;
    }

    Opcode store_opcode_for_type(const semantics::object_type &type) const {
        size_t size = type_size(type);
        if (size <= 1) return Opcode::Sb;
        if (size <= 2) return Opcode::Sh;
        if (size <= 4) return Opcode::Sw;
        return Opcode::Sd;
    }

    std::optional<Opcode>
    normalization_opcode(const semantics::object_type &type) const {
        if (!is_integer(type)) return std::nullopt;
        size_t size = type_size(type);
        bool is_signed = is_signed_integer(type);
        if (size <= 1) return is_signed ? Opcode::SextB : Opcode::ZextB;
        if (size <= 2) return is_signed ? Opcode::SextH : Opcode::ZextH;
        if (size <= 4) return is_signed ? Opcode::SextW : Opcode::ZextW;
        return std::nullopt;
    }

    void normalize_register(Register reg, const semantics::object_type &type) {
        auto opcode = normalization_opcode(type);
        if (opcode.has_value()) emit(*opcode, {reg, reg});
    }

    bool conversion_is_noop(
        const semantics::object_type &from, const semantics::object_type &to
    ) const {
        if (is_integer(to) && type_size(to) < 8) {
            return is_integer(from) && type_size(from) == type_size(to)
                && is_signed_integer(from) == is_signed_integer(to);
        }
        return true;
    }

    Register coerce_operand(
        Register source,
        const semantics::object_type &from,
        const semantics::object_type &to
    ) {
        if (conversion_is_noop(from, to)) return source;
        auto opcode = normalization_opcode(to);
        if (!opcode.has_value()) return source;
        Register result = new_virtual();
        emit(*opcode, {result, source});
        return result;
    }

    Register define_converted(
        Register source,
        const semantics::object_type &from,
        const semantics::object_type &to
    ) {
        Register result = new_virtual();
        if (!conversion_is_noop(from, to)) {
            auto opcode = normalization_opcode(to);
            if (opcode.has_value()) {
                emit(*opcode, {result, source});
                return result;
            }
        }
        emit(Opcode::Mv, {result, source});
        return result;
    }

    Register materialize_object_address(const Object &object) {
        Register result = new_virtual();
        if (object.is_global) {
            emit(
                Opcode::La,
                {result,
                 Symbol(symbol_for_global(object), Symbol::Kind::GlobalObject)}
            );
        } else {
            emit(Opcode::Lea, {result, fp(), Operand(slot_for_object(object))});
        }
        return result;
    }

    Register load_object_scalar(const Object &object) {
        Register result = new_virtual();
        if (object.is_global) {
            Register address = new_virtual();
            emit(
                Opcode::La,
                {address,
                 Symbol(symbol_for_global(object), Symbol::Kind::GlobalObject)}
            );
            emit(load_opcode_for_type(object.type), {result, mem(address, 0)});
        } else {
            emit(
                load_opcode_for_type(object.type),
                {result, mem(fp(), slot_for_object(object))}
            );
        }
        return result;
    }

    void store_object_scalar(const Object &object, Register value) {
        if (object.is_global) {
            Register address = new_virtual();
            emit(
                Opcode::La,
                {address,
                 Symbol(symbol_for_global(object), Symbol::Kind::GlobalObject)}
            );
            emit(store_opcode_for_type(object.type), {value, mem(address, 0)});
        } else {
            emit(
                store_opcode_for_type(object.type),
                {value, mem(fp(), slot_for_object(object))}
            );
        }
    }

    uint64_t canonical_integer_constant(
        const semantics::object_type &type, uint64_t raw
    ) const {
        if (!is_integer(type)) return raw;
        size_t size = type_size(type);
        if (size >= 8) return raw;
        unsigned bits = (unsigned)(size * 8);
        uint64_t mask = (uint64_t(1) << bits) - 1;
        uint64_t value = raw & mask;
        if (is_signed_integer(type) && (value & (uint64_t(1) << (bits - 1))))
            value |= ~mask;
        return value;
    }

    Register materialize_constant(const hir::Constant &constant) {
        Register result = new_virtual();
        switch (constant.kind()) {
        case hir::Constant::Kind::Integer: {
            uint64_t value = canonical_integer_constant(
                constant.type, constant.as_integer()
            );
            emit(Opcode::Li, {result, Operand::immediate_from_bits(value)});
            return result;
        }
        case hir::Constant::Kind::String: {
            emit(
                Opcode::La,
                {result,
                 Symbol(
                     symbol_for_string(constant), Symbol::Kind::StringConstant
                 )}
            );
            return result;
        }
        case hir::Constant::Kind::GlobalAddress: {
            const Object *object = constant.global_object();
            if (object == nullptr)
                throw std::runtime_error(
                    "lir builder: null global address constant"
                );
            emit(
                Opcode::La,
                {result,
                 Symbol(symbol_for_global(*object), Symbol::Kind::GlobalObject)}
            );
            return result;
        }
        }
        return result;
    }

    Register materialize_aggregate_address(ValueId id) {
        const hir::Value &value = hir_.value(id);
        if (value.is_object())
            return materialize_object_address(value.as_object());

        if (value.is_temporary()) {
            auto reg_it = temp_regs_.find(id);
            if (reg_it != temp_regs_.end()) return reg_it->second;

            int64_t slot = slot_for_aggregate_temp(id);
            Register result = new_virtual();
            emit(Opcode::Lea, {result, fp(), Operand(slot)});
            return result;
        }

        throw std::runtime_error(
            "lir builder: value v" + std::to_string(id)
            + " cannot be used as an aggregate"
        );
    }

    Register materialize_value(ValueId id) {
        const hir::Value &value = hir_.value(id);

        if (value.is_object()) {
            const Object &object = value.as_object();
            if (is_aggregate(object.type))
                return materialize_object_address(object);
            return load_object_scalar(object);
        }

        if (value.is_constant())
            return materialize_constant(value.as_constant());

        if (value.is_function()) {
            Register result = new_virtual();
            emit(
                Opcode::La,
                {result,
                 Symbol(value.as_function().name, Symbol::Kind::Function)}
            );
            return result;
        }

        auto it = temp_regs_.find(id);
        if (it != temp_regs_.end()) return it->second;

        throw std::runtime_error(
            "lir builder: use of undefined HIR temporary v" + std::to_string(id)
        );
    }

    Register materialize_pointer_value(ValueId id) {
        const hir::Value &value = hir_.value(id);
        if (value.is_object()) {
            const Object &object = value.as_object();
            if (object.type.is_pointer(tb_)) return load_object_scalar(object);
            return materialize_object_address(object);
        }
        return materialize_value(id);
    }

    Register materialize_subscript_base(
        ValueId id, const semantics::object_type &base_type
    ) {
        const hir::Value &value = hir_.value(id);
        if (value.is_object()) {
            const Object &object = value.as_object();
            if (base_type.is_pointer(tb_)) return load_object_scalar(object);
            return materialize_object_address(object);
        }
        if (value.is_temporary() && is_aggregate(base_type))
            return materialize_aggregate_address(id);
        return materialize_value(id);
    }

    Register materialize_field_base(
        ValueId id, const semantics::object_type &base_type
    ) {
        const hir::Value &value = hir_.value(id);
        if (value.is_object()) {
            const Object &object = value.as_object();
            if (base_type.is_pointer(tb_)) return load_object_scalar(object);
            return materialize_object_address(object);
        }
        if (value.is_temporary() && is_aggregate(base_type))
            return materialize_aggregate_address(id);
        return materialize_value(id);
    }

    // ------------------------------------------------------------------
    // Scale helper for pointer/element arithmetic
    // ------------------------------------------------------------------

    Register scale_index(Register index, size_t scale) {
        if (scale <= 1) return index;

        size_t remaining = scale;
        size_t shift = 0;
        while (remaining > 1 && (remaining & 1) == 0) {
            remaining >>= 1;
            ++shift;
        }

        if (remaining == 1 && shift < 64) {
            Register result = new_virtual();
            emit(Opcode::Slli, {result, index, Operand((int64_t)shift)});
            return result;
        }

        Register scale_reg = new_virtual();
        emit(
            Opcode::Li,
            {scale_reg, Operand::immediate_from_bits((uint64_t)scale)}
        );
        Register result = new_virtual();
        emit(Opcode::Mul, {result, index, scale_reg});
        return result;
    }

    // ------------------------------------------------------------------
    // Operation lowering
    // ------------------------------------------------------------------

    Register lower_ptr_to(ValueId source) {
        const hir::Value &value = hir_.value(source);

        if (value.is_object())
            return materialize_object_address(value.as_object());

        if (value.is_function()) {
            Register result = new_virtual();
            emit(
                Opcode::La,
                {result,
                 Symbol(value.as_function().name, Symbol::Kind::Function)}
            );
            return result;
        }

        Register operand;
        if (value.is_temporary() && is_aggregate(value_type(source)))
            operand = materialize_aggregate_address(source);
        else operand = materialize_value(source);
        Register result = new_virtual();
        emit(Opcode::Mv, {result, operand});
        return result;
    }

    Register lower_ptr_to_elem(const HirInstruction &ins) {
        ValueId base_id = ins.base();
        ValueId index_id = ins.index();
        semantics::object_type base_type = value_type(base_id);
        semantics::object_type result_type = value_type(ins.result_id());
        if (!result_type.is_pointer(tb_))
            throw std::runtime_error(
                "lir builder: ptrToElm result is not a pointer"
            );

        semantics::object_type element_type = result_type.pointee_type(tb_);
        size_t scale = type_size(element_type);

        Register base = materialize_subscript_base(base_id, base_type);
        Register index = materialize_value(index_id);
        Register scaled = scale_index(index, scale);
        Register result = new_virtual();
        emit(Opcode::Add, {result, base, scaled});
        return result;
    }

    Register lower_ptr_to_fld(const HirInstruction &ins) {
        ValueId base_id = ins.base();
        uint32_t field = ins.field_index();
        semantics::object_type base_type = value_type(base_id);

        semantics::object_type struct_type = base_type;
        if (base_type.is_pointer(tb_))
            struct_type = base_type.pointee_type(tb_);
        if (!struct_type.is_struct(tb_))
            throw std::runtime_error(
                "lir builder: ptrToFld base is not a structure"
            );

        size_t offset = struct_type.field_offset(tb_, field);
        Register base = materialize_field_base(base_id, base_type);
        Register result = new_virtual();
        emit(Opcode::Lea, {result, base, Operand((int64_t)offset)});
        return result;
    }

    std::optional<Register> lower_load(const HirInstruction &ins) {
        ValueId pointer_id = ins.pointer();
        ValueId result_id = ins.result_id();
        semantics::object_type loaded_type = value_type(result_id);
        Register pointer = materialize_pointer_value(pointer_id);

        if (loaded_type.is_function(tb_)) {
            Register result = new_virtual();
            emit(Opcode::Mv, {result, pointer});
            return result;
        }

        if (is_aggregate(loaded_type)) {
            int64_t slot = slot_for_aggregate_temp(result_id);
            Register address = new_virtual();
            emit(Opcode::Lea, {address, fp(), Operand(slot)});
            emit(
                Opcode::Memcopy,
                {address, pointer, Operand((int64_t)type_size(loaded_type))}
            );
            return address;
        }

        Register result = new_virtual();
        emit(load_opcode_for_type(loaded_type), {result, mem(pointer, 0)});
        return result;
    }

    void lower_store(const HirInstruction &ins) {
        ValueId pointer_id = ins.pointer();
        ValueId value_id = ins.stored_value();
        semantics::object_type pointer_type = value_type(pointer_id);

        semantics::object_type destination_type;
        if (pointer_type.is_pointer(tb_))
            destination_type = pointer_type.pointee_type(tb_);
        else if (pointer_type.is_array(tb_))
            destination_type = pointer_type.pointee_type(tb_);
        else destination_type = value_type(value_id);

        if (is_aggregate(destination_type)) {
            Register target = materialize_pointer_value(pointer_id);
            Register source = materialize_aggregate_address(value_id);
            emit(
                Opcode::Memcopy,
                {target, source, Operand((int64_t)type_size(destination_type))}
            );
            return;
        }

        Register target = materialize_pointer_value(pointer_id);
        Register value = materialize_value(value_id);
        emit(store_opcode_for_type(destination_type), {value, mem(target, 0)});
    }

    void lower_assign(const HirInstruction &ins) {
        ValueId destination_id = ins.destination();
        ValueId source_id = ins.source();
        semantics::object_type destination_type = value_type(destination_id);
        const hir::Value &destination = hir_.value(destination_id);

        if (destination.is_object()) {
            const Object &object = destination.as_object();
            if (is_aggregate(destination_type)) {
                Register target = materialize_object_address(object);
                Register source = materialize_aggregate_address(source_id);
                emit(
                    Opcode::Memcopy,
                    {target,
                     source,
                     Operand((int64_t)type_size(destination_type))}
                );
                return;
            }
            Register value = materialize_value(source_id);
            store_object_scalar(object, value);
            return;
        }

        if (is_aggregate(destination_type)) {
            Register target = materialize_aggregate_address(destination_id);
            Register source = materialize_aggregate_address(source_id);
            emit(
                Opcode::Memcopy,
                {target, source, Operand((int64_t)type_size(destination_type))}
            );
            return;
        }

        Register source = materialize_value(source_id);
        auto it = temp_regs_.find(destination_id);
        if (it == temp_regs_.end()) {
            Register target = new_virtual();
            temp_regs_.emplace(destination_id, target);
            emit(Opcode::Mv, {target, source});
        } else {
            emit(Opcode::Mv, {it->second, source});
        }
    }

    Register lower_binary(const HirInstruction &ins) {
        ValueId lhs_id = ins.lhs();
        ValueId rhs_id = ins.rhs();
        ValueId result_id = ins.result_id();
        semantics::object_type lhs_type = value_type(lhs_id);
        semantics::object_type rhs_type = value_type(rhs_id);
        semantics::object_type result_type = value_type(result_id);

        switch (ins.kind()) {
        case HK::Add:
        case HK::Sub: {
            bool lhs_pointer = is_pointer_like(lhs_type);
            bool rhs_pointer = is_pointer_like(rhs_type);
            if (lhs_pointer && is_integer(rhs_type)) {
                semantics::object_type pointee = result_type.pointee_type(tb_);
                size_t scale = type_size(pointee);
                Register pointer = materialize_pointer_value(lhs_id);
                Register index = materialize_value(rhs_id);
                index = scale_index(index, scale);
                Register result = new_virtual();
                emit(
                    ins.kind() == HK::Add ? Opcode::Add : Opcode::Sub,
                    {result, pointer, index}
                );
                return result;
            }
            if (ins.kind() == HK::Add && is_integer(lhs_type) && rhs_pointer) {
                semantics::object_type pointee = result_type.pointee_type(tb_);
                size_t scale = type_size(pointee);
                Register index = materialize_value(lhs_id);
                index = scale_index(index, scale);
                Register pointer = materialize_pointer_value(rhs_id);
                Register result = new_virtual();
                emit(Opcode::Add, {result, pointer, index});
                return result;
            }
        }
            [[fallthrough]];
        case HK::Mul:
        case HK::Div:
        case HK::Mod: {
            semantics::object_type common =
                common_arithmetic_type(lhs_type, rhs_type);
            Register left =
                coerce_operand(materialize_value(lhs_id), lhs_type, common);
            Register right =
                coerce_operand(materialize_value(rhs_id), rhs_type, common);
            bool is_signed = is_signed_integer(common);
            Opcode opcode = Opcode::Add;
            switch (ins.kind()) {
            case HK::Add: opcode = Opcode::Add; break;
            case HK::Sub: opcode = Opcode::Sub; break;
            case HK::Mul: opcode = Opcode::Mul; break;
            case HK::Div:
                opcode = is_signed ? Opcode::Div : Opcode::Divu;
                break;
            case HK::Mod:
                opcode = is_signed ? Opcode::Rem : Opcode::Remu;
                break;
            default: break;
            }
            Register result = new_virtual();
            emit(opcode, {result, left, right});
            normalize_register(result, result_type);
            return result;
        }
        case HK::And:
        case HK::Or:
        case HK::Xor: {
            semantics::object_type operation_type = lhs_type;
            Register left = coerce_operand(
                materialize_value(lhs_id), lhs_type, operation_type
            );
            Register right = coerce_operand(
                materialize_value(rhs_id), rhs_type, operation_type
            );
            Opcode opcode = Opcode::And;
            if (ins.kind() == HK::Or) opcode = Opcode::Or;
            else if (ins.kind() == HK::Xor) opcode = Opcode::Xor;
            Register result = new_virtual();
            emit(opcode, {result, left, right});
            normalize_register(result, result_type);
            return result;
        }
        case HK::LogicalAnd:
        case HK::LogicalOr: {
            Register left = materialize_value(lhs_id);
            Register right = materialize_value(rhs_id);
            Register left_bool = new_virtual();
            Register right_bool = new_virtual();
            emit(Opcode::Snez, {left_bool, left});
            emit(Opcode::Snez, {right_bool, right});
            Register result = new_virtual();
            emit(
                ins.kind() == HK::LogicalAnd ? Opcode::And : Opcode::Or,
                {result, left_bool, right_bool}
            );
            return result;
        }
        case HK::Shl:
        case HK::Shr: {
            Register value = materialize_value(lhs_id);
            Register amount = materialize_value(rhs_id);
            size_t width = type_size(lhs_type) * 8;
            bool value_signed = is_signed_integer(lhs_type);
            Label less_label = make_synthetic_label();
            Label end_label = make_synthetic_label();

            Register limit = new_virtual();
            emit(
                Opcode::Li,
                {limit, Operand::immediate_from_bits((uint64_t)width)}
            );
            emit(Opcode::Bltu, {amount, limit, less_label});

            Register result = new_virtual();
            if (!value_signed) {
                emit(Opcode::Li, {result, Operand(0)});
            } else {
                emit(Opcode::Sltz, {result, value});
                emit(Opcode::Neg, {result, result});
            }
            emit(Opcode::J, {end_label});

            bind_in_body(less_label);
            Opcode shift_opcode =
                ins.kind() == HK::Shl
                    ? Opcode::Sll
                    : (value_signed ? Opcode::Sra : Opcode::Srl);
            emit(shift_opcode, {result, value, amount});
            bind_in_body(end_label);
            normalize_register(result, lhs_type);
            return result;
        }
        default:
            throw std::runtime_error(
                "lir builder: invalid binary HIR instruction"
            );
        }
    }

    Register lower_unary(const HirInstruction &ins) {
        ValueId operand_id = ins.operand(0);
        ValueId result_id = ins.result_id();
        semantics::object_type result_type = value_type(result_id);
        Register operand = materialize_value(operand_id);

        if (ins.kind() == HK::LogicalNot) {
            Register result = new_virtual();
            emit(Opcode::Seqz, {result, operand});
            return result;
        }

        Register result = new_virtual();
        if (ins.kind() == HK::Neg) emit(Opcode::Neg, {result, operand});
        else emit(Opcode::Not, {result, operand});
        normalize_register(result, result_type);
        return result;
    }

    Register lower_compare(const HirInstruction &ins) {
        ValueId lhs_id = ins.lhs();
        ValueId rhs_id = ins.rhs();
        semantics::object_type lhs_type = value_type(lhs_id);
        semantics::object_type rhs_type = value_type(rhs_id);

        bool both_pointer =
            is_pointer_like(lhs_type) && is_pointer_like(rhs_type);
        semantics::object_type common =
            both_pointer ? pointer_result_type(lhs_type)
                         : common_arithmetic_type(lhs_type, rhs_type);

        Register left =
            coerce_operand(materialize_value(lhs_id), lhs_type, common);
        Register right =
            coerce_operand(materialize_value(rhs_id), rhs_type, common);

        bool is_signed = !both_pointer && is_signed_integer(common);
        Opcode less_opcode = is_signed ? Opcode::Slt : Opcode::Sltu;
        Register result = new_virtual();

        switch (ins.kind()) {
        case HK::Eq:
        case HK::Ne: {
            Register difference = new_virtual();
            emit(Opcode::Sub, {difference, left, right});
            emit(
                ins.kind() == HK::Eq ? Opcode::Seqz : Opcode::Snez,
                {result, difference}
            );
            break;
        }
        case HK::Lt: emit(less_opcode, {result, left, right}); break;
        case HK::Gt: emit(less_opcode, {result, right, left}); break;
        case HK::Le: {
            Register reversed = new_virtual();
            emit(less_opcode, {reversed, right, left});
            emit(Opcode::Seqz, {result, reversed});
            break;
        }
        case HK::Ge: {
            Register reversed = new_virtual();
            emit(less_opcode, {reversed, left, right});
            emit(Opcode::Seqz, {result, reversed});
            break;
        }
        default: break;
        }
        return result;
    }

    Register lower_cast(const HirInstruction &ins) {
        ValueId operand_id = ins.operand(0);
        semantics::object_type source_type = value_type(operand_id);
        semantics::object_type target_type = ins.cast_type();

        if (is_aggregate(source_type) || is_aggregate(target_type)) {
            Register source = is_aggregate(source_type)
                                ? materialize_aggregate_address(operand_id)
                                : materialize_value(operand_id);
            Register result = new_virtual();
            emit(Opcode::Mv, {result, source});
            return result;
        }

        Register source = materialize_value(operand_id);
        return define_converted(source, source_type, target_type);
    }

    Register lower_syscall(const HirInstruction &ins) {
        std::vector<Operand> operands;
        Register result = new_virtual();
        operands.emplace_back(result);

        std::span<const ValueId> args = ins.arguments();
        for (ValueId arg : args) {
            Register value = materialize_value(arg);
            operands.emplace_back(value);
        }

        if (args.size() > 4)
            max_outgoing_ = std::max(max_outgoing_, (args.size() - 4) * 8);

        emit_vector(Opcode::Syscall, std::move(operands));
        return result;
    }

    Register lower_call(const HirInstruction &ins) {
        ValueId callee_id = ins.callee();
        std::span<const ValueId> args = ins.arguments();
        semantics::object_type callee_type = value_type(callee_id);
        auto signature = function_signature_type(callee_type);
        if (!signature.has_value())
            throw std::runtime_error(
                "lir builder: call target is not a function"
            );

        const semantics::type_info &fn_info = tb_.get(signature->type_id);
        semantics::object_type return_type = fn_info.return_type;
        bool returns_aggregate = is_aggregate(return_type);
        bool has_result = ins.has_result();
        ValueId result_id = has_result ? ins.result_id() : hir::invalid_id;

        int64_t aggregate_result_slot = 0;
        if (returns_aggregate)
            aggregate_result_slot = slot_for_aggregate_temp(result_id);

        const hir::Value &callee_value = hir_.value(callee_id);
        std::optional<Register> indirect_target;
        if (!callee_value.is_function()) {
            indirect_target = callee_type.is_function(tb_)
                                ? materialize_value(callee_id)
                                : materialize_pointer_value(callee_id);
        }

        struct PendingScalar {
            bool in_register = false;
            int register_index = 0;
            size_t stack_offset = 0;
            Register value;
        };
        std::vector<PendingScalar> pending_scalars;
        pending_scalars.reserve(args.size());

        int next_register = returns_aggregate ? 1 : 0;
        size_t stack_cursor = 0;

        for (size_t i = 0; i < args.size(); ++i) {
            const semantics::object_type &parameter_type =
                fn_info.fields[i].type;
            ValueId argument_id = args[i];

            if (is_aggregate(parameter_type)) {
                size_t size = type_size(parameter_type);
                size_t offset = stack_cursor;
                stack_cursor += align_up(size, 8);

                Register source = materialize_aggregate_address(argument_id);
                Register target = new_virtual();
                emit(Opcode::Lea, {target, sp(), Operand((int64_t)offset)});
                emit(Opcode::Memcopy, {target, source, Operand((int64_t)size)});
            } else {
                semantics::object_type argument_type = value_type(argument_id);
                Register value = materialize_value(argument_id);
                value = coerce_operand(value, argument_type, parameter_type);

                PendingScalar pending;
                pending.value = value;
                if (next_register < 4) {
                    pending.in_register = true;
                    pending.register_index = next_register;
                    ++next_register;
                } else {
                    pending.stack_offset = stack_cursor;
                    stack_cursor += 8;
                }
                pending_scalars.push_back(pending);
            }
        }

        max_outgoing_ = std::max(max_outgoing_, stack_cursor);

        // Aggregate copies may expand to calls to builtin helpers, which are
        // allowed to clobber caller-saved physical argument registers.  Do
        // all memory copies and stack stores first, and put the final ABI
        // values into physical registers only immediately before the call.
        for (const PendingScalar &pending : pending_scalars) {
            if (!pending.in_register) {
                emit(
                    Opcode::Sd,
                    {pending.value, mem(sp(), (int64_t)pending.stack_offset)}
                );
            }
        }

        if (returns_aggregate) {
            emit(Opcode::Lea, {a0(), fp(), Operand(aggregate_result_slot)});
        }

        for (const PendingScalar &pending : pending_scalars) {
            if (pending.in_register) {
                emit(
                    Opcode::Mv,
                    {physical(argument_register(pending.register_index)),
                     pending.value}
                );
            }
        }

        if (callee_value.is_function()) {
            emit(
                Opcode::Call,
                {Symbol(
                    callee_value.as_function().name, Symbol::Kind::Function
                )}
            );
        } else {
            emit(Opcode::Callr, {*indirect_target});
        }

        if (!has_result || return_type.is_void(tb_)) return Register();

        if (returns_aggregate) return materialize_aggregate_address(result_id);

        Register result = new_virtual();
        emit(Opcode::Mv, {result, a0()});
        normalize_register(result, return_type);
        return result;
    }

    std::optional<Register> lower_return(const HirInstruction &ins) {
        std::optional<ValueId> value = ins.return_value();
        if (!value.has_value() || return_type_.is_void(tb_)) {
            emit(Opcode::J, {Label(".L_epilogue")});
            return std::nullopt;
        }

        if (return_aggregate_) {
            ValueId source_id = *value;
            Register source = materialize_aggregate_address(source_id);
            Register target = new_virtual();
            emit(Opcode::Ld, {target, mem(fp(), hidden_return_slot_)});
            emit(
                Opcode::Memcopy,
                {target, source, Operand((int64_t)type_size(return_type_))}
            );
            emit(Opcode::Mv, {a0(), target});
            emit(Opcode::J, {Label(".L_epilogue")});
            return std::nullopt;
        }

        ValueId source_id = *value;
        semantics::object_type source_type = value_type(source_id);
        Register source = materialize_value(source_id);
        source = coerce_operand(source, source_type, return_type_);
        emit(Opcode::Mv, {a0(), source});
        emit(Opcode::J, {Label(".L_epilogue")});
        return std::nullopt;
    }

    // Returns an invalid Register for instructions without a scalar result.
    Register lower_instruction(const HirInstruction &ins) {
        switch (ins.kind()) {
        case HK::PtrTo: return lower_ptr_to(ins.base());
        case HK::PtrToElm: return lower_ptr_to_elem(ins);
        case HK::PtrToFld: return lower_ptr_to_fld(ins);
        case HK::Load: {
            auto result = lower_load(ins);
            return result.has_value() ? *result : Register();
        }
        case HK::Store: lower_store(ins); return Register();
        case HK::Assign: lower_assign(ins); return Register();
        case HK::Add:
        case HK::Sub:
        case HK::Mul:
        case HK::Div:
        case HK::Mod:
        case HK::And:
        case HK::Or:
        case HK::Xor:
        case HK::Shl:
        case HK::Shr:
        case HK::LogicalAnd:
        case HK::LogicalOr: return lower_binary(ins);
        case HK::Neg:
        case HK::BitNot:
        case HK::LogicalNot: return lower_unary(ins);
        case HK::Eq:
        case HK::Ne:
        case HK::Lt:
        case HK::Le:
        case HK::Gt:
        case HK::Ge: return lower_compare(ins);
        case HK::Call: return lower_call(ins);
        case HK::Return: {
            lower_return(ins);
            return Register();
        }
        case HK::Syscall: return lower_syscall(ins);
        case HK::Cast: return lower_cast(ins);
        case HK::Label:
            bind_in_body(label_for_hir(ins.label_index()));
            return Register();
        case HK::Jump:
            emit(Opcode::J, {label_for_hir(ins.label_index())});
            return Register();
        case HK::Branch: {
            Register condition = materialize_value(ins.condition());
            emit(Opcode::Beqz, {condition, label_for_hir(ins.zero_label())});
            emit(Opcode::J, {label_for_hir(ins.nonzero_label())});
            return Register();
        }
        }
        throw std::runtime_error("lir builder: unsupported HIR instruction");
    }

    // ------------------------------------------------------------------
    // Prologue and epilogue
    // ------------------------------------------------------------------

    std::vector<Instruction> build_prologue(size_t frame_size) {
        std::vector<Instruction> out;

        append(out, Opcode::Mv, {t0(), fp()});
        append(out, Opcode::Mv, {fp(), sp()});
        append(out, Opcode::Lea, {sp(), sp(), Operand(-(int64_t)frame_size)});
        append(out, Opcode::Sd, {ra(), mem(fp(), -8)});
        append(out, Opcode::Sd, {t0(), mem(fp(), -16)});

        if (has_hidden_return_slot_) {
            append(out, Opcode::Sd, {a0(), mem(fp(), hidden_return_slot_)});
        }

        int next_register = return_aggregate_ ? 1 : 0;
        size_t incoming_cursor = 0;

        for (const Object *parameter : current_function_->parameters) {
            if (parameter == nullptr) continue;
            const semantics::object_type &type = parameter->type;
            int64_t local = slot_for_object(*parameter);

            if (is_aggregate(type)) {
                size_t size = type_size(type);
                int64_t incoming = (int64_t)incoming_cursor;
                incoming_cursor += align_up(size, 8);

                Register destination = new_virtual();
                append(out, Opcode::Lea, {destination, fp(), Operand(local)});
                Register source = new_virtual();
                append(out, Opcode::Lea, {source, fp(), Operand(incoming)});
                append(
                    out,
                    Opcode::Memcopy,
                    {destination, source, Operand((int64_t)size)}
                );
            } else if (next_register < 4) {
                Register::Physical reg = argument_register(next_register++);
                append(
                    out,
                    store_opcode_for_type(type),
                    {physical(reg), mem(fp(), local)}
                );
            } else {
                int64_t incoming = (int64_t)incoming_cursor;
                incoming_cursor += 8;
                Register value = new_virtual();
                append(out, Opcode::Ld, {value, mem(fp(), incoming)});
                append(
                    out, store_opcode_for_type(type), {value, mem(fp(), local)}
                );
            }
        }

        return out;
    }

    std::vector<Instruction> build_epilogue() {
        std::vector<Instruction> out;
        append(out, Opcode::Ld, {ra(), mem(fp(), -8)});
        append(out, Opcode::Ld, {t0(), mem(fp(), -16)});
        append(out, Opcode::Mv, {sp(), fp()});
        append(out, Opcode::Mv, {fp(), t0()});
        append(out, Opcode::Ret, {});
        return out;
    }

    void build_function(const hir::Function &function) {
        current_function_ = &function;
        return_type_ = tb_.get(function.type.type_id).return_type;
        return_aggregate_ = is_aggregate(return_type_);

        hidden_return_slot_ = 0;
        has_hidden_return_slot_ = false;
        object_slots_.clear();
        aggregate_slots_.clear();
        temp_regs_.clear();
        hir_labels_.clear();
        body_.clear();
        body_labels_.clear();
        cursor_ = -16;
        max_outgoing_ = 0;
        next_synthetic_label_ = 0;

        if (return_aggregate_) {
            hidden_return_slot_ = allocate_slot(8, 8);
            has_hidden_return_slot_ = true;
        }

        for (const Object *parameter : function.parameters) {
            if (parameter == nullptr) continue;
            if (object_slots_.find(parameter) != object_slots_.end()) continue;
            int64_t slot = allocate_slot(
                type_size(parameter->type), type_alignment(parameter->type)
            );
            object_slots_.emplace(parameter, slot);
        }

        for (const HirInstruction &ins : function.instructions) {
            Register result = lower_instruction(ins);
            if (ins.has_result() && result.valid()) {
                temp_regs_[ins.result_id()] = result;
            }
        }

        size_t used = (size_t)(-cursor_);
        size_t frame_size = align_up(used + max_outgoing_, 16);
        if (frame_size < 16) frame_size = 16;

        std::vector<Instruction> prologue = build_prologue(frame_size);
        std::vector<Instruction> epilogue = build_epilogue();

        Function *lir_function = unit_->add_function(function.name);
        for (const Instruction &ins : prologue) lir_function->emit(ins);

        std::map<size_t, std::vector<Label>> labels_at;
        for (const auto &[label, position] : body_labels_)
            labels_at[position].push_back(label);

        for (size_t i = 0; i < body_.size(); ++i) {
            auto it = labels_at.find(i);
            if (it != labels_at.end()) {
                for (const Label &label : it->second)
                    lir_function->bind_label(label);
            }
            lir_function->emit(body_[i]);
        }

        auto end_it = labels_at.find(body_.size());
        if (end_it != labels_at.end()) {
            for (const Label &label : end_it->second)
                lir_function->bind_label(label);
        }

        Label epilogue_label(".L_epilogue");
        if (body_.empty() || body_.back().opcode() != Opcode::J)
            lir_function->emit(Opcode::J, {epilogue_label});
        lir_function->bind_label(epilogue_label);
        for (const Instruction &ins : epilogue) lir_function->emit(ins);
    }
};

} // namespace

std::unique_ptr<TranslationUnit>
build_lir(const hir::TranslationUnit &hir, const semantics::TypeTable &types) {
    LirBuilder builder(hir, types);
    return builder.build();
}

} // namespace lir
