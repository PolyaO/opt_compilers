#include "lir/builder.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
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
#include "lir/instruction.hpp"
#include "lir/lir.hpp"
#include "semantics/type_info.hpp"

namespace lir {

namespace {

using HK = hir::Instruction::Kind;
using HirInstruction = hir::Instruction;
using LirInstruction = lir::Instruction;
using hir::Object;
using hir::ValueId;

size_t align_up(size_t value, size_t alignment) {
    if (alignment <= 1) return value;

    size_t rem = value % alignment;
    return rem == 0 ? value : value + (alignment - rem);
}

PhysicalRegister argument_register(int index) {
    switch (index) {
    case 0: return PhysicalRegister::A0;
    case 1: return PhysicalRegister::A1;
    case 2: return PhysicalRegister::A2;
    default: return PhysicalRegister::A3;
    }
}

class LirBuilder {
  public:
    LirBuilder(
        const hir::TranslationUnit &hir, const semantics::TypeTable &types
    ) : hir_(hir), tb_(types), unit_(std::make_unique<TranslationUnit>()) {}

    std::unique_ptr<TranslationUnit> build() {
        build_data_and_symbols();

        unit_->functions.reserve(hir_.functions.size());
        for (const hir::Function &function : hir_.functions) {
            unit_->functions.push_back(build_function(function));
        }
        return std::move(unit_);
    }

  private:
    struct FrameState {
        std::unordered_map<const Object *, int64_t> object_slots;
        std::unordered_map<ValueId, int64_t> aggregate_slots;
        std::unordered_map<ValueId, Register> temp_regs;
        std::vector<LirInstruction> body;
        int64_t cursor = -16; // fp - 8: ra, fp - 16: old fp
        uint64_t frame_size = 0;
        size_t max_outgoing = 0;
        uint32_t next_virtual = 0;
        uint32_t next_label = 0;
        uint32_t epilogue_label = 0;
        int64_t hidden_return_slot = 0;
        bool has_hidden_return_slot = false;
        bool return_aggregate = false;
        semantics::object_type return_type;
    };

    const hir::TranslationUnit &hir_;
    const semantics::TypeTable &tb_;
    std::unique_ptr<TranslationUnit> unit_;

    std::unordered_map<const hir::Constant *, std::string> string_symbols_;
    std::unordered_map<const Object *, std::string> global_symbols_;
    FrameState frame_;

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
        if (type.is_function(tb_)) return sizeof(void *);
        size_t size = type.size_of(tb_);
        return size == 0 ? 1 : size;
    }

    size_t type_alignment(const semantics::object_type &type) const {
        size_t alignment = type.align_of(tb_);
        return alignment == 0 ? 1 : alignment;
    }

