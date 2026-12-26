#pragma once

#include <variant>

#include "hir/constant.hpp"
#include "hir/function.hpp"
#include "hir/ids.hpp"
#include "hir/object.hpp"

namespace hir {

/**
 * HIR value.
 *
 * A value is the main abstraction of HIR and can be thought of as a virtual
 * register of an arbitrary type and size.  A value does not carry an
 * object_type label of its own: instead a non-temporary value is bound to an
 * Object, a Constant or a Function.  Temporaries have no binding and are
 * produced by HIR operations.
 */
class Value {
  public:
    enum class Kind { Object, Constant, Function, Temporary };

    ValueId id() const noexcept { return id_; }
    Kind kind() const noexcept { return kind_; }

    bool is_object() const noexcept { return kind_ == Kind::Object; }
    bool is_constant() const noexcept { return kind_ == Kind::Constant; }
    bool is_function() const noexcept { return kind_ == Kind::Function; }
    bool is_temporary() const noexcept { return kind_ == Kind::Temporary; }
    bool is_bound() const noexcept { return kind_ != Kind::Temporary; }

    Object *object_pointer();
    const Object *object_pointer() const;
    Constant *constant_pointer();
    const Constant *constant_pointer() const;
    Function *function_pointer();
    const Function *function_pointer() const;

    Object &as_object();
    const Object &as_object() const;
    Constant &as_constant();
    const Constant &as_constant() const;
    Function &as_function();
    const Function &as_function() const;

  private:
    friend class TranslationUnit;

    using Binding = std::variant<
        std::monostate,
        Object *,
        Constant *,
        Function *>;

    explicit Value(ValueId id) :
        id_(id), kind_(Kind::Temporary), binding_(std::monostate{}) {}

    Value(ValueId id, Object *object) :
        id_(id), kind_(Kind::Object), binding_(object) {}

    Value(ValueId id, Constant *constant) :
        id_(id), kind_(Kind::Constant), binding_(constant) {}

    Value(ValueId id, Function *function) :
        id_(id), kind_(Kind::Function), binding_(function) {}

    ValueId id_ = invalid_id;
    Kind kind_ = Kind::Temporary;
    Binding binding_;
};

} // namespace hir
