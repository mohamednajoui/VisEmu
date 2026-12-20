#include "core/cpu/disassembler.hpp"
#include <cstdio>

namespace tremu::core {

DisassembledInstruction disassemble_instruction(std::span<const uint8_t> memory, uint16_t pc) {
    if (pc >= memory.size()) {
        return { "EOF", 1 };
    }

    uint8_t op = memory[pc];
    auto get_u8 = [&](size_t offset) -> uint8_t {
        if (pc + offset < memory.size()) return memory[pc + offset];
        return 0;
    };
    auto get_u16 = [&](size_t offset) -> uint16_t {
        uint16_t lo = get_u8(offset);
        uint16_t hi = get_u8(offset + 1);
        return static_cast<uint16_t>((hi << 8) | lo);
    };

    char buf[64];

    if (op == 0xCB) {
        uint8_t cb = get_u8(1);
        static const char* const cb_ops[] = {
            "RLC", "RRC", "RL", "RR", "SLA", "SRA", "SWAP", "SRL"
        };
        static const char* const cb_regs[] = {
            "B", "C", "D", "E", "H", "L", "[HL]", "A"
        };
        uint8_t reg_idx = cb & 0x07;
        if (cb < 0x40) {
            snprintf(buf, sizeof(buf), "%s %s", cb_ops[(cb >> 3) & 7], cb_regs[reg_idx]);
        } else if (cb < 0x80) {
            snprintf(buf, sizeof(buf), "BIT %u, %s", (cb >> 3) & 7, cb_regs[reg_idx]);
        } else if (cb < 0xC0) {
            snprintf(buf, sizeof(buf), "RES %u, %s", (cb >> 3) & 7, cb_regs[reg_idx]);
        } else {
            snprintf(buf, sizeof(buf), "SET %u, %s", (cb >> 3) & 7, cb_regs[reg_idx]);
        }
        return { buf, 2 };
    }

    switch (op) {
        case 0x00: return { "NOP", 1 };
        case 0x01: snprintf(buf, sizeof(buf), "LD BC, $%04X", get_u16(1)); return { buf, 3 };
        case 0x02: return { "LD [BC], A", 1 };
        case 0x03: return { "INC BC", 1 };
        case 0x04: return { "INC B", 1 };
        case 0x05: return { "DEC B", 1 };
        case 0x06: snprintf(buf, sizeof(buf), "LD B, $%02X", get_u8(1)); return { buf, 2 };
        case 0x07: return { "RLCA", 1 };
        case 0x08: snprintf(buf, sizeof(buf), "LD [$%04X], SP", get_u16(1)); return { buf, 3 };
        case 0x09: return { "ADD HL, BC", 1 };
        case 0x0A: return { "LD A, [BC]", 1 };
        case 0x0B: return { "DEC BC", 1 };
        case 0x0C: return { "INC C", 1 };
        case 0x0D: return { "DEC C", 1 };
        case 0x0E: snprintf(buf, sizeof(buf), "LD C, $%02X", get_u8(1)); return { buf, 2 };
        case 0x0F: return { "RRCA", 1 };

        case 0x10: return { "STOP", 2 };
        case 0x11: snprintf(buf, sizeof(buf), "LD DE, $%04X", get_u16(1)); return { buf, 3 };
        case 0x12: return { "LD [DE], A", 1 };
        case 0x13: return { "INC DE", 1 };
        case 0x14: return { "INC D", 1 };
        case 0x15: return { "DEC D", 1 };
        case 0x16: snprintf(buf, sizeof(buf), "LD D, $%02X", get_u8(1)); return { buf, 2 };
        case 0x17: return { "RLA", 1 };
        case 0x18: snprintf(buf, sizeof(buf), "JR $%04X", static_cast<uint16_t>(pc + 2 + static_cast<int8_t>(get_u8(1)))); return { buf, 2 };
        case 0x19: return { "ADD HL, DE", 1 };
        case 0x1A: return { "LD A, [DE]", 1 };
        case 0x1B: return { "DEC DE", 1 };
        case 0x1C: return { "INC E", 1 };
        case 0x1D: return { "DEC E", 1 };
        case 0x1E: snprintf(buf, sizeof(buf), "LD E, $%02X", get_u8(1)); return { buf, 2 };
        case 0x1F: return { "RRA", 1 };

        case 0x20: snprintf(buf, sizeof(buf), "JR NZ, $%04X", static_cast<uint16_t>(pc + 2 + static_cast<int8_t>(get_u8(1)))); return { buf, 2 };
        case 0x21: snprintf(buf, sizeof(buf), "LD HL, $%04X", get_u16(1)); return { buf, 3 };
        case 0x22: return { "LD [HL+], A", 1 };
        case 0x23: return { "INC HL", 1 };
        case 0x24: return { "INC H", 1 };
        case 0x25: return { "DEC H", 1 };
        case 0x26: snprintf(buf, sizeof(buf), "LD H, $%02X", get_u8(1)); return { buf, 2 };
        case 0x27: return { "DAA", 1 };
        case 0x28: snprintf(buf, sizeof(buf), "JR Z, $%04X", static_cast<uint16_t>(pc + 2 + static_cast<int8_t>(get_u8(1)))); return { buf, 2 };
        case 0x29: return { "ADD HL, HL", 1 };
        case 0x2A: return { "LD A, [HL+]", 1 };
        case 0x2B: return { "DEC HL", 1 };
        case 0x2C: return { "INC L", 1 };
        case 0x2D: return { "DEC L", 1 };
        case 0x2E: snprintf(buf, sizeof(buf), "LD L, $%02X", get_u8(1)); return { buf, 2 };
        case 0x2F: return { "CPL", 1 };

        case 0x30: snprintf(buf, sizeof(buf), "JR NC, $%04X", static_cast<uint16_t>(pc + 2 + static_cast<int8_t>(get_u8(1)))); return { buf, 2 };
        case 0x31: snprintf(buf, sizeof(buf), "LD SP, $%04X", get_u16(1)); return { buf, 3 };
        case 0x32: return { "LD [HL-], A", 1 };
        case 0x33: return { "INC SP", 1 };
        case 0x34: return { "INC [HL]", 1 };
        case 0x35: return { "DEC [HL]", 1 };
        case 0x36: snprintf(buf, sizeof(buf), "LD [HL], $%02X", get_u8(1)); return { buf, 2 };
        case 0x37: return { "SCF", 1 };
        case 0x38: snprintf(buf, sizeof(buf), "JR C, $%04X", static_cast<uint16_t>(pc + 2 + static_cast<int8_t>(get_u8(1)))); return { buf, 2 };
        case 0x39: return { "ADD HL, SP", 1 };
        case 0x3A: return { "LD A, [HL-]", 1 };
        case 0x3B: return { "DEC SP", 1 };
        case 0x3C: return { "INC A", 1 };
        case 0x3D: return { "DEC A", 1 };
        case 0x3E: snprintf(buf, sizeof(buf), "LD A, $%02X", get_u8(1)); return { buf, 2 };
        case 0x3F: return { "CCF", 1 };

        // LD B..A
        case 0x76: return { "HALT", 1 };
        case 0x77: return { "LD [HL], A", 1 };
        case 0x78: return { "LD A, B", 1 };
        case 0x79: return { "LD A, C", 1 };
        case 0x7A: return { "LD A, D", 1 };
        case 0x7B: return { "LD A, E", 1 };
        case 0x7C: return { "LD A, H", 1 };
        case 0x7D: return { "LD A, L", 1 };
        case 0x7E: return { "LD A, [HL]", 1 };
        case 0x7F: return { "LD A, A", 1 };

        // ALU A, r
        case 0x80: return { "ADD A, B", 1 };
        case 0x87: return { "ADD A, A", 1 };
        case 0x90: return { "SUB B", 1 };
        case 0x97: return { "SUB A", 1 };
        case 0xA0: return { "AND B", 1 };
        case 0xA7: return { "AND A", 1 };
        case 0xA8: return { "XOR B", 1 };
        case 0xAF: return { "XOR A", 1 };
        case 0xB0: return { "OR B", 1 };
        case 0xB7: return { "OR A", 1 };
        case 0xB8: return { "CP B", 1 };
        case 0xBF: return { "CP A", 1 };

        // Control de flujo
        case 0xC0: return { "RET NZ", 1 };
        case 0xC1: return { "POP BC", 1 };
        case 0xC2: snprintf(buf, sizeof(buf), "JP NZ, $%04X", get_u16(1)); return { buf, 3 };
        case 0xC3: snprintf(buf, sizeof(buf), "JP $%04X", get_u16(1)); return { buf, 3 };
        case 0xC4: snprintf(buf, sizeof(buf), "CALL NZ, $%04X", get_u16(1)); return { buf, 3 };
        case 0xC5: return { "PUSH BC", 1 };
        case 0xC6: snprintf(buf, sizeof(buf), "ADD A, $%02X", get_u8(1)); return { buf, 2 };
        case 0xC7: return { "RST $00", 1 };
        case 0xC8: return { "RET Z", 1 };
        case 0xC9: return { "RET", 1 };
        case 0xCA: snprintf(buf, sizeof(buf), "JP Z, $%04X", get_u16(1)); return { buf, 3 };
        case 0xCC: snprintf(buf, sizeof(buf), "CALL Z, $%04X", get_u16(1)); return { buf, 3 };
        case 0xCD: snprintf(buf, sizeof(buf), "CALL $%04X", get_u16(1)); return { buf, 3 };
        case 0xCE: snprintf(buf, sizeof(buf), "ADC A, $%02X", get_u8(1)); return { buf, 2 };
        case 0xCF: return { "RST $08", 1 };

        case 0xD0: return { "RET NC", 1 };
        case 0xD1: return { "POP DE", 1 };
        case 0xD2: snprintf(buf, sizeof(buf), "JP NC, $%04X", get_u16(1)); return { buf, 3 };
        case 0xD4: snprintf(buf, sizeof(buf), "CALL NC, $%04X", get_u16(1)); return { buf, 3 };
        case 0xD5: return { "PUSH DE", 1 };
        case 0xD6: snprintf(buf, sizeof(buf), "SUB $%02X", get_u8(1)); return { buf, 2 };
        case 0xD7: return { "RST $10", 1 };
        case 0xD8: return { "RET C", 1 };
        case 0xD9: return { "RETI", 1 };
        case 0xDA: snprintf(buf, sizeof(buf), "JP C, $%04X", get_u16(1)); return { buf, 3 };
        case 0xDC: snprintf(buf, sizeof(buf), "CALL C, $%04X", get_u16(1)); return { buf, 3 };
        case 0xDE: snprintf(buf, sizeof(buf), "SBC A, $%02X", get_u8(1)); return { buf, 2 };
        case 0xDF: return { "RST $18", 1 };

        case 0xE0: snprintf(buf, sizeof(buf), "LDH [$FF00+$%02X], A", get_u8(1)); return { buf, 2 };
        case 0xE1: return { "POP HL", 1 };
        case 0xE2: return { "LD [$FF00+C], A", 1 };
        case 0xE5: return { "PUSH HL", 1 };
        case 0xE6: snprintf(buf, sizeof(buf), "AND $%02X", get_u8(1)); return { buf, 2 };
        case 0xE7: return { "RST $20", 1 };
        case 0xE8: snprintf(buf, sizeof(buf), "ADD SP, %d", static_cast<int8_t>(get_u8(1))); return { buf, 2 };
        case 0xE9: return { "JP HL", 1 };
        case 0xEA: snprintf(buf, sizeof(buf), "LD [$%04X], A", get_u16(1)); return { buf, 3 };
        case 0xEE: snprintf(buf, sizeof(buf), "XOR $%02X", get_u8(1)); return { buf, 2 };
        case 0xEF: return { "RST $28", 1 };

        case 0xF0: snprintf(buf, sizeof(buf), "LDH A, [$FF00+$%02X]", get_u8(1)); return { buf, 2 };
        case 0xF1: return { "POP AF", 1 };
        case 0xF2: return { "LD A, [$FF00+C]", 1 };
        case 0xF3: return { "DI", 1 };
        case 0xF5: return { "PUSH AF", 1 };
        case 0xF6: snprintf(buf, sizeof(buf), "OR $%02X", get_u8(1)); return { buf, 2 };
        case 0xF7: return { "RST $30", 1 };
        case 0xF8: snprintf(buf, sizeof(buf), "LD HL, SP+%d", static_cast<int8_t>(get_u8(1))); return { buf, 2 };
        case 0xF9: return { "LD SP, HL", 1 };
        case 0xFA: snprintf(buf, sizeof(buf), "LD A, [$%04X]", get_u16(1)); return { buf, 3 };
        case 0xFB: return { "EI", 1 };
        case 0xFE: snprintf(buf, sizeof(buf), "CP $%02X", get_u8(1)); return { buf, 2 };
        case 0xFF: return { "RST $38", 1 };

        default:
            snprintf(buf, sizeof(buf), "DB $%02X", op);
            return { buf, 1 };
    }
}

} // namespace tremu::core
