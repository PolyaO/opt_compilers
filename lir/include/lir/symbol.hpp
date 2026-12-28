#pragma once

#include <cstdint>
#include <string>

namespace lir {

/**
 * Symbolic name of a global object, string constant or function.  The
 * concrete address of a symbol is assigned at the data/code placement stage.
 */
class Symbol {
  public:
    enum class Kind : uint8_t {
        GlobalObject,
        StringConstant,
        Function,
    };

    Symbol() = default;
    Symbol(std::string name, Kind kind);

    bool valid() const noexcept { return !name_.empty(); }
    const std::string &name() const noexcept { return name_; }
    Kind kind() const noexcept { return kind_; }

    bool is_global_object() const noexcept {
        return kind_ == Kind::GlobalObject;
    }
    bool is_string_constant() const noexcept {
        return kind_ == Kind::StringConstant;
    }
    bool is_function() const noexcept { return kind_ == Kind::Function; }

    friend bool operator==(const Symbol &, const Symbol &) = default;
    friend auto operator<=>(const Symbol &, const Symbol &) = default;

  private:
    std::string name_;
    Kind kind_ = Kind::GlobalObject;
};

} // namespace lir
