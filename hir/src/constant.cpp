#include "hir/constant.hpp"

#include <stdexcept>

namespace hir {

uint64_t Constant::as_integer() const {
    const auto *value = std::get_if<uint64_t>(&payload);
    if (value == nullptr)
        throw std::logic_error("hir::Constant: value is not an integer");
    return *value;
}

const std::string &Constant::as_string() const {
    const auto *value = std::get_if<std::string>(&payload);
    if (value == nullptr)
        throw std::logic_error("hir::Constant: value is not a string");
    return *value;
}

const Constant::GlobalAddress &Constant::as_global_address() const {
    const auto *value = std::get_if<GlobalAddress>(&payload);
    if (value == nullptr)
        throw std::logic_error(
            "hir::Constant: value is not a global object address"
        );
    return *value;
}

Object *Constant::global_object() const {
    return as_global_address().object;
}

} // namespace hir
