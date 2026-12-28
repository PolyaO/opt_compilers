#include "lir/register.hpp"

#include <array>
#include <stdexcept>
#include <string>

namespace lir {

namespace {

constexpr std::array<std::string_view, physical_register_count> physical_names =
    {
        "zero",
        "ra",
        "sp",
        "bp",
        "a0",
        "a1",
        "a2",
        "a3",
        "t0",
        "t1",
        "t2",
        "t3",
        "s0",
        "s1",
        "s2",
        "s3",
};

} // namespace

Register Register::physical(Physical reg) {
    RegisterId id = (RegisterId)reg;
    if (id >= physical_register_count)
        throw std::invalid_argument("lir::Register: invalid physical register");
    return Register(id);
}

Register Register::virtual_register(uint32_t virtual_index) {
    if (virtual_index > invalid_register_id - first_virtual_register_id - 1)
        throw std::overflow_error(
            "lir::Register: virtual register index overflow"
        );
    return Register(first_virtual_register_id + virtual_index);
}

Register Register::from_id(RegisterId id) {
    if (id == invalid_register_id) return Register();
    if (id < first_virtual_register_id) return physical((Physical)id);
    return Register(id);
}

Register::Physical Register::as_physical() const {
    if (!is_physical())
        throw std::logic_error("lir::Register: register is not physical");
    return (Physical)id_;
}

uint32_t Register::virtual_index() const {
    if (!is_virtual())
        throw std::logic_error("lir::Register: register is not virtual");
    return id_ - first_virtual_register_id;
}

std::string Register::str() const {
    if (!valid()) return "<invalid>";
    if (is_physical()) return std::string(physical_name(as_physical()));
    return "v" + std::to_string(virtual_index());
}

std::string_view Register::physical_name(Physical reg) noexcept {
    RegisterId id = (RegisterId)reg;
    if (id >= physical_register_count) return {};
    return physical_names[id];
}

} // namespace lir
