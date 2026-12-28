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

Object &Value::as_object() {
    return *object_pointer();
}

const Object &Value::as_object() const {
    return *object_pointer();
}

Constant &Value::as_constant() {
    return *constant_pointer();
}

const Constant &Value::as_constant() const {
    return *constant_pointer();
}

Function &Value::as_function() {
    return *function_pointer();
}

const Function &Value::as_function() const {
    return *function_pointer();
}

} // namespace hir
