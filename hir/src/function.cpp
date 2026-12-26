#include "hir/function.hpp"

#include <stdexcept>
#include <utility>

#include "hir/translation_unit.hpp"

namespace hir {

ValueId Function::new_temporary() {
    if (owner_ == nullptr)
        throw std::logic_error(
            "hir::Function: function does not belong to a translation unit"
        );
    return owner_->create_temporary();
}

void Function::ptr_to(ValueId result, ValueId source) {
    instructions.push_back(Instruction(
        Instruction::Kind::PtrTo,
        result,
        std::vector<ValueId>{source}
    ));
}

void Function::ptr_to_elem(ValueId result, ValueId base, ValueId index) {
    instructions.push_back(Instruction(
        Instruction::Kind::PtrToElm,
        result,
        std::vector<ValueId>{base, index}
    ));
}

void Function::ptr_to_fld(ValueId result, ValueId base, uint32_t field) {
    instructions.push_back(Instruction(
        Instruction::Kind::PtrToFld,
        result,
        std::vector<ValueId>{base},
        BinaryOp::Add,
        UnaryOp::Neg,
        CompareOp::Eq,
        field
    ));
}

void Function::load(ValueId result, ValueId pointer) {
    instructions.push_back(Instruction(
        Instruction::Kind::Load,
        result,
        std::vector<ValueId>{pointer}
    ));
}

void Function::store(ValueId pointer, ValueId value) {
    instructions.push_back(Instruction(
        Instruction::Kind::Store,
        std::nullopt,
        std::vector<ValueId>{pointer, value}
    ));
}

void Function::assign(ValueId destination, ValueId source) {
    instructions.push_back(Instruction(
        Instruction::Kind::Assign,
        std::nullopt,
        std::vector<ValueId>{destination, source}
    ));
}

void Function::binary(
    BinaryOp op, ValueId result, ValueId lhs, ValueId rhs
) {
    instructions.push_back(Instruction(
        Instruction::Kind::Binary,
        result,
        std::vector<ValueId>{lhs, rhs},
        op
    ));
}

void Function::binary(
    ValueId result, BinaryOp op, ValueId lhs, ValueId rhs
) {
    binary(op, result, lhs, rhs);
}

void Function::unary(UnaryOp op, ValueId result, ValueId operand) {
    instructions.push_back(Instruction(
        Instruction::Kind::Unary,
        result,
        std::vector<ValueId>{operand},
        BinaryOp::Add,
        op
    ));
}

void Function::unary(ValueId result, UnaryOp op, ValueId operand) {
    unary(op, result, operand);
}

void Function::compare(
    CompareOp op, ValueId result, ValueId lhs, ValueId rhs
) {
    instructions.push_back(Instruction(
        Instruction::Kind::Compare,
        result,
        std::vector<ValueId>{lhs, rhs},
        BinaryOp::Add,
        UnaryOp::Neg,
        op
    ));
}

void Function::compare(
    ValueId result, CompareOp op, ValueId lhs, ValueId rhs
) {
    compare(op, result, lhs, rhs);
}

void Function::cmp(CompareOp op, ValueId result, ValueId lhs, ValueId rhs) {
    compare(op, result, lhs, rhs);
}

void Function::call(ValueId result, ValueId callee) {
    instructions.push_back(Instruction(
        Instruction::Kind::Call,
        result,
        std::vector<ValueId>{callee}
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
        Instruction::Kind::Call, result, std::move(operands)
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
        Instruction::Kind::Call, result, std::move(operands)
    ));
}

void Function::call(
    ValueId result, ValueId callee, const std::vector<ValueId> &arguments
) {
    call(result, callee, std::span<const ValueId>(arguments));
}

void Function::ret() {
    instructions.push_back(Instruction(
        Instruction::Kind::Return,
        std::nullopt,
        std::vector<ValueId>{}
    ));
}

void Function::ret(ValueId value) {
    instructions.push_back(Instruction(
        Instruction::Kind::Return,
        std::nullopt,
        std::vector<ValueId>{value}
    ));
}

void Function::syscall(ValueId result) {
    instructions.push_back(Instruction(
        Instruction::Kind::Syscall,
        result,
        std::vector<ValueId>{}
    ));
}

void Function::syscall(
    ValueId result, std::initializer_list<ValueId> arguments
) {
    instructions.push_back(Instruction(
        Instruction::Kind::Syscall,
        result,
        std::vector<ValueId>(arguments)
    ));
}

void Function::syscall(
    ValueId result, std::span<const ValueId> arguments
) {
    instructions.push_back(Instruction(
        Instruction::Kind::Syscall,
        result,
        std::vector<ValueId>(arguments.begin(), arguments.end())
    ));
}

void Function::syscall(
    ValueId result, const std::vector<ValueId> &arguments
) {
    instructions.push_back(Instruction(
        Instruction::Kind::Syscall,
        result,
        std::vector<ValueId>(arguments)
    ));
}

} // namespace hir
