#pragma once

#include <cstdint>
#include <deque>
#include <string>
#include <utility>
#include <variant>

#include "hir/object.hpp"
#include "semantics/type_info.hpp"

namespace hir {

/**
 * HIR constant: created for every literal defined by the user.
 *
 * A constant may hold an integer value, a string value, or the address of a
 * global object.  The latter is a constant only up to target code generation:
 * at that stage it becomes a concrete address.
 */
class Constant {
  public:
    enum class Kind { Integer, String, GlobalAddress };

    struct GlobalAddress {
        Object *object = nullptr;

        bool operator==(const GlobalAddress &other) const {
            return object == other.object;
        }
    };

    using Payload = std::variant<uint64_t, std::string, GlobalAddress>;

    semantics::object_type type;
    Payload payload;
    std::string name;

    Kind kind() const noexcept { return (Kind)payload.index(); }

    bool is_integer() const noexcept { return kind() == Kind::Integer; }
    bool is_string() const noexcept { return kind() == Kind::String; }
    bool is_global_address() const noexcept {
        return kind() == Kind::GlobalAddress;
    }

    uint64_t as_integer() const;
    const std::string &as_string() const;
    const GlobalAddress &as_global_address() const;
    Object *global_object() const;

  private:
    friend class TranslationUnit;

    Constant(
        semantics::object_type type,
        Payload payload,
        std::string name
    ) :
        type(std::move(type)),
        payload(std::move(payload)),
        name(std::move(name)) {}
};

using ConstantList = std::deque<Constant>;

} // namespace hir
