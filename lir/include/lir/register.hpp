#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "lir/ids.hpp"

namespace lir {

/**
 * LIR register.
 *
 * Physical and virtual registers are represented by the same class.  The
 * register id uniquely identifies the register: ids below 16 are the physical
 * registers from the target ABI, and ids greater than 15 are virtual
 * registers created during LIR construction.  Virtual registers are numbered
 * with zero-based virtual indices, so the first virtual register has id 16
 * and is printed as `v0`.
 */
class Register {
  public:
    enum class Physical : uint32_t {
        Zero = 0,
        Ra = 1,
        Sp = 2,
        Bp = 3,
        A0 = 4,
        A1 = 5,
        A2 = 6,
        A3 = 7,
        T0 = 8,
        T1 = 9,
        T2 = 10,
        T3 = 11,
        S0 = 12,
        S1 = 13,
        S2 = 14,
        S3 = 15,
    };

    static constexpr RegisterId physical_count = physical_register_count;
    static constexpr RegisterId first_virtual_id = first_virtual_register_id;

    Register() = default;

    static Register physical(Physical reg);
    static Register virtual_register(uint32_t virtual_index);
    static Register from_id(RegisterId id);

    bool valid() const noexcept { return id_ != invalid_register_id; }
    RegisterId id() const noexcept { return id_; }

    bool is_physical() const noexcept {
        return id_ < first_virtual_register_id;
    }
    bool is_virtual() const noexcept {
        return valid() && id_ >= first_virtual_register_id;
    }
    bool is_zero() const noexcept { return id_ == 0; }

    Physical as_physical() const;
    uint32_t virtual_index() const;

    /** Assembly spelling: physical name, or `v<index>` for virtual registers.
     */
    std::string str() const;

    static std::string_view physical_name(Physical reg) noexcept;

    friend bool operator==(const Register &, const Register &) = default;
    friend auto operator<=>(const Register &, const Register &) = default;

  private:
    explicit Register(RegisterId id) : id_(id) {}

    RegisterId id_ = invalid_register_id;
};

} // namespace lir
