#pragma once

#include <stdint.h>

// A MOVX write at these code addresses also lands in EP0 OUT (docs/platforms/sh68f90.md). The linker places code around
// absolute data, and 0xA5 is an illegal opcode, so a stray jump in here resets the part.
// clang-format off
#define CODE_HOLE(addr) \
    static const __code __at(addr) uint8_t code_hole_##addr[] = {0xA5, 0xA5, 0xA5, 0xA5, 0xA5, 0xA5, 0xA5, 0xA5, 0xA5}
// clang-format on
