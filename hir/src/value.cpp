#include "hir/value.hpp"

#include <stdexcept>

namespace hir {

Object *Value::object_pointer() {
    auto *object = std::get_if<Object *>(&binding_);
    if (object == nullptr)
        throw std::logic_error("hir::Value: value is not bound to an object");
    return *object;
}

const Object *Value::object_pointer() const {
    const auto *object = std::get_if<Object *>(&binding_);
    if (object == nullptr)
        throw std::logic_error("hir::Value: value is not bound to an object");
    return *object;
}

Constant *Value::constant_pointer() {
    auto *constant = std::get_if<Constant *>(&binding_);
    if (constant == nullptr)
        throw std::logic_error("hir::Value: value is not bound to a constant");
    return *constant;
}

const Constant *Value::constant_pointer() const {
    const auto *constant = std::get_if<Constant *>(&binding_);
    if (constant == nullptr)
        throw std::logic_error("hir::Value: value is not bound to a constant");
    return *constant;
}

Function *Value::function_pointer() {
    auto *function = std::get_if<Function *>(&binding_);
    if (function == nullptr)
        throw std::logic_error("hir::Value: value is not bound to a function");
    return *function;
}

const Function *Value::function_pointer() const {
    const auto *function = std::get_if<Function *>(&binding_);
    if (function == nullptr)
        throw std::logic_error("hir::Value: value is not bound to a function");
    return *function;
}

Object *Value::temporary_object_pointer() {
    if (kind_ != Kind::Temporary)
        throw std::logic_error(
            "hir::Value: value is not bound to a temporary object"
        );
    auto *binding = std::get_if<TemporaryBinding>(&binding_);
    if (binding == nullptr || binding->object == nullptr)
        throw std::logic_error(
            "hir::Value: value is not bound to a temporary object"
        );
    return binding->object;
}

const Object *Value::temporary_object_pointer() const {
    if (kind_ != Kind::Temporary)
        throw std::logic_error(
            "hir::Value: value is not bound to a temporary object"
        );
    const auto *binding = std::get_if<TemporaryBinding>(&binding_);
    if (binding == nullptr || binding->object == nullptr)
        throw std::logic_error(
            "hir::Value: value is not bound to a temporary object"
        );
    return binding->object;
}

Object &Value::as_object() { return *object_pointer(); }

const Object &Value::as_object() const { return *object_pointer(); }

Constant &Value::as_constant() { return *constant_pointer(); }

const Constant &Value::as_constant() const { return *constant_pointer(); }

Function &Value::as_function() { return *function_pointer(); }

const Function &Value::as_function() const { return *function_pointer(); }

Object &Value::as_temporary_object() { return *temporary_object_pointer(); }

const Object &Value::as_temporary_object() const {
    return *temporary_object_pointer();
}

} // namespace hir
