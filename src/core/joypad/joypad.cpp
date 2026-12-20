#include "core/joypad/joypad.hpp"

namespace tremu::core {

void Joypad::reset() noexcept {
    m_select_bits = 0x30;
    m_btn_right  = false;
    m_btn_left   = false;
    m_btn_up     = false;
    m_btn_down   = false;
    m_btn_a      = false;
    m_btn_b      = false;
    m_btn_select = false;
    m_btn_start  = false;
}

void Joypad::set_button_state(Button button, bool pressed) noexcept {
    bool prev_input = (read_byte() & 0x0F) != 0x0F;

    switch (button) {
        case Button::Right:  m_btn_right  = pressed; break;
        case Button::Left:   m_btn_left   = pressed; break;
        case Button::Up:     m_btn_up     = pressed; break;
        case Button::Down:   m_btn_down   = pressed; break;
        case Button::A:      m_btn_a      = pressed; break;
        case Button::B:      m_btn_b      = pressed; break;
        case Button::Select: m_btn_select = pressed; break;
        case Button::Start:  m_btn_start  = pressed; break;
    }

    bool curr_input = (read_byte() & 0x0F) != 0x0F;

    // Si una línea pasa de inactiva a activa (1 a 0 en lógica negativa), se genera interrupción
    if (!prev_input && curr_input) {
        if (m_request_interrupt) {
            m_request_interrupt(4); // Bit 4: Joypad Interrupt
        }
    }
}

u8 Joypad::read_byte() const noexcept {
    u8 result = 0xCF | (m_select_bits & 0x30); // Bits 6 y 7 siempre son 1

    bool select_actions = !test_bit(m_select_bits, 5); // 0 = seleccionado
    bool select_dpad    = !test_bit(m_select_bits, 4); // 0 = seleccionado

    u8 nibble = 0x0F; // 1 = no pulsado, 0 = pulsado

    if (select_dpad) {
        if (m_btn_right) nibble &= ~(1 << 0);
        if (m_btn_left)  nibble &= ~(1 << 1);
        if (m_btn_up)    nibble &= ~(1 << 2);
        if (m_btn_down)  nibble &= ~(1 << 3);
    }

    if (select_actions) {
        if (m_btn_a)      nibble &= ~(1 << 0);
        if (m_btn_b)      nibble &= ~(1 << 1);
        if (m_btn_select) nibble &= ~(1 << 2);
        if (m_btn_start)  nibble &= ~(1 << 3);
    }

    return (result & 0xF0) | (nibble & 0x0F);
}

void Joypad::write_byte(u8 value) noexcept {
    // Solo los bits 4 y 5 son escribibles
    m_select_bits = value & 0x30;
}

} // namespace tremu::core
