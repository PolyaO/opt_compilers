#pragma once

#include <cstdint>
#include <limits>

namespace lir {

// Unified register identifier.  Physical registers occupy ids [0, 16), while
// virtual registers use ids starting at 16 (i.e. id > 15).
using RegisterId = uint32_t;

inline constexpr RegisterId physical_register_count = 16;

inline constexpr RegisterId first_virtual_register_id = physical_register_count;

inline constexpr RegisterId invalid_register_id =
    std::numeric_limits<RegisterId>::max();

} // namespace lir
