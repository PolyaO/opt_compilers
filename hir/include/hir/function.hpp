#pragma once

#include <cstdint>
#include <deque>
#include <initializer_list>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "hir/ids.hpp"
#include "hir/operation.hpp"
#include "semantics/type_info.hpp"

namespace hir {

class TranslationUnit;

/**
 * HIR function.
 *
 * A function is a fictitious object of function type.  It has a type label
 * (an object_type describing the call signature) and an associated value of
 * function type.  Such a value may only be used as the callee of `call` or as
 * an operand of an address-taking operation.  Function entities are created
 * implicitly during TranslationUnit initialization rather than by the
 * `object` operation.
 */
class Function {
  public:
    semantics::object_type type;
    std::string name;
    std::vector<Instruction> instructions;

    /** Allocate a fresh temporary value in the owning translation unit. */
    ValueId new_temporary();

    // ------------------------------------------------------------------
    // HIR operations.  Every operation accepts the result value explicitly
    // as its first argument, following the description of the HIR interface.
    // ------------------------------------------------------------------

    void ptr_to(ValueId result, ValueId source);
    void ptr_to_elem(ValueId result, ValueId base, ValueId index);
    void ptr_to_fld(ValueId result, ValueId base, uint32_t field);
    void load(ValueId result, ValueId pointer);
    void store(ValueId pointer, ValueId value);
    void assign(ValueId destination, ValueId source);

    void binary(BinaryOp op, ValueId result, ValueId lhs, ValueId rhs);
    void binary(ValueId result, BinaryOp op, ValueId lhs, ValueId rhs);

    void unary(UnaryOp op, ValueId result, ValueId operand);
    void unary(ValueId result, UnaryOp op, ValueId operand);

    void compare(CompareOp op, ValueId result, ValueId lhs, ValueId rhs);
    void compare(ValueId result, CompareOp op, ValueId lhs, ValueId rhs);
    void cmp(CompareOp op, ValueId result, ValueId lhs, ValueId rhs);

    void call(ValueId result, ValueId callee);
    void call(
        ValueId result, ValueId callee, std::initializer_list<ValueId> arguments
    );
    void call(
        ValueId result, ValueId callee, std::span<const ValueId> arguments
    );
    void call(
        ValueId result, ValueId callee, const std::vector<ValueId> &arguments
    );

    void ret();
    void ret(ValueId value);

    void syscall(ValueId result);
    void syscall(ValueId result, std::initializer_list<ValueId> arguments);
    void syscall(ValueId result, std::span<const ValueId> arguments);
    void syscall(ValueId result, const std::vector<ValueId> &arguments);

    // Camel-case aliases matching the names from the HIR description.
    void ptrTo(ValueId result, ValueId source) {
        ptr_to(result, source);
    }
    void ptrToElm(ValueId result, ValueId base, ValueId index) {
        ptr_to_elem(result, base, index);
    }
    void ptrToFld(ValueId result, ValueId base, uint32_t field) {
        ptr_to_fld(result, base, field);
    }

  private:
    friend class TranslationUnit;

    Function(
        semantics::object_type type,
        std::string name,
        TranslationUnit *owner
    ) :
        type(std::move(type)),
        name(std::move(name)),
        owner_(owner) {}

    TranslationUnit *owner_ = nullptr;
};

using FunctionList = std::deque<Function>;

} // namespace hir
