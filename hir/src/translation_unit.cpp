#include "hir/translation_unit.hpp"

#include <stdexcept>
#include <utility>

namespace hir {

Object *TranslationUnit::add_object(
    const semantics::object_type &type, std::string name, bool is_global
) {
    objects.push_back(Object(type, std::move(name), is_global));
    return &objects.back();
}

ValueId TranslationUnit::create_object(
    const semantics::object_type &type, std::string name, bool is_global
) {
    Object *object = add_object(type, std::move(name), is_global);
    ValueId id = (ValueId)values.size();
    values.push_back(Value(id, object));
    return id;
}

Object *TranslationUnit::add_global_object(
    const semantics::object_type &type, std::string name
) {
    return add_object(type, std::move(name), true);
}

ValueId TranslationUnit::create_global_object(
    const semantics::object_type &type, std::string name
) {
    return create_object(type, std::move(name), true);
}

Constant *TranslationUnit::add_constant(
    const semantics::object_type &type,
    Constant::Payload payload,
    std::string name
) {
    constants.push_back(Constant(type, std::move(payload), std::move(name)));
    return &constants.back();
}

ValueId TranslationUnit::create_constant(
    const semantics::object_type &type,
    Constant::Payload payload,
    std::string name
) {
    Constant *constant =
        add_constant(type, std::move(payload), std::move(name));
    ValueId id = (ValueId)values.size();
    values.push_back(Value(id, constant));
    return id;
}

ValueId TranslationUnit::create_integer_constant(
    const semantics::object_type &type,
    uint64_t value,
    std::string name
) {
    return create_constant(
        type, Constant::Payload{std::in_place_index<0>, value}, std::move(name)
    );
}

ValueId TranslationUnit::create_string_constant(
    const semantics::object_type &type,
    std::string value,
    std::string name
) {
    return create_constant(
        type,
        Constant::Payload{std::in_place_index<1>, std::move(value)},
        std::move(name)
    );
}

ValueId TranslationUnit::create_address_constant(
    const semantics::object_type &type,
    Object *global_object,
    std::string name
) {
    return create_constant(
        type,
        Constant::Payload{
            std::in_place_index<2>, Constant::GlobalAddress{global_object}
        },
        std::move(name)
    );
}

ValueId TranslationUnit::create_address_constant(
    const semantics::object_type &type,
    ValueId global_object_value,
    std::string name
) {
    return create_address_constant(
        type,
        value(global_object_value).object_pointer(),
        std::move(name)
    );
}

Function *TranslationUnit::add_function(
    const semantics::object_type &type, std::string name
) {
    functions.push_back(Function(type, std::move(name), this));
    return &functions.back();
}

ValueId TranslationUnit::create_function(
    const semantics::object_type &type, std::string name
) {
    Function *function = add_function(type, std::move(name));
    ValueId id = (ValueId)values.size();
    values.push_back(Value(id, function));
    return id;
}

ValueId TranslationUnit::create_temporary() {
    ValueId id = (ValueId)values.size();
    values.push_back(Value(id));
    return id;
}

Value &TranslationUnit::value(ValueId id) {
    if (id >= values.size())
        throw std::out_of_range("hir::TranslationUnit: invalid value id");
    return values[id];
}

const Value &TranslationUnit::value(ValueId id) const {
    if (id >= values.size())
        throw std::out_of_range("hir::TranslationUnit: invalid value id");
    return values[id];
}

} // namespace hir
