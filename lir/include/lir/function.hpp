#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "lir/instruction.hpp"

namespace lir {

/** LIR function: a flat instruction sequence with a fixed frame size. */
struct Function {
    std::string name;
    std::vector<Instruction> instructions;
    uint64_t frame_size = 0;
};

} // namespace lir
