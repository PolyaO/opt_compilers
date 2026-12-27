#pragma once

#include <cstdint>
#include <deque>
#include <iosfwd>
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
 * and all values associated with them, as well as temporary objects and
 * temporary values bound to them.  Objects, temporary objects, constants and
 * functions are stored in deques; references and pointers to their elements
 * remain stable while the translation unit grows.  A translation unit is
 * expected to be created through unique_ptr and is therefore neither copyable
 * nor movable.
 */
class TranslationUnit {
  public:
    TranslationUnit() = default;
    explicit TranslationUnit(const semantics::TypeTable &type_table) :
        type_table_(&type_table) {}
    TranslationUnit(const TranslationUnit &) = delete;
    TranslationUnit &operator=(const TranslationUnit &) = delete;
    TranslationUnit(TranslationUnit &&) = delete;
    TranslationUnit &operator=(TranslationUnit &&) = delete;

    std::deque<Value> values;
    ObjectList objects;
    ObjectList temporary_objects;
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
    Function *
    add_function(const semantics::object_type &type, std::string name = {});
    ValueId
    create_function(const semantics::object_type &type, std::string name = {});

    /** Create a temporary object of the given type and its bound value. */
    ValueId create_temporary(const semantics::object_type &type);

    Value &value(ValueId id);
    const Value &value(ValueId id) const;

    /**
     * Print a deterministic human-readable representation of the translation
     * unit to `out`.  Temporary values are listed together with the type of
     * their bound temporary objects.  If the unit was created without a type
     * table, type names fall back to an internal `type#<id>` notation.
     */
    void dump(std::ostream &out) const;

  private:
    const semantics::TypeTable *type_table_ = nullptr;
};

} // namespace hir