    const semantics::object_type &type_of(ValueId id) const {
        const hir::Value &value = hir_.value(id);
        if (value.is_object()) return value.as_object().type;
        if (value.is_constant()) return value.as_constant().type;
        if (value.is_function()) return value.as_function().type;
        if (value.is_temporary()) return value.as_temporary_object().type;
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

    // ------------------------------------------------------------------
    // Global data and symbol table
    // ------------------------------------------------------------------

    std::string symbol_for_global(const Object &object) const {
        auto it = global_symbols_.find(&object);
        if (it != global_symbols_.end()) return it->second;
        return object.name;
    }

    void build_data_and_symbols() {
        size_t unnamed_globals = 0;
        for (const Object &object : hir_.objects) {
            if (!object.is_global) continue;
            std::string name = object.name;
            if (name.empty()) {
                name = ".global" + std::to_string(unnamed_globals);
                ++unnamed_globals;
            }
            global_symbols_.emplace(&object, name);
            GlobalObject global;
            global.name = name;
            global.size = object.type.size_of(tb_);
            global.alignment = type_alignment(object.type);
            unit_->globals.push_back(std::move(global));
        }

        size_t string_index = 0;
        for (const hir::Constant &constant : hir_.constants) {
            if (!constant.is_string()) continue;
            std::string symbol = ".str" + std::to_string(string_index++);
            const std::string &value = constant.as_string();
            string_symbols_.emplace(&constant, symbol);
            StringConstant string_constant;
            string_constant.symbol = symbol;
            string_constant.value = value;
            string_constant.size = value.size() + 1; // trailing NUL
            string_constant.alignment = 1;
            unit_->strings.push_back(std::move(string_constant));
        }

        for (const hir::Function &function : hir_.functions) {
            unit_->symbols.push_back(
                {function.name, SymbolEntry::Kind::Function}
            );
        }
        for (const GlobalObject &global : unit_->globals) {
            unit_->symbols.push_back(
                {global.name, SymbolEntry::Kind::GlobalObject}
            );
        }
        for (const StringConstant &string : unit_->strings) {
            unit_->symbols.push_back(
                {string.symbol, SymbolEntry::Kind::StringConstant}
            );
        }
    }

    // ------------------------------------------------------------------
    // Frame layout and virtual helpers
    // ------------------------------------------------------------------

    Register new_virtual() {
        return Register::virtual_register(frame_.next_virtual++);
    }

    uint32_t new_label() { return frame_.next_label++; }

    void emit(Opcode opcode, std::initializer_list<Operand> operands) {
        frame_.body.emplace_back(opcode, operands);
    }

    void emit_vector(Opcode opcode, std::vector<Operand> operands) {
        frame_.body.emplace_back(opcode, std::move(operands));
    }

    int64_t allocate_slot(size_t size, size_t alignment) {
        if (size == 0) size = 1;
        if (alignment == 0) alignment = 1;
        int64_t offset = frame_.cursor - static_cast<int64_t>(size);
        int64_t a = static_cast<int64_t>(alignment);
        int64_t rem = offset % a;
        if (rem != 0) offset -= (rem > 0 ? rem : a + rem);
        frame_.cursor = offset;
        return offset;
    }

    int64_t object_slot(const Object &object) const {
        auto it = frame_.object_slots.find(&object);
        if (it == frame_.object_slots.end())
            throw std::runtime_error(
                "lir builder: local object has no stack slot"
            );
        return it->second;
    }

    int64_t aggregate_temp_slot(ValueId id) const {
        auto it = frame_.aggregate_slots.find(id);
        if (it == frame_.aggregate_slots.end())
            throw std::runtime_error(
                "lir builder: aggregate temporary has no stack slot"
            );
        return it->second;
    }

    static bool has_value_operand(const HirInstruction &ins) {
        return ins.kind() != HK::Label && ins.kind() != HK::Jump;
    }

    template <typename Fn>
    void for_each_value_operand(const HirInstruction &ins, Fn &&fn) const {
        switch (ins.kind()) {
        case HK::Label:
        case HK::Jump: return;
        case HK::Branch: fn(ins.condition()); return;
        default:
            for (ValueId operand : ins.operands()) fn(operand);
            return;
        }
    }

    void prepare_frame(const hir::Function &function) {
        frame_ = FrameState{};
        const semantics::type_info &fn_info = tb_.get(function.type.type_id);
        frame_.return_type = fn_info.return_type;
        frame_.return_aggregate = is_aggregate(frame_.return_type);

        if (frame_.return_aggregate) {
            frame_.hidden_return_slot = allocate_slot(8, 8);
            frame_.has_hidden_return_slot = true;
        }

        for (const Object *parameter : function.parameters) {
            if (parameter == nullptr) continue;
            if (frame_.object_slots.find(parameter)
                != frame_.object_slots.end())
                continue;
            frame_.object_slots[parameter] = allocate_slot(
                type_size(parameter->type), type_alignment(parameter->type)
            );
        }

        for (const HirInstruction &ins : function.instructions) {
            if (!has_value_operand(ins)) continue;
            for_each_value_operand(ins, [&](ValueId id) {
                const hir::Value &value = hir_.value(id);
                if (!value.is_object()) return;
                const Object *object = value.object_pointer();
                if (object->is_global) return;
                if (frame_.object_slots.find(object)
                    != frame_.object_slots.end())
                    return;
                frame_.object_slots[object] = allocate_slot(
                    type_size(object->type), type_alignment(object->type)
                );
            });

            if (ins.has_result()) {
                ValueId result = ins.result_id();
                const semantics::object_type &result_type = type_of(result);
                if (is_aggregate(result_type)
                    && frame_.aggregate_slots.find(result)
                           == frame_.aggregate_slots.end()) {
                    frame_.aggregate_slots[result] = allocate_slot(
                        type_size(result_type), type_alignment(result_type)
                    );
                }
            }
        }

        uint32_t max_label = 0;
        bool any_label = false;
        for (const HirInstruction &ins : function.instructions) {
            auto note = [&](uint32_t label) {
                any_label = true;
                max_label = std::max(max_label, label);
            };
            switch (ins.kind()) {
            case HK::Label:
            case HK::Jump: note(ins.label_index()); break;
            case HK::Branch:
                note(ins.zero_label());
                note(ins.nonzero_label());
                break;
            default: break;
            }
        }
        frame_.next_label = any_label ? max_label + 1 : 0;
        frame_.epilogue_label = new_label();
    }

    // ------------------------------------------------------------------
    // Scalar load/store and conversion helpers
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
        if (auto opcode = normalization_opcode(type)) emit(*opcode, {reg, reg});
    }

