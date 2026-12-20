#pragma once

#include "core/types.hpp"
#include <functional>

namespace tremu::core {

class Serial {
public:
    using InterruptRequestFn = std::function<void(u8 bit)>;
    using OutputCallbackFn   = std::function<void(char)>;

    explicit Serial(InterruptRequestFn interrupt_fn)
        : m_request_interrupt(std::move(interrupt_fn)) {}

    void reset() noexcept;
    void tick(u32 t_cycles) noexcept;

    [[nodiscard]] u8 read_byte(u16 address) const noexcept;
    void write_byte(u16 address, u8 value) noexcept;

    void set_output_callback(OutputCallbackFn cb) noexcept {
        m_output_cb = std::move(cb);
    }

    void inject_byte(u8 byte) noexcept {
        m_sb = byte;
    }
    [[nodiscard]] u8 get_sb() const noexcept {
        return m_sb;
    }

private:
    friend class System;
    InterruptRequestFn m_request_interrupt;
    OutputCallbackFn   m_output_cb;

    u8 m_sb = 0x00; // $FF01: Serial transfer data
    u8 m_sc = 0x7E; // $FF02: Serial transfer control (bits 1-6 are 1 on DMG)

    bool m_transferring = false;
    u32  m_transfer_cycles = 0;
};

} // namespace tremu::core
