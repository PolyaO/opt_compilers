#include "hir/operation.hpp"

#include <stdexcept>

namespace hir {

std::string_view to_string(BinaryOp op) noexcept {
    switch (op) {
    case BinaryOp::Add: return "add";
    case BinaryOp::Sub: return "sub";
    case BinaryOp::Mul: return "mul";
    case BinaryOp::Div: return "div";
    case BinaryOp::Mod: return "mod";
    case BinaryOp::And: return "and";
    case BinaryOp::Or: return "or";
    case BinaryOp::Xor: return "xor";
    case BinaryOp::Shl: return "shl";
    case BinaryOp::Shr: return "shr";
    case BinaryOp::LogicalAnd: return "land";
    case BinaryOp::LogicalOr: return "lor";
    }
    return "unknown";
}

std::string_view to_string(UnaryOp op) noexcept {
    switch (op) {
    case UnaryOp::Neg: return "neg";
    case UnaryOp::BitNot: return "bitnot";
    case UnaryOp::LogicalNot: return "lnot";
    }
    return "unknown";
}

std::string_view to_string(CompareOp op) noexcept {
    switch (op) {
    case CompareOp::Eq: return "eq";
    case CompareOp::Ne: return "ne";
    case CompareOp::Lt: return "lt";
    case CompareOp::Le: return "le";
    case CompareOp::Gt: return "gt";
    case CompareOp::Ge: return "ge";
    }
    return "unknown";
}

ValueId Instruction::result_id() const {
    if (!result_)
        throw std::logic_error("hir::Instruction: instruction has no result");
    return *result_;
}

ValueId Instruction::operand(size_t index) const {
    if (index >= operands_.size())
        throw std::out_of_range("hir::Instruction: operand index out of range");
    return operands_[index];
}

BinaryOp Instruction::binary_op() const {
    if (kind_ != Kind::Binary)
        throw std::logic_error(
            "hir::Instruction: instruction is not a binary operation"
        );
    return binary_op_;
}

UnaryOp Instruction::unary_op() const {
    if (kind_ != Kind::Unary)
        throw std::logic_error(
            "hir::Instruction: instruction is not a unary operation"
        );
    return unary_op_;
}

CompareOp Instruction::compare_op() const {
    if (kind_ != Kind::Compare)
        throw std::logic_error(
            "hir::Instruction: instruction is not a comparison"
        );
    return compare_op_;
}

uint32_t Instruction::field_index() const {
    if (kind_ != Kind::PtrToFld)
        throw std::logic_error(
            "hir::Instruction: instruction is not a ptrToFld operation"
        );
    return field_index_;
}

ValueId Instruction::lhs() const {
    if (kind_ != Kind::Binary && kind_ != Kind::Compare)
        throw std::logic_error(
            "hir::Instruction: instruction has no left operand"
        );
    return operand(0);
}

ValueId Instruction::rhs() const {
    if (kind_ != Kind::Binary && kind_ != Kind::Compare)
        throw std::logic_error(
            "hir::Instruction: instruction has no right operand"
        );
    return operand(1);
}

ValueId Instruction::base() const {
    if (kind_ != Kind::PtrTo && kind_ != Kind::PtrToElm &&
        kind_ != Kind::PtrToFld)
        throw std::logic_error("hir::Instruction: instruction has no base");
    return operand(0);
}

ValueId Instruction::index() const {
    if (kind_ != Kind::PtrToElm)
        throw std::logic_error(
            "hir::Instruction: instruction is not a ptrToElm operation"
        );
    return operand(1);
}

ValueId Instruction::pointer() const {
    if (kind_ != Kind::Load && kind_ != Kind::Store)
        throw std::logic_error(
            "hir::Instruction: instruction does not work with a pointer"
        );
    return operand(0);
}

ValueId Instruction::stored_value() const {
    if (kind_ != Kind::Store)
        throw std::logic_error(
            "hir::Instruction: instruction is not a store operation"
        );
    return operand(1);
}

ValueId Instruction::destination() const {
    if (kind_ != Kind::Assign)
        throw std::logic_error("hir::Instruction: instruction is not an assign");
    return operand(0);
}

ValueId Instruction::source() const {
    if (kind_ != Kind::Assign)
        throw std::logic_error("hir::Instruction: instruction is not an assign");
    return operand(1);
}

ValueId Instruction::callee() const {
    if (kind_ != Kind::Call)
        throw std::logic_error("hir::Instruction: instruction is not a call");
    return operand(0);
}

std::span<const ValueId> Instruction::arguments() const {
    if (kind_ == Kind::Call)
        return std::span<const ValueId>(operands_).subspan(1);
    if (kind_ == Kind::Syscall) return operands_;
    throw std::logic_error(
        "hir::Instruction: instruction has no argument list"
    );
}

std::optional<ValueId> Instruction::return_value() const {
    if (kind_ != Kind::Return)
        throw std::logic_error("hir::Instruction: instruction is not a ret");
    if (operands_.empty()) return std::nullopt;
    return operands_[0];
}

} // namespace hir
