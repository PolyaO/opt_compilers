#pragma once

#include <string>

namespace lir {

/**
 * Symbolic name of a position in an instruction sequence.  Labels are local
 * to a function and are used by branch and jump instructions.
 */
class Label {
  public:
    Label() = default;
    explicit Label(std::string name);

    bool valid() const noexcept { return !name_.empty(); }
    const std::string &name() const noexcept { return name_; }

    friend bool operator==(const Label &, const Label &) = default;
    friend auto operator<=>(const Label &, const Label &) = default;

  private:
    std::string name_;
};

} // namespace lir
