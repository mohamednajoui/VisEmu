#pragma once

#include "core/types.hpp"
#include <string>
#include <span>

namespace tremu::core {

struct DisassembledInstruction {
    std::string mnemonic;
    uint8_t length = 1;
};

DisassembledInstruction disassemble_instruction(std::span<const uint8_t> memory, uint16_t pc);

} // namespace tremu::core
