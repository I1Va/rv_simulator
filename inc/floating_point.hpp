#pragma once

#include "instruction.hpp"

namespace rv {

struct FloatingResult {
    uint32_t bits;
    uint32_t flags = 0;
};

FloatingResult execute_floating(InstructionType type, uint8_t rm,
                                uint32_t lhs, uint32_t rhs, uint32_t third);

}
