#pragma once

#include "core/types.hpp"
#include <functional>

namespace tremu::core {

class Timer {
public:
    using InterruptRequestFn = std::function<void(u8 bit)>;

    explicit Timer(InterruptRequestFn interrupt_request) 
        : m_request_interrupt(std::move(interrupt_request)) {}

    void reset() noexcept;

    // avança el timer segons els cicles T (4 per cicle M)
    void tick(u32 t_cycles) noexcept;

    // lectura i escriptura dels registres 0xFF04 - 0xFF07
    [[nodiscard]] u8 read_byte(u16 address) const noexcept;
    void write_byte(u16 address, u8 value) noexcept;

private:
    friend class System;
    [[nodiscard]] bool get_timer_system_bit() const noexcept;
    void check_falling_edge(bool current_bit) noexcept;

    InterruptRequestFn m_request_interrupt;

    u16 m_internal_counter = 0xABCC; // valor inicial després de la boot ROM de la DMG
    u8 m_tima = 0x00;                // $FF05
    u8 m_tma  = 0x00;                // $FF06
    u8 m_tac  = 0x00;                // $FF07

    bool m_previous_bit = false;
    bool m_tima_overflow_delay = false;
};

} // namespace tremu::core
