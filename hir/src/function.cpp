#include "hir/function.hpp"

#include <stdexcept>
#include <utility>

#include "hir/translation_unit.hpp"

namespace hir {

using Kind = Instruction::Kind;

ValueId Function::new_temporary() {
    if (owner_ == nullptr)
        throw std::logic_error(
            "hir::Function: function does not belong to a translation unit"
        );
    return owner_->create_temporary();
}

void Function::ptr_to(ValueId result, ValueId source) {
    instructions.push_back(Instruction(
        Kind::PtrTo, result, std::vector<ValueId>{source}
    ));
}

void Function::ptr_to_elem(ValueId result, ValueId base, ValueId index) {
    instructions.push_back(Instruction(
        Kind::PtrToElm, result, std::vector<ValueId>{base, index}
    ));
}

void Function::ptr_to_fld(ValueId result, ValueId base, uint32_t field) {
    instructions.push_back(Instruction(
        Kind::PtrToFld, result, std::vector<ValueId>{base}, field
    ));
}

void Function::load(ValueId result, ValueId pointer) {
    instructions.push_back(Instruction(
        Kind::Load, result, std::vector<ValueId>{pointer}
    ));
}

void Function::store(ValueId pointer, ValueId value) {
    instructions.push_back(Instruction(
        Kind::Store, std::nullopt, std::vector<ValueId>{pointer, value}
    ));
}

void Function::assign(ValueId destination, ValueId source) {
    instructions.push_back(Instruction(
        Kind::Assign, std::nullopt, std::vector<ValueId>{destination, source}
    ));
}

void Function::binary(
    Kind op, ValueId result, ValueId lhs, ValueId rhs
) {
    instructions.push_back(Instruction(
        op, result, std::vector<ValueId>{lhs, rhs}
    ));
}

void Function::binary(
    ValueId result, Kind op, ValueId lhs, ValueId rhs
) {
    binary(op, result, lhs, rhs);
}

void Function::unary(Kind op, ValueId result, ValueId operand) {
    instructions.push_back(Instruction(
        op, result, std::vector<ValueId>{operand}
    ));
}

void Function::unary(ValueId result, Kind op, ValueId operand) {
    unary(op, result, operand);
}

void Function::compare(
    Kind op, ValueId result, ValueId lhs, ValueId rhs
) {
    instructions.push_back(Instruction(
        op, result, std::vector<ValueId>{lhs, rhs}
    ));
}

void Function::compare(
    ValueId result, Kind op, ValueId lhs, ValueId rhs
) {
    compare(op, result, lhs, rhs);
}

void Function::cmp(Kind op, ValueId result, ValueId lhs, ValueId rhs) {
    compare(op, result, lhs, rhs);
}

void Function::call(ValueId result, ValueId callee) {
    instructions.push_back(Instruction(
        Kind::Call, result, std::vector<ValueId>{callee}
    ));
}

void Function::call(
    ValueId result, ValueId callee, std::initializer_list<ValueId> arguments
) {
    std::vector<ValueId> operands;
    operands.reserve(arguments.size() + 1);
    operands.push_back(callee);
    operands.insert(operands.end(), arguments.begin(), arguments.end());
    instructions.push_back(Instruction(
        Kind::Call, result, std::move(operands)
    ));
}

void Function::call(
    ValueId result, ValueId callee, std::span<const ValueId> arguments
) {
    std::vector<ValueId> operands;
    operands.reserve(arguments.size() + 1);
    operands.push_back(callee);
    operands.insert(operands.end(), arguments.begin(), arguments.end());
    instructions.push_back(Instruction(
        Kind::Call, result, std::move(operands)
    ));
}

void Function::call(
    ValueId result, ValueId callee, const std::vector<ValueId> &arguments
) {
    call(result, callee, std::span<const ValueId>(arguments));
}

void Function::ret() {
    instructions.push_back(Instruction(
        Kind::Return, std::nullopt, std::vector<ValueId>{}
    ));
}

void Function::ret(ValueId value) {
    instructions.push_back(Instruction(
        Kind::Return, std::nullopt, std::vector<ValueId>{value}
    ));
}

void Function::syscall(ValueId result) {
    instructions.push_back(Instruction(
        Kind::Syscall, result, std::vector<ValueId>{}
    ));
}

void Function::syscall(
    ValueId result, std::initializer_list<ValueId> arguments
) {
    instructions.push_back(Instruction(
        Kind::Syscall, result, std::vector<ValueId>(arguments)
    ));
}

void Function::syscall(
    ValueId result, std::span<const ValueId> arguments
) {
    instructions.push_back(Instruction(
        Kind::Syscall,
        result,
        std::vector<ValueId>(arguments.begin(), arguments.end())
    ));
}

void Function::syscall(
    ValueId result, const std::vector<ValueId> &arguments
) {
    instructions.push_back(Instruction(
        Kind::Syscall, result, std::vector<ValueId>(arguments)
    ));
}

void Function::cast(
    ValueId result,
    ValueId operand,
    const semantics::object_type &target_type
) {
    instructions.push_back(Instruction(
        Kind::Cast,
        result,
        std::vector<ValueId>{operand},
        0,
        0,
        target_type
    ));
}

void Function::label(uint32_t index) {
    instructions.push_back(Instruction(
        Kind::Label, std::nullopt, std::vector<ValueId>{}, 0, index
    ));
}

void Function::jump(uint32_t label) {
    instructions.push_back(Instruction(
        Kind::Jump, std::nullopt, std::vector<ValueId>{}, 0, label
    ));
}

void Function::branch(
    ValueId condition, uint32_t zero_label, uint32_t nonzero_label
) {
    instructions.push_back(Instruction(
        Kind::Branch,
        std::nullopt,
        std::vector<ValueId>{
            condition, (ValueId)zero_label, (ValueId)nonzero_label
        }
    ));
}

} // namespace hir
