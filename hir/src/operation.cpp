#include "hir/operation.hpp"

#include <stdexcept>

namespace hir {

namespace {

using Kind = Instruction::Kind;

bool is_binary(Kind kind) {
    switch (kind) {
    case Kind::Add:
    case Kind::Sub:
    case Kind::Mul:
    case Kind::Div:
    case Kind::Mod:
    case Kind::And:
    case Kind::Or:
    case Kind::Xor:
    case Kind::Shl:
    case Kind::Shr:
    case Kind::LogicalAnd:
    case Kind::LogicalOr:
        return true;
    default:
        return false;
    }
}

bool is_unary(Kind kind) {
    return kind == Kind::Neg || kind == Kind::BitNot
        || kind == Kind::LogicalNot;
}

bool is_compare(Kind kind) {
    switch (kind) {
    case Kind::Eq:
    case Kind::Ne:
    case Kind::Lt:
    case Kind::Le:
    case Kind::Gt:
    case Kind::Ge:
        return true;
    default:
        return false;
    }
}

} // namespace

std::string_view to_string(Instruction::Kind op) noexcept {
    switch (op) {
    case Instruction::Kind::PtrTo: return "ptrTo";
    case Instruction::Kind::PtrToElm: return "ptrToElm";
    case Instruction::Kind::PtrToFld: return "ptrToFld";
    case Instruction::Kind::Load: return "load";
    case Instruction::Kind::Store: return "store";
    case Instruction::Kind::Assign: return "assign";
    case Instruction::Kind::Add: return "add";
    case Instruction::Kind::Sub: return "sub";
    case Instruction::Kind::Mul: return "mul";
    case Instruction::Kind::Div: return "div";
    case Instruction::Kind::Mod: return "mod";
    case Instruction::Kind::And: return "and";
    case Instruction::Kind::Or: return "or";
    case Instruction::Kind::Xor: return "xor";
    case Instruction::Kind::Shl: return "shl";
    case Instruction::Kind::Shr: return "shr";
    case Instruction::Kind::LogicalAnd: return "land";
    case Instruction::Kind::LogicalOr: return "lor";
    case Instruction::Kind::Neg: return "neg";
    case Instruction::Kind::BitNot: return "bitnot";
    case Instruction::Kind::LogicalNot: return "lnot";
    case Instruction::Kind::Eq: return "eq";
    case Instruction::Kind::Ne: return "ne";
    case Instruction::Kind::Lt: return "lt";
    case Instruction::Kind::Le: return "le";
    case Instruction::Kind::Gt: return "gt";
    case Instruction::Kind::Ge: return "ge";
    case Instruction::Kind::Call: return "call";
    case Instruction::Kind::Return: return "ret";
    case Instruction::Kind::Syscall: return "syscall";
    case Instruction::Kind::Cast: return "cast";
    case Instruction::Kind::Label: return "label";
    case Instruction::Kind::Jump: return "jump";
    case Instruction::Kind::Branch: return "branch";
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

uint32_t Instruction::field_index() const {
    if (kind_ != Kind::PtrToFld)
        throw std::logic_error(
            "hir::Instruction: instruction is not a ptrToFld operation"
        );
    return field_index_;
}

uint32_t Instruction::label_index() const {
    if (kind_ != Kind::Label && kind_ != Kind::Jump)
        throw std::logic_error(
            "hir::Instruction: instruction has no label index"
        );
    return label_index_;
}

const semantics::object_type &Instruction::cast_type() const {
    if (kind_ != Kind::Cast || !cast_type_.has_value())
        throw std::logic_error(
            "hir::Instruction: instruction is not a cast operation"
        );
    return *cast_type_;
}

ValueId Instruction::lhs() const {
    if (!is_binary(kind_) && !is_compare(kind_))
        throw std::logic_error(
            "hir::Instruction: instruction has no left operand"
        );
    return operand(0);
}

ValueId Instruction::rhs() const {
    if (!is_binary(kind_) && !is_compare(kind_))
        throw std::logic_error(
            "hir::Instruction: instruction has no right operand"
        );
    return operand(1);
}

ValueId Instruction::base() const {
    if (kind_ != Kind::PtrTo && kind_ != Kind::PtrToElm
        && kind_ != Kind::PtrToFld)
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

ValueId Instruction::condition() const {
    if (kind_ != Kind::Branch)
        throw std::logic_error(
            "hir::Instruction: instruction is not a branch"
        );
    return operand(0);
}

uint32_t Instruction::zero_label() const {
    if (kind_ != Kind::Branch)
        throw std::logic_error(
            "hir::Instruction: instruction is not a branch"
        );
    return (uint32_t)operand(1);
}

uint32_t Instruction::nonzero_label() const {
    if (kind_ != Kind::Branch)
        throw std::logic_error(
            "hir::Instruction: instruction is not a branch"
        );
    return (uint32_t)operand(2);
}

} // namespace hir
