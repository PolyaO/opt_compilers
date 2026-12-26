#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "hir/ids.hpp"

namespace hir {

/** Arithmetic/logical binary operations (`binary.*`). */
enum class BinaryOp : uint8_t {
    Add,
    Sub,
    Mul,
    Div,
    Mod,
    And,
    Or,
    Xor,
    Shl,
    Shr,
    LogicalAnd,
    LogicalOr,
};

/** Unary operations (`unary.*`). */
enum class UnaryOp : uint8_t {
    Neg,
    BitNot,
    LogicalNot,
};

/** Comparison operations (`cmp.*`). */
enum class CompareOp : uint8_t {
    Eq,
    Ne,
    Lt,
    Le,
    Gt,
    Ge,
};

std::string_view to_string(BinaryOp op) noexcept;
std::string_view to_string(UnaryOp op) noexcept;
std::string_view to_string(CompareOp op) noexcept;

/**
 * Single HIR instruction.
 *
 * The instruction is a tagged value.  Instructions that produce a temporary
 * value keep it in `result`; the remaining operands are stored in source
 * order in `operands`.
 *
 * Operand layout for every instruction:
 *   PtrTo       : result = ptrTo(operands[0])
 *   PtrToElm    : result = ptrToElm(operands[0], operands[1])
 *   PtrToFld    : result = ptrToFld(operands[0], field)
 *   Load        : result = load(operands[0])
 *   Store       : store(operands[0], operands[1])
 *   Assign      : assign(operands[0], operands[1])
 *   Binary      : result = binary.<op>(operands[0], operands[1])
 *   Unary       : result = unary.<op>(operands[0])
 *   Compare     : result = cmp.<op>(operands[0], operands[1])
 *   Call        : result = call(operands[0], operands[1...])
 *   Return      : ret() or ret(operands[0])
 *   Syscall     : result = syscall(operands...)
 */
class Instruction {
  public:
    enum class Kind {
        PtrTo,
        PtrToElm,
        PtrToFld,
        Load,
        Store,
        Assign,
        Binary,
        Unary,
        Compare,
        Call,
        Return,
        Syscall,
    };

    Kind kind() const noexcept { return kind_; }

    bool has_result() const noexcept { return result_.has_value(); }
    std::optional<ValueId> result() const noexcept { return result_; }
    ValueId result_id() const;

    std::span<const ValueId> operands() const noexcept { return operands_; }
    size_t operand_count() const noexcept { return operands_.size(); }
    ValueId operand(size_t index) const;

    BinaryOp binary_op() const;
    UnaryOp unary_op() const;
    CompareOp compare_op() const;
    uint32_t field_index() const;

    // Named accessors for operands of particular instructions.
    ValueId lhs() const;
    ValueId rhs() const;

    ValueId base() const;
    ValueId index() const;

    ValueId pointer() const;
    ValueId stored_value() const;

    ValueId destination() const;
    ValueId source() const;

    ValueId callee() const;
    std::span<const ValueId> arguments() const;
    std::optional<ValueId> return_value() const;

    friend bool operator==(const Instruction &, const Instruction &) = default;

  private:
    friend class Function;

    Instruction(
        Kind kind,
        std::optional<ValueId> result,
        std::vector<ValueId> operands,
        BinaryOp binary_op = BinaryOp::Add,
        UnaryOp unary_op = UnaryOp::Neg,
        CompareOp compare_op = CompareOp::Eq,
        uint32_t field_index = 0
    ) :
        kind_(kind),
        result_(result),
        operands_(std::move(operands)),
        binary_op_(binary_op),
        unary_op_(unary_op),
        compare_op_(compare_op),
        field_index_(field_index) {}

    Kind kind_;
    std::optional<ValueId> result_;
    std::vector<ValueId> operands_;
    BinaryOp binary_op_ = BinaryOp::Add;
    UnaryOp unary_op_ = UnaryOp::Neg;
    CompareOp compare_op_ = CompareOp::Eq;
    uint32_t field_index_ = 0;
};

} // namespace hir
