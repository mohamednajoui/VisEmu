#include "core/cpu/cpu.hpp"
#include <iostream>

namespace tremu::core {

Cpu::Cpu(Bus& bus)
    : m_bus(bus) {
    reset();
}

void Cpu::reset() noexcept {
    m_reg.init_dmg_post_boot();
    m_ime = false;
    m_ime_pending = false;
    m_halted = false;
    m_halt_bug = false;
}

void Cpu::advance(u32 cycles) {
    m_bus.tick(cycles);
    m_instruction_cycles += cycles;
}

u8 Cpu::read_cycle(u16 address) {
    advance(4);
    return m_bus.read_byte(address);
}

void Cpu::write_cycle(u16 address, u8 value) {
    advance(4);
    m_bus.write_byte(address, value);
}

u8 Cpu::fetch_byte() {
    u8 byte = read_cycle(m_reg.pc);
    if (m_halt_bug) {
        // amb el bug de HALT el PC no suma 1 a la primera lectura i repeteix el byte
        m_halt_bug = false;
    } else {
        m_reg.pc++;
    }
    return byte;
}

u16 Cpu::fetch_word() {
    u8 low  = fetch_byte();
    u8 high = fetch_byte();
    return static_cast<u16>((high << 8) | low);
}

void Cpu::push16(u16 val) {
    advance(4);
    m_reg.sp--;
    write_cycle(m_reg.sp, static_cast<u8>(val >> 8));
    m_reg.sp--;
    write_cycle(m_reg.sp, static_cast<u8>(val & 0xFF));
}

u16 Cpu::pop16() {
    u8 low = read_cycle(m_reg.sp++);
    u8 high = read_cycle(m_reg.sp++);
    return static_cast<u16>((high << 8) | low);
}

u32 Cpu::handle_interrupts() {
    u8 pending = m_bus.get_ie() & m_bus.get_if() & 0x1F;
    if (pending == 0) {
        return 0;
    }

    // si està en HALT, qualsevol interrupció pendent la desperta encara que IME estigui a 0
    if (m_halted) {
        m_halted = false;
    }

    if (!m_ime) {
        return 0;
    }

    // la que té el bit més baix té més prioritat (VBlank abans que LCD, timer, etc)
    for (u8 bit = 0; bit < 5; ++bit) {
        if (test_bit(pending, bit)) {
            m_ime = false;
            u8 if_reg = m_bus.get_if();
            reset_bit(if_reg, bit);
            m_bus.set_if(if_reg);

            advance(4);
            push16(m_reg.pc);
            m_reg.pc = static_cast<u16>(0x0040 + (bit * 8));
            return 20; // atendre una interrupció costa 20 cicles T (5 cicles M)
        }
    }

    return 0;
}

u32 Cpu::step() {
    m_instruction_cycles = 0;
    // primer mirem interrupcions pendents
    u32 interrupt_cycles = handle_interrupts();
    if (interrupt_cycles > 0) {
        advance(interrupt_cycles - m_instruction_cycles);
        return interrupt_cycles;
    }

    if (m_halted) {
        advance(4);
        return 4; // en repòs gastem 1 cicle M esperant interrupció
    }

    // EI no activa les interrupcions fins després de la següent instrucció
    bool activate_ime = false;
    if (m_ime_pending) {
        m_ime_pending = false;
        activate_ime = true;
    }

    // llegim i executem l'opcode
    u8 opcode = fetch_byte();
    u32 cycles = execute_opcode(opcode);
    if (m_instruction_cycles < cycles) advance(cycles - m_instruction_cycles);

    if (activate_ime) {
        m_ime = true;
    }

    return m_instruction_cycles;
}

// auxiliars ALU de 8 bits
void Cpu::alu_add(u8 val) {
    u32 res = m_reg.a + val;
    bool h = ((m_reg.a & 0x0F) + (val & 0x0F)) > 0x0F;
    bool c = res > 0xFF;
    m_reg.a = static_cast<u8>(res);
    m_reg.set_flags(m_reg.a == 0, false, h, c);
}

void Cpu::alu_adc(u8 val) {
    u8 carry = m_reg.flag_c() ? 1 : 0;
    u32 res = m_reg.a + val + carry;
    bool h = ((m_reg.a & 0x0F) + (val & 0x0F) + carry) > 0x0F;
    bool c = res > 0xFF;
    m_reg.a = static_cast<u8>(res);
    m_reg.set_flags(m_reg.a == 0, false, h, c);
}

void Cpu::alu_sub(u8 val) {
    bool h = (m_reg.a & 0x0F) < (val & 0x0F);
    bool c = m_reg.a < val;
    m_reg.a -= val;
    m_reg.set_flags(m_reg.a == 0, true, h, c);
}

void Cpu::alu_sbc(u8 val) {
    u8 carry = m_reg.flag_c() ? 1 : 0;
    int res = m_reg.a - val - carry;
    bool h = (m_reg.a & 0x0F) < ((val & 0x0F) + carry);
    bool c = res < 0;
    m_reg.a = static_cast<u8>(res);
    m_reg.set_flags(m_reg.a == 0, true, h, c);
}

void Cpu::alu_and(u8 val) {
    m_reg.a &= val;
    m_reg.set_flags(m_reg.a == 0, false, true, false);
}

void Cpu::alu_xor(u8 val) {
    m_reg.a ^= val;
    m_reg.set_flags(m_reg.a == 0, false, false, false);
}

void Cpu::alu_or(u8 val) {
    m_reg.a |= val;
    m_reg.set_flags(m_reg.a == 0, false, false, false);
}

void Cpu::alu_cp(u8 val) {
    bool h = (m_reg.a & 0x0F) < (val & 0x0F);
    bool c = m_reg.a < val;
    m_reg.set_flags(m_reg.a == val, true, h, c);
}

u8 Cpu::alu_inc(u8 val) {
    u8 res = val + 1;
    m_reg.set_flag_z(res == 0);
    m_reg.set_flag_n(false);
    m_reg.set_flag_h((val & 0x0F) == 0x0F);
    return res;
}

u8 Cpu::alu_dec(u8 val) {
    u8 res = val - 1;
    m_reg.set_flag_z(res == 0);
    m_reg.set_flag_n(true);
    m_reg.set_flag_h((val & 0x0F) == 0x00);
    return res;
}

// auxiliars per instruccions CB
u8 Cpu::cb_rlc(u8 val) {
    bool c = test_bit(val, 7);
    u8 res = static_cast<u8>((val << 1) | (c ? 1 : 0));
    m_reg.set_flags(res == 0, false, false, c);
    return res;
}

u8 Cpu::cb_rrc(u8 val) {
    bool c = test_bit(val, 0);
    u8 res = static_cast<u8>((val >> 1) | (c ? 0x80 : 0));
    m_reg.set_flags(res == 0, false, false, c);
    return res;
}

u8 Cpu::cb_rl(u8 val) {
    bool old_c = m_reg.flag_c();
    bool c = test_bit(val, 7);
    u8 res = static_cast<u8>((val << 1) | (old_c ? 1 : 0));
    m_reg.set_flags(res == 0, false, false, c);
    return res;
}

u8 Cpu::cb_rr(u8 val) {
    bool old_c = m_reg.flag_c();
    bool c = test_bit(val, 0);
    u8 res = static_cast<u8>((val >> 1) | (old_c ? 0x80 : 0));
    m_reg.set_flags(res == 0, false, false, c);
    return res;
}

u8 Cpu::cb_sla(u8 val) {
    bool c = test_bit(val, 7);
    u8 res = static_cast<u8>(val << 1);
    m_reg.set_flags(res == 0, false, false, c);
    return res;
}

u8 Cpu::cb_sra(u8 val) {
    bool c = test_bit(val, 0);
    u8 res = static_cast<u8>((val >> 1) | (val & 0x80));
    m_reg.set_flags(res == 0, false, false, c);
    return res;
}

u8 Cpu::cb_swap(u8 val) {
    u8 res = static_cast<u8>((val << 4) | (val >> 4));
    m_reg.set_flags(res == 0, false, false, false);
    return res;
}

u8 Cpu::cb_srl(u8 val) {
    bool c = test_bit(val, 0);
    u8 res = static_cast<u8>(val >> 1);
    m_reg.set_flags(res == 0, false, false, c);
    return res;
}

u32 Cpu::execute_cb_opcode(u8 cb_opcode) {
    u8 reg_idx = cb_opcode & 0x07;
    u8 bit     = (cb_opcode >> 3) & 0x07;
    u8 op      = (cb_opcode >> 6) & 0x03;

    // valor d'origen
    u8 val = 0;
    switch (reg_idx) {
        case 0: val = m_reg.b; break;
        case 1: val = m_reg.c; break;
        case 2: val = m_reg.d; break;
        case 3: val = m_reg.e; break;
        case 4: val = m_reg.h; break;
        case 5: val = m_reg.l; break;
        case 6: val = read_cycle(m_reg.hl()); break;
        case 7: val = m_reg.a; break;
    }

    u8 result = val;

    if (op == 0) {
        // Shift / Rotate
        switch (bit) {
            case 0: result = cb_rlc(val); break;
            case 1: result = cb_rrc(val); break;
            case 2: result = cb_rl(val); break;
            case 3: result = cb_rr(val); break;
            case 4: result = cb_sla(val); break;
            case 5: result = cb_sra(val); break;
            case 6: result = cb_swap(val); break;
            case 7: result = cb_srl(val); break;
        }
    } else if (op == 1) {
        // BIT b, r
        m_reg.set_flag_z(!test_bit(val, bit));
        m_reg.set_flag_n(false);
        m_reg.set_flag_h(true);
        return (reg_idx == 6) ? 12 : 8;
    } else if (op == 2) {
        // RES b, r
        result = val & ~(1 << bit);
    } else if (op == 3) {
        // SET b, r
        result = val | (1 << bit);
    }

    // escriure el resultat al seu lloc
    switch (reg_idx) {
        case 0: m_reg.b = result; break;
        case 1: m_reg.c = result; break;
        case 2: m_reg.d = result; break;
        case 3: m_reg.e = result; break;
        case 4: m_reg.h = result; break;
        case 5: m_reg.l = result; break;
        case 6: write_cycle(m_reg.hl(), result); break;
        case 7: m_reg.a = result; break;
    }

    return (reg_idx == 6) ? 16 : 8;
}

u32 Cpu::execute_opcode(u8 opcode) {
    switch (opcode) {
        // NOP
        case 0x00: return 4;

        // LD rr, d16
        case 0x01: m_reg.set_bc(fetch_word()); return 12;
        case 0x11: m_reg.set_de(fetch_word()); return 12;
        case 0x21: m_reg.set_hl(fetch_word()); return 12;
        case 0x31: m_reg.sp = fetch_word(); return 12;

        // LD (rr), A
        case 0x02: write_cycle(m_reg.bc(), m_reg.a); return 8;
        case 0x12: write_cycle(m_reg.de(), m_reg.a); return 8;
        case 0x22: write_cycle(m_reg.hl(), m_reg.a); m_reg.set_hl(m_reg.hl() + 1); return 8; // LD (HL+), A
        case 0x32: write_cycle(m_reg.hl(), m_reg.a); m_reg.set_hl(m_reg.hl() - 1); return 8; // LD (HL-), A

        // LD A, (rr)
        case 0x0A: m_reg.a = read_cycle(m_reg.bc()); return 8;
        case 0x1A: m_reg.a = read_cycle(m_reg.de()); return 8;
        case 0x2A: m_reg.a = read_cycle(m_reg.hl()); m_reg.set_hl(m_reg.hl() + 1); return 8; // LD A, (HL+)
        case 0x3A: m_reg.a = read_cycle(m_reg.hl()); m_reg.set_hl(m_reg.hl() - 1); return 8; // LD A, (HL-)

        // INC rr
        case 0x03: m_reg.set_bc(m_reg.bc() + 1); return 8;
        case 0x13: m_reg.set_de(m_reg.de() + 1); return 8;
        case 0x23: m_reg.set_hl(m_reg.hl() + 1); return 8;
        case 0x33: m_reg.sp++; return 8;

        // DEC rr
        case 0x0B: m_reg.set_bc(m_reg.bc() - 1); return 8;
        case 0x1B: m_reg.set_de(m_reg.de() - 1); return 8;
        case 0x2B: m_reg.set_hl(m_reg.hl() - 1); return 8;
        case 0x3B: m_reg.sp--; return 8;

        // INC r
        case 0x04: m_reg.b = alu_inc(m_reg.b); return 4;
        case 0x0C: m_reg.c = alu_inc(m_reg.c); return 4;
        case 0x14: m_reg.d = alu_inc(m_reg.d); return 4;
        case 0x1C: m_reg.e = alu_inc(m_reg.e); return 4;
        case 0x24: m_reg.h = alu_inc(m_reg.h); return 4;
        case 0x2C: m_reg.l = alu_inc(m_reg.l); return 4;
        case 0x34: {
            u8 val = read_cycle(m_reg.hl());
            write_cycle(m_reg.hl(), alu_inc(val));
            return 12;
        }
        case 0x3C: m_reg.a = alu_inc(m_reg.a); return 4;

        // DEC r
        case 0x05: m_reg.b = alu_dec(m_reg.b); return 4;
        case 0x0D: m_reg.c = alu_dec(m_reg.c); return 4;
        case 0x15: m_reg.d = alu_dec(m_reg.d); return 4;
        case 0x1D: m_reg.e = alu_dec(m_reg.e); return 4;
        case 0x25: m_reg.h = alu_dec(m_reg.h); return 4;
        case 0x2D: m_reg.l = alu_dec(m_reg.l); return 4;
        case 0x35: {
            u8 val = read_cycle(m_reg.hl());
            write_cycle(m_reg.hl(), alu_dec(val));
            return 12;
        }
        case 0x3D: m_reg.a = alu_dec(m_reg.a); return 4;

        // LD r, d8
        case 0x06: m_reg.b = fetch_byte(); return 8;
        case 0x0E: m_reg.c = fetch_byte(); return 8;
        case 0x16: m_reg.d = fetch_byte(); return 8;
        case 0x1E: m_reg.e = fetch_byte(); return 8;
        case 0x26: m_reg.h = fetch_byte(); return 8;
        case 0x2E: m_reg.l = fetch_byte(); return 8;
        case 0x36: write_cycle(m_reg.hl(), fetch_byte()); return 12;
        case 0x3E: m_reg.a = fetch_byte(); return 8;

        // rotacions de l'acumulador
        case 0x07: { // RLCA
            bool c = test_bit(m_reg.a, 7);
            m_reg.a = static_cast<u8>((m_reg.a << 1) | (c ? 1 : 0));
            m_reg.set_flags(false, false, false, c);
            return 4;
        }
        case 0x0F: { // RRCA
            bool c = test_bit(m_reg.a, 0);
            m_reg.a = static_cast<u8>((m_reg.a >> 1) | (c ? 0x80 : 0));
            m_reg.set_flags(false, false, false, c);
            return 4;
        }
        case 0x17: { // RLA
            bool old_c = m_reg.flag_c();
            bool c = test_bit(m_reg.a, 7);
            m_reg.a = static_cast<u8>((m_reg.a << 1) | (old_c ? 1 : 0));
            m_reg.set_flags(false, false, false, c);
            return 4;
        }
        case 0x1F: { // RRA
            bool old_c = m_reg.flag_c();
            bool c = test_bit(m_reg.a, 0);
            m_reg.a = static_cast<u8>((m_reg.a >> 1) | (old_c ? 0x80 : 0));
            m_reg.set_flags(false, false, false, c);
            return 4;
        }

        // LD (a16), SP
        case 0x08: {
            u16 addr = fetch_word();
            write_cycle(addr, static_cast<u8>(m_reg.sp));
            write_cycle(static_cast<u16>(addr + 1), static_cast<u8>(m_reg.sp >> 8));
            return 20;
        }

        // ADD HL, rr
        case 0x09:
        case 0x19:
        case 0x29:
        case 0x39: {
            u16 val = 0;
            if (opcode == 0x09) val = m_reg.bc();
            else if (opcode == 0x19) val = m_reg.de();
            else if (opcode == 0x29) val = m_reg.hl();
            else if (opcode == 0x39) val = m_reg.sp;

            u32 res = m_reg.hl() + val;
            bool h = ((m_reg.hl() & 0x0FFF) + (val & 0x0FFF)) > 0x0FFF;
            bool c = res > 0xFFFF;
            m_reg.set_hl(static_cast<u16>(res));
            m_reg.set_flag_n(false);
            m_reg.set_flag_h(h);
            m_reg.set_flag_c(c);
            return 8;
        }

        // STOP
        case 0x10: {
            ++m_reg.pc; // STOP ocupa 2 bytes i 1 cicle M
            return 4;
        }

        // salt relatiu JR r8
        case 0x18: {
            i8 offset = static_cast<i8>(fetch_byte());
            m_reg.pc = static_cast<u16>(m_reg.pc + offset);
            return 12;
        }
        case 0x20: { // JR NZ, r8
            i8 offset = static_cast<i8>(fetch_byte());
            if (!m_reg.flag_z()) {
                m_reg.pc = static_cast<u16>(m_reg.pc + offset);
                return 12;
            }
            return 8;
        }
        case 0x28: { // JR Z, r8
            i8 offset = static_cast<i8>(fetch_byte());
            if (m_reg.flag_z()) {
                m_reg.pc = static_cast<u16>(m_reg.pc + offset);
                return 12;
            }
            return 8;
        }
        case 0x30: { // JR NC, r8
            i8 offset = static_cast<i8>(fetch_byte());
            if (!m_reg.flag_c()) {
                m_reg.pc = static_cast<u16>(m_reg.pc + offset);
                return 12;
            }
            return 8;
        }
        case 0x38: { // JR C, r8
            i8 offset = static_cast<i8>(fetch_byte());
            if (m_reg.flag_c()) {
                m_reg.pc = static_cast<u16>(m_reg.pc + offset);
                return 12;
            }
            return 8;
        }

        // DAA
        case 0x27: {
            if (!m_reg.flag_n()) {
                if (m_reg.flag_c() || m_reg.a > 0x99) {
                    m_reg.a += 0x60;
                    m_reg.set_flag_c(true);
                }
                if (m_reg.flag_h() || (m_reg.a & 0x0F) > 0x09) {
                    m_reg.a += 0x06;
                }
            } else {
                if (m_reg.flag_c()) {
                    m_reg.a -= 0x60;
                }
                if (m_reg.flag_h()) {
                    m_reg.a -= 0x06;
                }
            }
            m_reg.set_flag_z(m_reg.a == 0);
            m_reg.set_flag_h(false);
            return 4;
        }

        // CPL
        case 0x2F: {
            m_reg.a = ~m_reg.a;
            m_reg.set_flag_n(true);
            m_reg.set_flag_h(true);
            return 4;
        }

        // SCF
        case 0x37: {
            m_reg.set_flag_n(false);
            m_reg.set_flag_h(false);
            m_reg.set_flag_c(true);
            return 4;
        }

        // CCF
        case 0x3F: {
            m_reg.set_flag_n(false);
            m_reg.set_flag_h(false);
            m_reg.set_flag_c(!m_reg.flag_c());
            return 4;
        }

        // HALT
        case 0x76: {
            u8 pending = m_bus.get_ie() & m_bus.get_if() & 0x1F;
            if (!m_ime && pending != 0) {
                // bug de HALT: el PC no incrementa a la següent lectura
                m_halt_bug = true;
            } else {
                m_halted = true;
            }
            return 4;
        }

        // bloc LD r, r' (0x40 - 0x7F)
        case 0x40: return 4; // LD B, B
        case 0x41: m_reg.b = m_reg.c; return 4;
        case 0x42: m_reg.b = m_reg.d; return 4;
        case 0x43: m_reg.b = m_reg.e; return 4;
        case 0x44: m_reg.b = m_reg.h; return 4;
        case 0x45: m_reg.b = m_reg.l; return 4;
        case 0x46: m_reg.b = read_cycle(m_reg.hl()); return 8;
        case 0x47: m_reg.b = m_reg.a; return 4;

        case 0x48: m_reg.c = m_reg.b; return 4;
        case 0x49: return 4; // LD C, C
        case 0x4A: m_reg.c = m_reg.d; return 4;
        case 0x4B: m_reg.c = m_reg.e; return 4;
        case 0x4C: m_reg.c = m_reg.h; return 4;
        case 0x4D: m_reg.c = m_reg.l; return 4;
        case 0x4E: m_reg.c = read_cycle(m_reg.hl()); return 8;
        case 0x4F: m_reg.c = m_reg.a; return 4;

        case 0x50: m_reg.d = m_reg.b; return 4;
        case 0x51: m_reg.d = m_reg.c; return 4;
        case 0x52: return 4; // LD D, D
        case 0x53: m_reg.d = m_reg.e; return 4;
        case 0x54: m_reg.d = m_reg.h; return 4;
        case 0x55: m_reg.d = m_reg.l; return 4;
        case 0x56: m_reg.d = read_cycle(m_reg.hl()); return 8;
        case 0x57: m_reg.d = m_reg.a; return 4;

        case 0x58: m_reg.e = m_reg.b; return 4;
        case 0x59: m_reg.e = m_reg.c; return 4;
        case 0x5A: m_reg.e = m_reg.d; return 4;
        case 0x5B: return 4; // LD E, E
        case 0x5C: m_reg.e = m_reg.h; return 4;
        case 0x5D: m_reg.e = m_reg.l; return 4;
        case 0x5E: m_reg.e = read_cycle(m_reg.hl()); return 8;
        case 0x5F: m_reg.e = m_reg.a; return 4;

        case 0x60: m_reg.h = m_reg.b; return 4;
        case 0x61: m_reg.h = m_reg.c; return 4;
        case 0x62: m_reg.h = m_reg.d; return 4;
        case 0x63: m_reg.h = m_reg.e; return 4;
        case 0x64: return 4; // LD H, H
        case 0x65: m_reg.h = m_reg.l; return 4;
        case 0x66: m_reg.h = read_cycle(m_reg.hl()); return 8;
        case 0x67: m_reg.h = m_reg.a; return 4;

        case 0x68: m_reg.l = m_reg.b; return 4;
        case 0x69: m_reg.l = m_reg.c; return 4;
        case 0x6A: m_reg.l = m_reg.d; return 4;
        case 0x6B: m_reg.l = m_reg.e; return 4;
        case 0x6C: m_reg.l = m_reg.h; return 4;
        case 0x6D: return 4; // LD L, L
        case 0x6E: m_reg.l = read_cycle(m_reg.hl()); return 8;
        case 0x6F: m_reg.l = m_reg.a; return 4;

        case 0x70: write_cycle(m_reg.hl(), m_reg.b); return 8;
        case 0x71: write_cycle(m_reg.hl(), m_reg.c); return 8;
        case 0x72: write_cycle(m_reg.hl(), m_reg.d); return 8;
        case 0x73: write_cycle(m_reg.hl(), m_reg.e); return 8;
        case 0x74: write_cycle(m_reg.hl(), m_reg.h); return 8;
        case 0x75: write_cycle(m_reg.hl(), m_reg.l); return 8;
        case 0x77: write_cycle(m_reg.hl(), m_reg.a); return 8;

        case 0x78: m_reg.a = m_reg.b; return 4;
        case 0x79: m_reg.a = m_reg.c; return 4;
        case 0x7A: m_reg.a = m_reg.d; return 4;
        case 0x7B: m_reg.a = m_reg.e; return 4;
        case 0x7C: m_reg.a = m_reg.h; return 4;
        case 0x7D: m_reg.a = m_reg.l; return 4;
        case 0x7E: m_reg.a = read_cycle(m_reg.hl()); return 8;
        case 0x7F: return 4; // LD A, A

        // operacions aritmètiques (0x80 - 0xBF)
        case 0x80: alu_add(m_reg.b); return 4;
        case 0x81: alu_add(m_reg.c); return 4;
        case 0x82: alu_add(m_reg.d); return 4;
        case 0x83: alu_add(m_reg.e); return 4;
        case 0x84: alu_add(m_reg.h); return 4;
        case 0x85: alu_add(m_reg.l); return 4;
        case 0x86: alu_add(read_cycle(m_reg.hl())); return 8;
        case 0x87: alu_add(m_reg.a); return 4;

        case 0x88: alu_adc(m_reg.b); return 4;
        case 0x89: alu_adc(m_reg.c); return 4;
        case 0x8A: alu_adc(m_reg.d); return 4;
        case 0x8B: alu_adc(m_reg.e); return 4;
        case 0x8C: alu_adc(m_reg.h); return 4;
        case 0x8D: alu_adc(m_reg.l); return 4;
        case 0x8E: alu_adc(read_cycle(m_reg.hl())); return 8;
        case 0x8F: alu_adc(m_reg.a); return 4;

        case 0x90: alu_sub(m_reg.b); return 4;
        case 0x91: alu_sub(m_reg.c); return 4;
        case 0x92: alu_sub(m_reg.d); return 4;
        case 0x93: alu_sub(m_reg.e); return 4;
        case 0x94: alu_sub(m_reg.h); return 4;
        case 0x95: alu_sub(m_reg.l); return 4;
        case 0x96: alu_sub(read_cycle(m_reg.hl())); return 8;
        case 0x97: alu_sub(m_reg.a); return 4;

        case 0x98: alu_sbc(m_reg.b); return 4;
        case 0x99: alu_sbc(m_reg.c); return 4;
        case 0x9A: alu_sbc(m_reg.d); return 4;
        case 0x9B: alu_sbc(m_reg.e); return 4;
        case 0x9C: alu_sbc(m_reg.h); return 4;
        case 0x9D: alu_sbc(m_reg.l); return 4;
        case 0x9E: alu_sbc(read_cycle(m_reg.hl())); return 8;
        case 0x9F: alu_sbc(m_reg.a); return 4;

        case 0xA0: alu_and(m_reg.b); return 4;
        case 0xA1: alu_and(m_reg.c); return 4;
        case 0xA2: alu_and(m_reg.d); return 4;
        case 0xA3: alu_and(m_reg.e); return 4;
        case 0xA4: alu_and(m_reg.h); return 4;
        case 0xA5: alu_and(m_reg.l); return 4;
        case 0xA6: alu_and(read_cycle(m_reg.hl())); return 8;
        case 0xA7: alu_and(m_reg.a); return 4;

        case 0xA8: alu_xor(m_reg.b); return 4;
        case 0xA9: alu_xor(m_reg.c); return 4;
        case 0xAA: alu_xor(m_reg.d); return 4;
        case 0xAB: alu_xor(m_reg.e); return 4;
        case 0xAC: alu_xor(m_reg.h); return 4;
        case 0xAD: alu_xor(m_reg.l); return 4;
        case 0xAE: alu_xor(read_cycle(m_reg.hl())); return 8;
        case 0xAF: alu_xor(m_reg.a); return 4;

        case 0xB0: alu_or(m_reg.b); return 4;
        case 0xB1: alu_or(m_reg.c); return 4;
        case 0xB2: alu_or(m_reg.d); return 4;
        case 0xB3: alu_or(m_reg.e); return 4;
        case 0xB4: alu_or(m_reg.h); return 4;
        case 0xB5: alu_or(m_reg.l); return 4;
        case 0xB6: alu_or(read_cycle(m_reg.hl())); return 8;
        case 0xB7: alu_or(m_reg.a); return 4;

        case 0xB8: alu_cp(m_reg.b); return 4;
        case 0xB9: alu_cp(m_reg.c); return 4;
        case 0xBA: alu_cp(m_reg.d); return 4;
        case 0xBB: alu_cp(m_reg.e); return 4;
        case 0xBC: alu_cp(m_reg.h); return 4;
        case 0xBD: alu_cp(m_reg.l); return 4;
        case 0xBE: alu_cp(read_cycle(m_reg.hl())); return 8;
        case 0xBF: alu_cp(m_reg.a); return 4;

        // RET cc
        case 0xC0: if (!m_reg.flag_z()) { advance(4); m_reg.pc = pop16(); return 20; } return 8;
        case 0xC8: if (m_reg.flag_z())  { advance(4); m_reg.pc = pop16(); return 20; } return 8;
        case 0xD0: if (!m_reg.flag_c()) { advance(4); m_reg.pc = pop16(); return 20; } return 8;
        case 0xD8: if (m_reg.flag_c())  { advance(4); m_reg.pc = pop16(); return 20; } return 8;

        // POP rr
        case 0xC1: m_reg.set_bc(pop16()); return 12;
        case 0xD1: m_reg.set_de(pop16()); return 12;
        case 0xE1: m_reg.set_hl(pop16()); return 12;
        case 0xF1: m_reg.set_af(pop16()); return 12;

        // JP cc, a16
        case 0xC2: {
            u16 addr = fetch_word();
            if (!m_reg.flag_z()) { m_reg.pc = addr; return 16; }
            return 12;
        }
        case 0xCA: {
            u16 addr = fetch_word();
            if (m_reg.flag_z()) { m_reg.pc = addr; return 16; }
            return 12;
        }
        case 0xD2: {
            u16 addr = fetch_word();
            if (!m_reg.flag_c()) { m_reg.pc = addr; return 16; }
            return 12;
        }
        case 0xDA: {
            u16 addr = fetch_word();
            if (m_reg.flag_c()) { m_reg.pc = addr; return 16; }
            return 12;
        }

        // JP a16
        case 0xC3: m_reg.pc = fetch_word(); return 16;

        // CALL cc, a16
        case 0xC4: {
            u16 addr = fetch_word();
            if (!m_reg.flag_z()) { push16(m_reg.pc); m_reg.pc = addr; return 24; }
            return 12;
        }
        case 0xCC: {
            u16 addr = fetch_word();
            if (m_reg.flag_z()) { push16(m_reg.pc); m_reg.pc = addr; return 24; }
            return 12;
        }
        case 0xD4: {
            u16 addr = fetch_word();
            if (!m_reg.flag_c()) { push16(m_reg.pc); m_reg.pc = addr; return 24; }
            return 12;
        }
        case 0xDC: {
            u16 addr = fetch_word();
            if (m_reg.flag_c()) { push16(m_reg.pc); m_reg.pc = addr; return 24; }
            return 12;
        }

        // PUSH rr
        case 0xC5: push16(m_reg.bc()); return 16;
        case 0xD5: push16(m_reg.de()); return 16;
        case 0xE5: push16(m_reg.hl()); return 16;
        case 0xF5: push16(m_reg.af()); return 16;

        // ALU d8
        case 0xC6: alu_add(fetch_byte()); return 8;
        case 0xCE: alu_adc(fetch_byte()); return 8;
        case 0xD6: alu_sub(fetch_byte()); return 8;
        case 0xDE: alu_sbc(fetch_byte()); return 8;
        case 0xE6: alu_and(fetch_byte()); return 8;
        case 0xEE: alu_xor(fetch_byte()); return 8;
        case 0xF6: alu_or(fetch_byte()); return 8;
        case 0xFE: alu_cp(fetch_byte()); return 8;

        // RST vec
        case 0xC7: push16(m_reg.pc); m_reg.pc = 0x00; return 16;
        case 0xCF: push16(m_reg.pc); m_reg.pc = 0x08; return 16;
        case 0xD7: push16(m_reg.pc); m_reg.pc = 0x10; return 16;
        case 0xDF: push16(m_reg.pc); m_reg.pc = 0x18; return 16;
        case 0xE7: push16(m_reg.pc); m_reg.pc = 0x20; return 16;
        case 0xEF: push16(m_reg.pc); m_reg.pc = 0x28; return 16;
        case 0xF7: push16(m_reg.pc); m_reg.pc = 0x30; return 16;
        case 0xFF: push16(m_reg.pc); m_reg.pc = 0x38; return 16;

        // RET & RETI
        case 0xC9: m_reg.pc = pop16(); return 16;
        case 0xD9: m_reg.pc = pop16(); m_ime = true; return 16;

        // prefix CB
        case 0xCB: return execute_cb_opcode(fetch_byte());

        // CALL a16
        case 0xCD: {
            u16 addr = fetch_word();
            push16(m_reg.pc);
            m_reg.pc = addr;
            return 24;
        }

        // LDH (a8), A & LDH A, (a8)
        case 0xE0: write_cycle(0xFF00 + fetch_byte(), m_reg.a); return 12;
        case 0xF0: m_reg.a = read_cycle(0xFF00 + fetch_byte()); return 12;

        // LD (C), A & LD A, (C)
        case 0xE2: write_cycle(0xFF00 + m_reg.c, m_reg.a); return 8;
        case 0xF2: m_reg.a = read_cycle(0xFF00 + m_reg.c); return 8;

        // ADD SP, r8
        case 0xE8: {
            i8 offset = static_cast<i8>(fetch_byte());
            u16 sp = m_reg.sp;
            m_reg.set_flags(false, false,
                            ((sp & 0x0F) + (offset & 0x0F)) > 0x0F,
                            ((sp & 0xFF) + (static_cast<u8>(offset))) > 0xFF);
            m_reg.sp = static_cast<u16>(sp + offset);
            return 16;
        }

        // JP HL
        case 0xE9: m_reg.pc = m_reg.hl(); return 4;

        // LD (a16), A & LD A, (a16)
        case 0xEA: write_cycle(fetch_word(), m_reg.a); return 16;
        case 0xFA: m_reg.a = read_cycle(fetch_word()); return 16;

        // DI & EI
        case 0xF3: m_ime = false; m_ime_pending = false; return 4;
        case 0xFB: m_ime_pending = true; return 4; // s'activa després de la instrucció següent

        // LD HL, SP+r8
        case 0xF8: {
            i8 offset = static_cast<i8>(fetch_byte());
            u16 sp = m_reg.sp;
            m_reg.set_flags(false, false,
                            ((sp & 0x0F) + (offset & 0x0F)) > 0x0F,
                            ((sp & 0xFF) + (static_cast<u8>(offset))) > 0xFF);
            m_reg.set_hl(static_cast<u16>(sp + offset));
            return 12;
        }

        // LD SP, HL
        case 0xF9: m_reg.sp = m_reg.hl(); return 8;

        default:
            // opcode no reconegut
            return 4;
    }
}

} // namespace tremu::core
