#include "core/serial/serial.hpp"

namespace tremu::core {

void Serial::reset() noexcept {
    m_sb = 0x00;
    m_sc = 0x7E;
    m_transferring = false;
    m_transfer_cycles = 0;
}

void Serial::tick(u32 t_cycles) noexcept {
    if (!m_transferring) {
        return;
    }

    m_transfer_cycles += t_cycles;
    // La transferencia serie interna a 8192 Hz toma 512 ciclos T (64 ciclos por bit)
    if (m_transfer_cycles >= 512) {
        // Enviar byte completado al callback
        if (m_output_cb) {
            m_output_cb(static_cast<char>(m_sb));
        }

        // Sin cable conectado, se recibe 0xFF
        m_sb = 0xFF;
        reset_bit(m_sc, 7); // Limpiar bit de transferencia activa
        m_transferring = false;
        m_transfer_cycles = 0;

        if (m_request_interrupt) {
            m_request_interrupt(3); // Bit 3: Serial Interrupt
        }
    }
}

u8 Serial::read_byte(u16 address) const noexcept {
    switch (address) {
        case 0xFF01: return m_sb;
        case 0xFF02: return m_sc | 0x7E;
        default: return 0xFF;
    }
}

void Serial::write_byte(u16 address, u8 value) noexcept {
    switch (address) {
        case 0xFF01:
            m_sb = value;
            break;
        case 0xFF02:
            m_sc = value;
            // Si el bit 7 (Transfer enable) y bit 0 (Internal clock) están activos:
            if (test_bit(m_sc, 7) && test_bit(m_sc, 0)) {
                m_transferring = true;
                m_transfer_cycles = 0;
            }
            break;
        default:
            break;
    }
}

} // namespace tremu::core
