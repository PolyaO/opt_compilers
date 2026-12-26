#pragma once

#include <deque>
#include <string>
#include <utility>

#include "semantics/type_info.hpp"

namespace hir {

/**
 * HIR object: a unit of memory created for a user-defined declaration.
 * The object has no concrete address yet; it is assumed to be assigned at a
 * later compilation stage.  Its type label is the object_type of the
 * corresponding declaration.
 */
class Object {
  public:
    semantics::object_type type;
    std::string name;
    bool is_global = false;

  private:
    friend class TranslationUnit;

    Object(semantics::object_type type, std::string name, bool is_global) :
        type(std::move(type)),
        name(std::move(name)),
        is_global(is_global) {}
};

using ObjectList = std::deque<Object>;

} // namespace hir
