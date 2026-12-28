#include "lir/constant.hpp"

#include <stdexcept>
#include <utility>

namespace lir {

StringConstant::StringConstant(
    std::string name, std::string value, Symbol symbol
) :
    name_(std::move(name)),
    value_(std::move(value)),
    symbol_(std::move(symbol)) {
    if (name_.empty())
        throw std::invalid_argument(
            "lir::StringConstant: name cannot be empty"
        );
}

std::string StringConstant::data() const {
    std::string result = value_;
    result.push_back('\0');
    return result;
}

} // namespace lir