    bool conversion_is_noop(
        const semantics::object_type &from, const semantics::object_type &to
    ) const {
        if (is_integer(to) && type_size(to) < 8) {
            return is_integer(from) && type_size(from) == type_size(to)
                && is_signed_integer(from) == is_signed_integer(to);
        }
        // 64-bit integers and pointers are represented with the same bit
        // pattern; extending/narrowing to them does not change bits.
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
            if (auto opcode = normalization_opcode(to)) {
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
            emit(Opcode::La, {result, Symbol{symbol_for_global(object)}});
        } else {
            emit(
                Opcode::Lea,
                {result,
                 Register::physical(PhysicalRegister::Fp),
                 Immediate::from_signed(object_slot(object))}
            );
        }
        return result;
    }

    Register load_object_scalar(const Object &object) {
        Register result = new_virtual();
        if (object.is_global) {
            Register address = new_virtual();
            emit(Opcode::La, {address, Symbol{symbol_for_global(object)}});
            emit(
                load_opcode_for_type(object.type),
                {result, MemoryOperand{address, 0}}
            );
        } else {
            emit(
                load_opcode_for_type(object.type),
                {result,
                 MemoryOperand{
                     Register::physical(PhysicalRegister::Fp),
                     object_slot(object)
                 }}
            );
        }
        return result;
    }

    void store_object_scalar(const Object &object, Register value) {
        if (object.is_global) {
            Register address = new_virtual();
            emit(Opcode::La, {address, Symbol{symbol_for_global(object)}});
            emit(
                store_opcode_for_type(object.type),
                {value, MemoryOperand{address, 0}}
            );
        } else {
            emit(
                store_opcode_for_type(object.type),
                {value,
                 MemoryOperand{
                     Register::physical(PhysicalRegister::Fp),
                     object_slot(object)
                 }}
            );
        }
    }

