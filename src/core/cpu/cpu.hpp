#pragma once

#include "core/types.hpp"
#include "core/cpu/registers.hpp"
#include "core/bus/bus.hpp"

namespace tremu::core {

class Cpu {
public:
    explicit Cpu(Bus& bus);

    void reset() noexcept;

    // executa una instrucció i retorna els cicles T que ha gastat
    u32 step();

    [[nodiscard]] const Registers& get_registers() const noexcept { return m_reg; }
    [[nodiscard]] Registers& get_registers() noexcept { return m_reg; }

    [[nodiscard]] bool is_ime() const noexcept { return m_ime; }
    [[nodiscard]] bool is_halted() const noexcept { return m_halted; }
    void set_ime(bool val) noexcept { m_ime = val; }
    void set_halted(bool val) noexcept { m_halted = val; }

private:
    friend class System;
    // cicles i lectures/escriptures pel bus
    void advance(u32 cycles);
    u8 read_cycle(u16 address);
    void write_cycle(u16 address, u8 value);
    u32 m_instruction_cycles = 0;
    u8 fetch_byte();
    u16 fetch_word();

    void push16(u16 val);
    u16 pop16();

    // interrupcions
    u32 handle_interrupts();

    // descodificació i execució
    u32 execute_opcode(u8 opcode);
    u32 execute_cb_opcode(u8 cb_opcode);

    // funcions auxiliars de l'ALU de 8 bits
    void alu_add(u8 val);
    void alu_adc(u8 val);
    void alu_sub(u8 val);
    void alu_sbc(u8 val);
    void alu_and(u8 val);
    void alu_xor(u8 val);
    void alu_or(u8 val);
    void alu_cp(u8 val);
    u8   alu_inc(u8 val);
    u8   alu_dec(u8 val);

    // auxiliars per instruccions CB
    u8 cb_rlc(u8 val);
    u8 cb_rrc(u8 val);
    u8 cb_rl(u8 val);
    u8 cb_rr(u8 val);
    u8 cb_sla(u8 val);
    u8 cb_sra(u8 val);
    u8 cb_swap(u8 val);
    u8 cb_srl(u8 val);

    Bus& m_bus;
    Registers m_reg;

    bool m_ime = false;             // Interrupt Master Enable
    bool m_ime_pending = false;     // retard d'1 instrucció després de EI
    bool m_halted = false;          // en estat HALT
    bool m_halt_bug = false;        // bug de HALT quan IME és 0 però hi ha interrupció pendent
};

} // namespace tremu::core
