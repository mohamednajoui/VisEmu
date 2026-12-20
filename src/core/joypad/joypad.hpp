#pragma once

#include "core/types.hpp"
#include "tremu/core.hpp"
#include <functional>

namespace tremu::core {

class Joypad {
public:
    using InterruptRequestFn = std::function<void(u8 bit)>;

    explicit Joypad(InterruptRequestFn interrupt_fn)
        : m_request_interrupt(std::move(interrupt_fn)) {}

    void reset() noexcept;

    void set_button_state(Button button, bool pressed) noexcept;

    [[nodiscard]] u8 read_byte() const noexcept;
    void write_byte(u8 value) noexcept;

private:
    friend class System;
    void update_interrupt() noexcept;

    InterruptRequestFn m_request_interrupt;

    u8 m_select_bits = 0x30; // bits 4 i 5 de 0xFF00 (tots dos a 1 al principi)

    // estat dels botons: true vol dir premut
    bool m_btn_right  = false;
    bool m_btn_left   = false;
    bool m_btn_up     = false;
    bool m_btn_down   = false;
    bool m_btn_a      = false;
    bool m_btn_b      = false;
    bool m_btn_select = false;
    bool m_btn_start  = false;
};

} // namespace tremu::core
