#pragma once

#include <cstdint>
#include <deque>
#include <string>

#include "hir/constant.hpp"
#include "hir/function.hpp"
#include "hir/ids.hpp"
#include "hir/object.hpp"
#include "hir/value.hpp"
#include "semantics/type_info.hpp"

namespace hir {

/**
 * HIR translation unit.
 *
 * The translation unit owns all HIR entities (objects, constants, functions)
 * and all values associated with them, as well as temporary values.  Objects,
 * constants and functions are stored in deques; references and pointers to
 * their elements remain stable while the translation unit grows.  A
 * translation unit is expected to be created through unique_ptr and is
 * therefore neither copyable nor movable.
 */
class TranslationUnit {
  public:
    TranslationUnit() = default;
    TranslationUnit(const TranslationUnit &) = delete;
    TranslationUnit &operator=(const TranslationUnit &) = delete;
    TranslationUnit(TranslationUnit &&) = delete;
    TranslationUnit &operator=(TranslationUnit &&) = delete;

    std::deque<Value> values;
    ObjectList objects;
    ConstantList constants;
    FunctionList functions;

    // ------------------------------------------------------------------
    // Entity creation.
    //
    // add_* methods return a pointer to the created entity.
    // create_* methods implement the `object` and `const` HIR operations and
    // return the value associated with the created entity.
    // ------------------------------------------------------------------

    Object *add_object(
        const semantics::object_type &type,
        std::string name = {},
        bool is_global = false
    );
    ValueId create_object(
        const semantics::object_type &type,
        std::string name = {},
        bool is_global = false
    );
    Object *add_global_object(
        const semantics::object_type &type, std::string name = {}
    );
    ValueId create_global_object(
        const semantics::object_type &type, std::string name = {}
    );

    Constant *add_constant(
        const semantics::object_type &type,
        Constant::Payload payload,
        std::string name = {}
    );
    ValueId create_constant(
        const semantics::object_type &type,
        Constant::Payload payload,
        std::string name = {}
    );

    ValueId create_integer_constant(
        const semantics::object_type &type,
        uint64_t value,
        std::string name = {}
    );
    ValueId create_string_constant(
        const semantics::object_type &type,
        std::string value,
        std::string name = {}
    );
    ValueId create_address_constant(
        const semantics::object_type &type,
        Object *global_object,
        std::string name = {}
    );
    ValueId create_address_constant(
        const semantics::object_type &type,
        ValueId global_object_value,
        std::string name = {}
    );

    /**
     * Register a function during translation unit initialization.
     * Function objects cannot be created by the `object` operation.
     */
    Function *add_function(
        const semantics::object_type &type, std::string name = {}
    );
    ValueId create_function(
        const semantics::object_type &type, std::string name = {}
    );

    /** Create an unbound temporary value. */
    ValueId create_temporary();

    Value &value(ValueId id);
    const Value &value(ValueId id) const;
};

} // namespace hir
