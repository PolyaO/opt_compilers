#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "hir/ids.hpp"
#include "semantics/type_info.hpp"

namespace hir {

/**
 * Single HIR instruction.
 *
 * The instruction is a tagged value.  The kind of an instruction is also the
 * operation it performs: arithmetic, unary and comparison operations live in
 * the same enum together with memory, pointer, call and control-flow
 * instructions.  Instructions that produce a temporary value keep it in
 * `result`; the remaining operands are stored in source order in `operands`.
 *
 * Operand layout for every instruction:
 *   PtrTo       : result = ptrTo(operands[0])
 *   PtrToElm    : result = ptrToElm(operands[0], operands[1])
 *   PtrToFld    : result = ptrToFld(operands[0], field)
 *   Load        : result = load(operands[0])
 *   Store       : store(operands[0], operands[1])
 *   Assign      : assign(operands[0], operands[1])
 *   Add/Sub/... : result = binary.<op>(operands[0], operands[1])
 *   Neg/...     : result = unary.<op>(operands[0])
 *   Eq/Ne/...   : result = cmp.<op>(operands[0], operands[1])
 *   Call        : result = call(operands[0], operands[1...])
 *   Return      : ret() or ret(operands[0])
 *   Syscall     : result = syscall(operands...)
 *   Cast        : result = cast<cast_type>(operands[0])
 *   Label       : label(label_index)
 *   Jump        : jump label_index
 *   Branch      : branch operands[0], operands[1] if zero,
 *                 operands[2] if non-zero
 */
class Instruction {
  public:
    enum class Kind : uint8_t {
        PtrTo,
        PtrToElm,
        PtrToFld,
        Load,
        Store,
        Assign,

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

        Neg,
        BitNot,
        LogicalNot,

        Eq,
        Ne,
        Lt,
        Le,
        Gt,
        Ge,

        Call,
        Return,
        Syscall,

        Cast,
        Label,
        Jump,
        Branch,
    };

    Kind kind() const noexcept { return kind_; }

    bool has_result() const noexcept { return result_.has_value(); }
    std::optional<ValueId> result() const noexcept { return result_; }
    ValueId result_id() const;

    std::span<const ValueId> operands() const noexcept { return operands_; }
    size_t operand_count() const noexcept { return operands_.size(); }
    ValueId operand(size_t index) const;

    uint32_t field_index() const;
    uint32_t label_index() const;
    const semantics::object_type &cast_type() const;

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

    ValueId condition() const;
    uint32_t zero_label() const;
    uint32_t nonzero_label() const;

    friend bool operator==(const Instruction &, const Instruction &) = default;

  private:
    friend class Function;

    Instruction(
        Kind kind,
        std::optional<ValueId> result,
        std::vector<ValueId> operands,
        uint32_t field_index = 0,
        uint32_t label_index = 0,
        std::optional<semantics::object_type> cast_type = std::nullopt
    ) :
        kind_(kind),
        result_(result),
        operands_(std::move(operands)),
        field_index_(field_index),
        label_index_(label_index),
        cast_type_(std::move(cast_type)) {}

    Kind kind_;
    std::optional<ValueId> result_;
    std::vector<ValueId> operands_;
    uint32_t field_index_ = 0;
    uint32_t label_index_ = 0;
    std::optional<semantics::object_type> cast_type_;
};

} // namespace hir
