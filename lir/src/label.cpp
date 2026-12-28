#include "lir/label.hpp"

#include <stdexcept>
#include <utility>

namespace lir {

Label::Label(std::string name) : name_(std::move(name)) {
    if (name_.empty())
        throw std::invalid_argument("lir::Label: label name cannot be empty");
}

} // namespace lir
