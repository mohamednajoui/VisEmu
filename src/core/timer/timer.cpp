#include "core/timer/timer.hpp"

namespace tremu::core {

void Timer::reset() noexcept {
    m_internal_counter = 0xABCC;
    m_tima = 0x00;
    m_tma = 0x00;
    m_tac = 0x00;
    m_previous_bit = false;
    m_tima_overflow_delay = false;
}

bool Timer::get_timer_system_bit() const noexcept {
    if (!test_bit(m_tac, 2)) {
        return false; // Temporizador deshabilitado
    }

    u8 bit_pos = 9;
    switch (m_tac & 0x03) {
        case 0b00: bit_pos = 9; break; // 4096 Hz
        case 0b01: bit_pos = 3; break; // 262144 Hz
        case 0b10: bit_pos = 5; break; // 65536 Hz
        case 0b11: bit_pos = 7; break; // 16384 Hz
        default: break;
    }

    return test_bit(m_internal_counter, bit_pos);
}

void Timer::check_falling_edge(bool current_bit) noexcept {
    // Detecta flanco descendente (1 -> 0)
    if (m_previous_bit && !current_bit) {
        if (m_tima == 0xFF) {
            m_tima = m_tma;
            if (m_request_interrupt) {
                m_request_interrupt(2); // Bit 2: Timer Interrupt
            }
        } else {
            m_tima++;
        }
    }
    m_previous_bit = current_bit;
}

void Timer::tick(u32 t_cycles) noexcept {
    // Para una precisión fiel en flancos, avanzamos ciclo a ciclo o en bloques
    for (u32 i = 0; i < t_cycles; ++i) {
        m_internal_counter++;
        bool current_bit = get_timer_system_bit();
        check_falling_edge(current_bit);
    }
}

u8 Timer::read_byte(u16 address) const noexcept {
    switch (address) {
        case 0xFF04: return static_cast<u8>(m_internal_counter >> 8); // DIV
        case 0xFF05: return m_tima;                                   // TIMA
        case 0xFF06: return m_tma;                                    // TMA
        case 0xFF07: return m_tac | 0xF8;                             // TAC (bits 3-7 siempre 1 en DMG)
        default: return 0xFF;
    }
}

void Timer::write_byte(u16 address, u8 value) noexcept {
    switch (address) {
        case 0xFF04:
            // Escribir en DIV reinicia el contador interno a 0
            m_internal_counter = 0;
            check_falling_edge(get_timer_system_bit());
            break;
        case 0xFF05:
            m_tima = value;
            break;
        case 0xFF06:
            m_tma = value;
            break;
        case 0xFF07:
            m_tac = value & 0x07;
            check_falling_edge(get_timer_system_bit());
            break;
        default:
            break;
    }
}

} // namespace tremu::core
