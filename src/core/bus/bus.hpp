#pragma once

#include "core/types.hpp"
#include "core/cartridge/cartridge.hpp"
#include "core/timer/timer.hpp"
#include "core/serial/serial.hpp"
#include "core/joypad/joypad.hpp"
#include "core/ppu/ppu.hpp"
#include "core/apu/apu.hpp"
#include <array>
#include <vector>
#include <span>
#include <optional>

namespace tremu::core {

class Bus {
public:
    explicit Bus();

    void reset() noexcept;

    [[nodiscard]] u8 read_byte(u16 address) const noexcept;
    void write_byte(u16 address, u8 value) noexcept;

    [[nodiscard]] u16 read_word(u16 address) const noexcept {
        u8 low  = read_byte(address);
        u8 high = read_byte(address + 1);
        return static_cast<u16>((high << 8) | low);
    }

    void write_word(u16 address, u16 value) noexcept {
        write_byte(address, static_cast<u8>(value & 0xFF));
        write_byte(address + 1, static_cast<u8>(value >> 8));
    }

    void tick(u32 t_cycles) noexcept;

    // Gancho de supervisión de bus (Watchpoints en tiempo real)
    using MemoryAccessHook = std::function<void(u16 addr, u8 val, bool is_write)>;
    mutable MemoryAccessHook memory_hook;

    // Parches Game Genie y gancho de intercepción de lectura de ROM
    struct RomPatch {
        u16     address = 0;
        u8      value = 0;
        int16_t compare = -1; // -1 si no hay comparacion
    };
    std::vector<RomPatch> rom_patches;
    using RomReadHook = std::function<std::optional<u8>(u16 addr, u8 rom_val)>;
    mutable RomReadHook rom_read_hook;

    // Componentes del sistema
    Cartridge cartridge;
    Timer     timer;
    Serial    serial;
    Joypad    joypad;
    Ppu       ppu;
    Apu       apu;

    // Interrupciones
    [[nodiscard]] u8 get_ie() const noexcept { return m_ie; }
    [[nodiscard]] u8 get_if() const noexcept { return m_if; }
    void set_ie(u8 val) noexcept { m_ie = val; }
    void set_if(u8 val) noexcept { m_if = val; }
    void request_interrupt(u8 bit) noexcept { set_bit(m_if, bit); }

    // Acceso directo a VRAM/WRAM/OAM/HRAM para observadores y plugins
    [[nodiscard]] std::span<const u8> get_vram() const noexcept { return m_vram; }
    [[nodiscard]] std::span<const u8> get_wram() const noexcept { return m_wram; }
    [[nodiscard]] std::span<const u8> get_oam() const noexcept { return m_oam; }
    [[nodiscard]] std::span<const u8> get_hram() const noexcept { return m_hram; }

    [[nodiscard]] std::array<u8, 0x2000>& get_vram_raw() noexcept { return m_vram; }
    [[nodiscard]] std::array<u8, 0x2000>& get_wram_raw() noexcept { return m_wram; }
    [[nodiscard]] std::array<u8, 0x00A0>& get_oam_raw() noexcept { return m_oam; }
    [[nodiscard]] std::array<u8, 0x007F>& get_hram_raw() noexcept { return m_hram; }

private:
    friend class System;
    void do_dma(u8 high_byte) noexcept;

    // Memoria interna de la consola portátil
    std::array<u8, 0x2000> m_vram{}; // 8 KiB VRAM ($8000 - $9FFF)
    std::array<u8, 0x2000> m_wram{}; // 8 KiB WRAM ($C000 - $DFFF)
    std::array<u8, 0x00A0> m_oam{};  // 160 bytes OAM ($FE00 - $FE9F)
    std::array<u8, 0x007F> m_hram{}; // 127 bytes HRAM ($FF80 - $FFFE)

    u8 m_ie = 0x00; // $FFFF: Interrupt Enable
    u8 m_if = 0xE1; // $FF0F: Interrupt Flag
};

} // namespace tremu::core