    uint64_t canonical_integer_constant(
        const semantics::object_type &type, uint64_t raw
    ) const {
        if (!is_integer(type)) return raw;
        size_t size = type_size(type);
        if (size >= 8) return raw;
        unsigned bits = static_cast<unsigned>(size * 8);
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
            emit(Opcode::Li, {result, Immediate::from_unsigned(value)});
            return result;
        }
        case hir::Constant::Kind::String: {
            auto it = string_symbols_.find(&constant);
            if (it == string_symbols_.end())
                throw std::runtime_error(
                    "lir builder: string constant was not registered"
                );
            emit(Opcode::La, {result, Symbol{it->second}});
            return result;
        }
        case hir::Constant::Kind::GlobalAddress: {
            const Object *object = constant.global_object();
            if (object == nullptr)
                throw std::runtime_error(
                    "lir builder: null global address constant"
                );
            emit(Opcode::La, {result, Symbol{symbol_for_global(*object)}});
            return result;
        }
        }
        return result;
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
            emit(Opcode::La, {result, Symbol{value.as_function().name}});
            return result;
        }
        auto it = frame_.temp_regs.find(id);
        if (it != frame_.temp_regs.end()) return it->second;
        throw std::runtime_error(
            "lir builder: use of undefined HIR temporary v" + std::to_string(id)
        );
    }

    Register materialize_pointer_value(ValueId id) {
        const hir::Value &value = hir_.value(id);
        if (value.is_object()) {
            const Object &object = value.as_object();
            if (object.type.is_pointer(tb_)) return load_object_scalar(object);
            if (object.type.is_array(tb_))
                return materialize_object_address(object);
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
            if (base_type.is_array(tb_))
                return materialize_object_address(object);
            if (base_type.is_pointer(tb_)) return load_object_scalar(object);
            return materialize_object_address(object);
        }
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
        return materialize_value(id);
    }

    Register materialize_aggregate_address(ValueId id) {
        const hir::Value &value = hir_.value(id);
        if (value.is_object()) {
            const Object &object = value.as_object();
            return materialize_object_address(object);
        }
        if (value.is_temporary()) {
            auto it = frame_.temp_regs.find(id);
            if (it != frame_.temp_regs.end()) return it->second;
            auto slot = frame_.aggregate_slots.find(id);
            if (slot != frame_.aggregate_slots.end()) {
                Register address = new_virtual();
                emit(
                    Opcode::Lea,
                    {address,
                     Register::physical(PhysicalRegister::Fp),
                     Immediate::from_signed(slot->second)}
                );
                return address;
            }
        }
        throw std::runtime_error(
            "lir builder: value v" + std::to_string(id)
            + " cannot be used as an aggregate"
        );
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
            emit(Opcode::La, {result, Symbol{value.as_function().name}});
            return result;
        }
        Register operand = materialize_value(source);
        Register result = new_virtual();
        emit(Opcode::Mv, {result, operand});
        return result;
    }

    Register lower_ptr_to_elem(const HirInstruction &ins) {
        ValueId base_id = ins.base();
        ValueId index_id = ins.index();
        ValueId result_id = ins.result_id();
        const semantics::object_type &base_type = type_of(base_id);
        const semantics::object_type &result_type = type_of(result_id);

        if (!result_type.is_pointer(tb_))
            throw std::runtime_error(
                "lir builder: ptrToElm result is not a pointer"
            );
        semantics::object_type element_type = result_type.pointee_type(tb_);
        size_t scale = type_size(element_type);

        Register base = materialize_subscript_base(base_id, base_type);
        Register index = materialize_value(index_id);
        Register result = new_virtual();
        emit(
            Opcode::Lelem,
            {result, base, index, Immediate::from_unsigned(scale)}
        );
        return result;
    }

    Register lower_ptr_to_fld(const HirInstruction &ins) {
        ValueId base_id = ins.base();
        uint32_t field = ins.field_index();
        const semantics::object_type &base_type = type_of(base_id);

        semantics::object_type struct_type = base_type;
        if (base_type.is_pointer(tb_))
            struct_type = base_type.pointee_type(tb_);

        size_t offset = 0;
        if (struct_type.is_struct(tb_))
            offset = struct_type.field_offset(tb_, field);

        Register base = materialize_field_base(base_id, base_type);
        Register result = new_virtual();
        emit(Opcode::Lea, {result, base, Immediate::from_unsigned(offset)});
        return result;
    }

    std::optional<Register> lower_load(const HirInstruction &ins) {
        ValueId pointer_id = ins.pointer();
        ValueId result_id = ins.result_id();
        const semantics::object_type &loaded_type = type_of(result_id);
        Register pointer = materialize_pointer_value(pointer_id);

        if (loaded_type.is_function(tb_)) {
            // Dereferencing a pointer to a function yields the function
            // address itself; there is no memory access to the code area.
            Register result = new_virtual();
            emit(Opcode::Mv, {result, pointer});
            return result;
        }

        if (is_aggregate(loaded_type)) {
            int64_t slot = aggregate_temp_slot(result_id);
            Register address = new_virtual();
            emit(
                Opcode::Lea,
                {address,
                 Register::physical(PhysicalRegister::Fp),
                 Immediate::from_signed(slot)}
            );
            emit(
                Opcode::Copy,
                {address,
                 pointer,
                 Immediate::from_unsigned(type_size(loaded_type))}
            );
            return address;
        }

        Register result = new_virtual();
        emit(
            load_opcode_for_type(loaded_type),
            {result, MemoryOperand{pointer, 0}}
        );
        return result;
    }

    void lower_store(const HirInstruction &ins) {
        ValueId pointer_id = ins.pointer();
        ValueId value_id = ins.stored_value();
        const semantics::object_type &pointer_type = type_of(pointer_id);

        semantics::object_type destination_type;
        if (pointer_type.is_pointer(tb_)) {
            destination_type = pointer_type.pointee_type(tb_);
        } else if (pointer_type.is_array(tb_)) {
            destination_type = pointer_type.pointee_type(tb_);
        } else {
            destination_type = type_of(value_id);
        }

        if (is_aggregate(destination_type)) {
            Register target = materialize_pointer_value(pointer_id);
            Register source = materialize_aggregate_address(value_id);
            emit(
                Opcode::Copy,
                {target,
                 source,
                 Immediate::from_unsigned(type_size(destination_type))}
            );
            return;
        }

        Register target = materialize_pointer_value(pointer_id);
        Register value = materialize_value(value_id);
        emit(
            store_opcode_for_type(destination_type),
            {value, MemoryOperand{target, 0}}
        );
    }

    void lower_assign(const HirInstruction &ins) {
        ValueId destination_id = ins.destination();
        ValueId source_id = ins.source();
        const semantics::object_type &destination_type =
            type_of(destination_id);
        const hir::Value &destination = hir_.value(destination_id);

        if (destination.is_object()) {
            const Object &object = destination.as_object();
            if (is_aggregate(destination_type)) {
                Register target = materialize_object_address(object);
                Register source = materialize_aggregate_address(source_id);
                emit(
                    Opcode::Copy,
                    {target,
                     source,
                     Immediate::from_unsigned(type_size(destination_type))}
                );
                return;
            }
            Register value = materialize_value(source_id);
            store_object_scalar(object, value);
            return;
        }

        if (is_aggregate(destination_type)) {
            auto slot = frame_.aggregate_slots.find(destination_id);
            if (slot == frame_.aggregate_slots.end())
                throw std::runtime_error(
                    "lir builder: aggregate assign target has no slot"
                );
            Register target = new_virtual();
            emit(
                Opcode::Lea,
                {target,
                 Register::physical(PhysicalRegister::Fp),
                 Immediate::from_signed(slot->second)}
            );
            Register source = materialize_aggregate_address(source_id);
            emit(
                Opcode::Copy,
                {target,
                 source,
                 Immediate::from_unsigned(type_size(destination_type))}
            );
            return;
        }

        Register source = materialize_value(source_id);
        auto it = frame_.temp_regs.find(destination_id);
        if (it == frame_.temp_regs.end()) {
            Register target = new_virtual();
            frame_.temp_regs[destination_id] = target;
            emit(Opcode::Mv, {target, source});
        } else {
            emit(Opcode::Mv, {it->second, source});
        }
    }

    Register lower_binary(const HirInstruction &ins) {
        ValueId lhs_id = ins.lhs();
        ValueId rhs_id = ins.rhs();
        ValueId result_id = ins.result_id();
        const semantics::object_type &lhs_type = type_of(lhs_id);
        const semantics::object_type &rhs_type = type_of(rhs_id);
        const semantics::object_type &result_type = type_of(result_id);

        switch (ins.kind()) {
        case HK::Add:
        case HK::Sub:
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
            Opcode opcode =
                ins.kind() == HK::And
                    ? Opcode::And
                    : (ins.kind() == HK::Or ? Opcode::Or : Opcode::Xor);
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
            uint32_t less_label = new_label();
            uint32_t end_label = new_label();

            Register limit = new_virtual();
            emit(Opcode::Li, {limit, Immediate::from_unsigned(width)});
            emit(Opcode::Bltu, {amount, limit, Label{less_label}});

            Register result = new_virtual();
            if (!value_signed) {
                emit(Opcode::Li, {result, Immediate::from_unsigned(0)});
            } else {
                emit(Opcode::Sltz, {result, value});
                emit(Opcode::Neg, {result, result});
            }
            emit(Opcode::J, {Label{end_label}});

            emit(Opcode::Label, {Label{less_label}});
            Opcode shift_opcode =
                ins.kind() == HK::Shl
                    ? Opcode::Sll
                    : (value_signed ? Opcode::Sra : Opcode::Srl);
            emit(shift_opcode, {result, value, amount});
            emit(Opcode::Label, {Label{end_label}});
            normalize_register(result, lhs_type);
            return result;
        }
        default:
            throw std::runtime_error("lir builder: invalid binary operation");
        }
    }

    Register lower_unary(const HirInstruction &ins) {
        ValueId operand_id = ins.operands().front();
        ValueId result_id = ins.result_id();
        const semantics::object_type &operand_type = type_of(operand_id);
        const semantics::object_type &result_type = type_of(result_id);
        Register operand = materialize_value(operand_id);

        if (ins.kind() == HK::LogicalNot) {
            Register result = new_virtual();
            emit(Opcode::Seqz, {result, operand});
            return result;
        }

        Register result = new_virtual();
        if (ins.kind() == HK::Neg) emit(Opcode::Neg, {result, operand});
        else emit(Opcode::Not, {result, operand});
        (void)operand_type;
        normalize_register(result, result_type);
        return result;
    }

    Register lower_compare(const HirInstruction &ins) {
        ValueId lhs_id = ins.lhs();
        ValueId rhs_id = ins.rhs();
        const semantics::object_type &lhs_type = type_of(lhs_id);
        const semantics::object_type &rhs_type = type_of(rhs_id);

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
        default: throw std::runtime_error("lir builder: invalid comparison");
        }
        return result;
    }

    Register lower_cast(const HirInstruction &ins) {
        ValueId operand_id = ins.operands().front();
        const semantics::object_type &source_type = type_of(operand_id);
        const semantics::object_type target_type = ins.cast_type();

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

    std::optional<Register> lower_syscall(const HirInstruction &ins) {
        std::vector<Operand> operands;
        Register result = new_virtual();
        operands.emplace_back(result);

        std::span<const ValueId> args = ins.arguments();
        for (ValueId arg : args) {
            Register value = materialize_value(arg);
            operands.emplace_back(value);
        }

        if (args.size() > 4)
            frame_.max_outgoing =
                std::max(frame_.max_outgoing, (args.size() - 4) * 8);

        emit_vector(Opcode::Syscall, std::move(operands));
        return result;
    }

    std::optional<Register> lower_call(const HirInstruction &ins) {
        ValueId callee_id = ins.callee();
        std::span<const ValueId> args = ins.arguments();
        const semantics::object_type &callee_type = type_of(callee_id);
        auto signature = function_signature_type(callee_type);
        if (!signature.has_value())
            throw std::runtime_error(
                "lir builder: call target is not a function"
            );

        const semantics::type_info &fn_info = tb_.get(signature->type_id);
        const semantics::object_type &return_type = fn_info.return_type;
        bool returns_aggregate = is_aggregate(return_type);
        bool has_result = ins.has_result();
        ValueId result_id = has_result ? ins.result_id() : hir::invalid_id;

        if (returns_aggregate) {
            int64_t slot = aggregate_temp_slot(result_id);
            Register hidden_pointer = new_virtual();
            emit(
                Opcode::Lea,
                {hidden_pointer,
                 Register::physical(PhysicalRegister::Fp),
                 Immediate::from_signed(slot)}
            );
            emit(
                Opcode::Mv,
                {Register::physical(PhysicalRegister::A0), hidden_pointer}
            );
        }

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
                emit(
                    Opcode::Lea,
                    {target,
                     Register::physical(PhysicalRegister::Sp),
                     Immediate::from_unsigned(offset)}
                );
                emit(
                    Opcode::Copy,
                    {target, source, Immediate::from_unsigned(size)}
                );
            } else {
                const semantics::object_type &argument_type =
                    type_of(argument_id);
                Register value = materialize_value(argument_id);
                value = coerce_operand(value, argument_type, parameter_type);
                if (next_register < 4) {
                    emit(
                        Opcode::Mv,
                        {Register::physical(argument_register(next_register)),
                         value}
                    );
                    ++next_register;
                } else {
                    size_t offset = stack_cursor;
                    stack_cursor += 8;
                    emit(
                        Opcode::Sd,
                        {value,
                         MemoryOperand{
                             Register::physical(PhysicalRegister::Sp),
                             static_cast<int64_t>(offset)
                         }}
                    );
                }
            }
        }
        frame_.max_outgoing = std::max(frame_.max_outgoing, stack_cursor);

        const hir::Value &callee_value = hir_.value(callee_id);
        if (callee_value.is_function()) {
            emit(Opcode::Call, {Symbol{callee_value.as_function().name}});
        } else {
            Register target;
            if (callee_type.is_function(tb_))
                target = materialize_value(callee_id);
            else target = materialize_pointer_value(callee_id);
            emit(Opcode::Callr, {target});
        }

        if (!has_result || return_type.is_void(tb_)) return std::nullopt;

        Register result = new_virtual();
        emit(Opcode::Mv, {result, Register::physical(PhysicalRegister::A0)});
        if (!returns_aggregate) normalize_register(result, return_type);
        return result;
    }

    std::optional<Register> lower_return(const HirInstruction &ins) {
        std::optional<ValueId> value = ins.return_value();
        if (!value.has_value() || frame_.return_type.is_void(tb_)) {
            emit(Opcode::J, {Label{frame_.epilogue_label}});
            return std::nullopt;
        }

        if (frame_.return_aggregate) {
            ValueId source_id = *value;
            Register source = materialize_aggregate_address(source_id);
            Register target = new_virtual();
            emit(
                Opcode::Ld,
                {target,
                 MemoryOperand{
                     Register::physical(PhysicalRegister::Fp),
                     frame_.hidden_return_slot
                 }}
            );
            emit(
                Opcode::Copy,
                {target,
                 source,
                 Immediate::from_unsigned(type_size(frame_.return_type))}
            );
            emit(
                Opcode::Mv, {Register::physical(PhysicalRegister::A0), target}
            );
            emit(Opcode::J, {Label{frame_.epilogue_label}});
            return std::nullopt;
        }

        ValueId source_id = *value;
        const semantics::object_type &source_type = type_of(source_id);
        Register source = materialize_value(source_id);
        source = coerce_operand(source, source_type, frame_.return_type);
        emit(Opcode::Mv, {Register::physical(PhysicalRegister::A0), source});
        emit(Opcode::J, {Label{frame_.epilogue_label}});
        return std::nullopt;
    }

    std::optional<Register> lower_instruction(const HirInstruction &ins) {
        switch (ins.kind()) {
        case HK::PtrTo: return lower_ptr_to(ins.base());
        case HK::PtrToElm: return lower_ptr_to_elem(ins);
        case HK::PtrToFld: return lower_ptr_to_fld(ins);
        case HK::Load: return lower_load(ins);
        case HK::Store: lower_store(ins); return std::nullopt;
        case HK::Assign: lower_assign(ins); return std::nullopt;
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
        case HK::Return: return lower_return(ins);
        case HK::Syscall: return lower_syscall(ins);
        case HK::Cast: return lower_cast(ins);
        case HK::Label:
            emit(Opcode::Label, {Label{ins.label_index()}});
            return std::nullopt;
        case HK::Jump:
            emit(Opcode::J, {Label{ins.label_index()}});
            return std::nullopt;
        case HK::Branch: {
            Register condition = materialize_value(ins.condition());
            emit(Opcode::Beqz, {condition, Label{ins.zero_label()}});
            emit(Opcode::J, {Label{ins.nonzero_label()}});
            return std::nullopt;
        }
        }
        throw std::runtime_error("lir builder: unsupported HIR operation");
    }

    // ------------------------------------------------------------------
    // Function assembly
    // ------------------------------------------------------------------

    void append_prologue(std::vector<LirInstruction> &out) {
        const Register fp = Register::physical(PhysicalRegister::Fp);
        const Register sp = Register::physical(PhysicalRegister::Sp);
        const Register ra = Register::physical(PhysicalRegister::Ra);
        const Register t0 = Register::physical(PhysicalRegister::T0);
        const Register a0 = Register::physical(PhysicalRegister::A0);

        // Compute the final frame size after all call/syscall outgoing areas
        // have been observed in the body.
        size_t used = static_cast<size_t>(-frame_.cursor);
        size_t frame_size = align_up(used + frame_.max_outgoing, 16);
        frame_size = std::max<size_t>(frame_size, 16);
        frame_.frame_size = frame_size;

        out.emplace_back(Opcode::Mv, std::initializer_list<Operand>{t0, fp});
        out.emplace_back(Opcode::Mv, std::initializer_list<Operand>{fp, sp});
        out.emplace_back(
            Opcode::Addi,
            std::initializer_list<Operand>{
                sp,
                sp,
                Immediate::from_signed(-static_cast<int64_t>(frame_size))
            }
        );
        out.emplace_back(
            Opcode::Sd,
            std::initializer_list<Operand>{ra, MemoryOperand{fp, -8}}
        );
        out.emplace_back(
            Opcode::Sd,
            std::initializer_list<Operand>{t0, MemoryOperand{fp, -16}}
        );

        if (frame_.has_hidden_return_slot) {
            out.emplace_back(
                Opcode::Sd,
                std::initializer_list<Operand>{
                    a0, MemoryOperand{fp, frame_.hidden_return_slot}
                }
            );
        }

        int next_register = frame_.return_aggregate ? 1 : 0;
        size_t incoming_cursor = 0;

        // Reconstruct parameter types from the function type;
        // function.parameters are in the same order as the signature fields.
        for (const Object *parameter : function_parameters_) {
            if (parameter == nullptr) continue;
            const semantics::object_type &type = parameter->type;
            int64_t local = object_slot(*parameter);
            if (is_aggregate(type)) {
                size_t size = type_size(type);
                int64_t incoming = static_cast<int64_t>(incoming_cursor);
                incoming_cursor += align_up(size, 8);

                Register destination = new_virtual();
                out.emplace_back(
                    Opcode::Lea,
                    std::initializer_list<Operand>{
                        destination, fp, Immediate::from_signed(local)
                    }
                );
                Register source = new_virtual();
                out.emplace_back(
                    Opcode::Lea,
                    std::initializer_list<Operand>{
                        source, fp, Immediate::from_signed(incoming)
                    }
                );
                out.emplace_back(
                    Opcode::Copy,
                    std::initializer_list<Operand>{
                        destination, source, Immediate::from_unsigned(size)
                    }
                );
            } else if (next_register < 4) {
                PhysicalRegister reg = argument_register(next_register++);
                out.emplace_back(
                    store_opcode_for_type(type),
                    std::initializer_list<Operand>{
                        Register::physical(reg), MemoryOperand{fp, local}
                    }
                );
            } else {
                int64_t incoming = static_cast<int64_t>(incoming_cursor);
                incoming_cursor += 8;
                Register value = new_virtual();
                out.emplace_back(
                    Opcode::Ld,
                    std::initializer_list<Operand>{
                        value, MemoryOperand{fp, incoming}
                    }
                );
                out.emplace_back(
                    store_opcode_for_type(type),
                    std::initializer_list<Operand>{
                        value, MemoryOperand{fp, local}
                    }
                );
            }
        }
    }

    static bool is_terminator(const LirInstruction &ins) {
        return ins.opcode() == Opcode::J || ins.opcode() == Opcode::Ret;
    }

    Function build_function(const hir::Function &function) {
        function_parameters_ = function.parameters;
        prepare_frame(function);

        for (const HirInstruction &ins : function.instructions) {
            auto result = lower_instruction(ins);
            if (ins.has_result() && result.has_value())
                frame_.temp_regs[ins.result_id()] = *result;
        }

        std::vector<LirInstruction> prologue;
        append_prologue(prologue);
        uint64_t frame_size = frame_.frame_size;

        std::vector<LirInstruction> epilogue;
        epilogue.emplace_back(
            Opcode::Label,
            std::initializer_list<Operand>{Label{frame_.epilogue_label}}
        );
        epilogue.emplace_back(
            Opcode::Ld,
            std::initializer_list<Operand>{
                Register::physical(PhysicalRegister::Ra),
                MemoryOperand{Register::physical(PhysicalRegister::Fp), -8}
            }
        );
        epilogue.emplace_back(
            Opcode::Ld,
            std::initializer_list<Operand>{
                Register::physical(PhysicalRegister::T0),
                MemoryOperand{Register::physical(PhysicalRegister::Fp), -16}
            }
        );
        epilogue.emplace_back(
            Opcode::Mv,
            std::initializer_list<Operand>{
                Register::physical(PhysicalRegister::Sp),
                Register::physical(PhysicalRegister::Fp)
            }
        );
        epilogue.emplace_back(
            Opcode::Mv,
            std::initializer_list<Operand>{
                Register::physical(PhysicalRegister::Fp),
                Register::physical(PhysicalRegister::T0)
            }
        );
        epilogue.emplace_back(Opcode::Ret);

        Function result;
        result.name = function.name;
        result.frame_size = frame_size;
        result.instructions.reserve(
            prologue.size() + frame_.body.size() + 1 + epilogue.size()
        );
        result.instructions.insert(
            result.instructions.end(), prologue.begin(), prologue.end()
        );
        result.instructions.insert(
            result.instructions.end(), frame_.body.begin(), frame_.body.end()
        );
        if (!frame_.body.empty() && !is_terminator(frame_.body.back())) {
            result.instructions.emplace_back(
                Opcode::J,
                std::initializer_list<Operand>{Label{frame_.epilogue_label}}
            );
        }
        result.instructions.insert(
            result.instructions.end(), epilogue.begin(), epilogue.end()
        );
        return result;
    }

    std::vector<Object *> function_parameters_;
};

} // namespace

std::unique_ptr<TranslationUnit>
build_lir(const hir::TranslationUnit &hir, const semantics::TypeTable &types) {
    LirBuilder builder(hir, types);
    return builder.build();
}

} // namespace lir
