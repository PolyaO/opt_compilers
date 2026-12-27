#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace lir {

/** Physical registers of the target ABI. */
enum class PhysicalRegister : uint8_t {
    Zero,
    Ra,
    Sp,
    Fp,
    Gp,
    A0,
    A1,
    A2,
    A3,
    T0,
    T1,
    T2,
    T3,
    S0,
    S1,
    S2,
};

inline std::string_view physical_register_name(PhysicalRegister reg) noexcept {
    switch (reg) {
    case PhysicalRegister::Zero: return "zero";
    case PhysicalRegister::Ra: return "ra";
    case PhysicalRegister::Sp: return "sp";
    case PhysicalRegister::Fp: return "fp";
    case PhysicalRegister::Gp: return "gp";
    case PhysicalRegister::A0: return "a0";
    case PhysicalRegister::A1: return "a1";
    case PhysicalRegister::A2: return "a2";
    case PhysicalRegister::A3: return "a3";
    case PhysicalRegister::T0: return "t0";
    case PhysicalRegister::T1: return "t1";
    case PhysicalRegister::T2: return "t2";
    case PhysicalRegister::T3: return "t3";
    case PhysicalRegister::S0: return "s0";
    case PhysicalRegister::S1: return "s1";
    case PhysicalRegister::S2: return "s2";
    }
    return "?";
}

/**
 * A LIR register: either a virtual register (before register allocation) or
 * one of the fixed physical registers used by the calling convention.
 */
class Register {
  public:
    enum class Kind : uint8_t { Virtual, Physical };

    static Register virtual_register(uint32_t id) {
        Register reg;
        reg.kind_ = Kind::Virtual;
        reg.virtual_id_ = id;
        return reg;
    }

    static Register physical(PhysicalRegister physical) {
        Register reg;
        reg.kind_ = Kind::Physical;
        reg.physical_ = physical;
        return reg;
    }

    Kind kind() const noexcept { return kind_; }
    bool is_virtual() const noexcept { return kind_ == Kind::Virtual; }
    bool is_physical() const noexcept { return kind_ == Kind::Physical; }

    uint32_t virtual_id() const noexcept { return virtual_id_; }
    PhysicalRegister physical_register() const noexcept { return physical_; }

    std::string repr() const {
        if (is_virtual()) return "v" + std::to_string(virtual_id_);
        return std::string(physical_register_name(physical_));
    }

    friend bool operator==(const Register &, const Register &) = default;

  private:
    Kind kind_ = Kind::Virtual;
    uint32_t virtual_id_ = 0;
    PhysicalRegister physical_ = PhysicalRegister::Zero;
};

} // namespace lir
