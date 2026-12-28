#include "lir/symbol.hpp"

#include <stdexcept>
#include <utility>

namespace lir {

Symbol::Symbol(std::string name, Kind kind) :
    name_(std::move(name)), kind_(kind) {
    if (name_.empty())
        throw std::invalid_argument("lir::Symbol: symbol name cannot be empty");
}

} // namespace lir
