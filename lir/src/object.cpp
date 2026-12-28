#include "lir/object.hpp"

#include <stdexcept>
#include <utility>

namespace lir {

GlobalObject::GlobalObject(
    std::string name,
    size_t size,
    size_t alignment,
    std::vector<uint8_t> initial_data,
    Symbol symbol
) :
    name_(std::move(name)), size_(size), alignment_(alignment),
    initial_data_(std::move(initial_data)), symbol_(std::move(symbol)) {
    if (name_.empty())
        throw std::invalid_argument("lir::GlobalObject: name cannot be empty");
    if (alignment_ == 0 || (alignment_ & (alignment_ - 1)) != 0)
        throw std::invalid_argument(
            "lir::GlobalObject: alignment must be a power of two"
        );
    if (initial_data_.size() > size_)
        throw std::invalid_argument(
            "lir::GlobalObject: initial data exceeds object size"
        );
}

} // namespace lir
