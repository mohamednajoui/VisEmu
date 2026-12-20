#pragma once

#include "core/types.hpp"

namespace tremu::core {

struct Registers {
    u8 a = 0x01;
    u8 f = 0xB0; // Z=1, N=0, H=1, C=1 post-boot
    u8 b = 0x00;
    u8 c = 0x13;
    u8 d = 0x00;
    u8 e = 0xD8;
    u8 h = 0x01;
    u8 l = 0x4D;
    u16 sp = 0xFFFE;
    u16 pc = 0x0100; // Salta la BIOS clean-room directamente a $0100

    // Acceso a registros combinados de 16 bits
    [[nodiscard]] constexpr u16 af() const noexcept { return static_cast<u16>((a << 8) | (f & 0xF0)); }
    [[nodiscard]] constexpr u16 bc() const noexcept { return static_cast<u16>((b << 8) | c); }
    [[nodiscard]] constexpr u16 de() const noexcept { return static_cast<u16>((d << 8) | e); }
    [[nodiscard]] constexpr u16 hl() const noexcept { return static_cast<u16>((h << 8) | l); }

    constexpr void set_af(u16 val) noexcept {
        a = static_cast<u8>(val >> 8);
        f = static_cast<u8>(val & 0xF0); // Los 4 bits bajos de F siempre son 0
    }
    constexpr void set_bc(u16 val) noexcept {
        b = static_cast<u8>(val >> 8);
        c = static_cast<u8>(val & 0xFF);
    }
    constexpr void set_de(u16 val) noexcept {
        d = static_cast<u8>(val >> 8);
        e = static_cast<u8>(val & 0xFF);
    }
    constexpr void set_hl(u16 val) noexcept {
        h = static_cast<u8>(val >> 8);
        l = static_cast<u8>(val & 0xFF);
    }

    // Acceso y modificación de banderas (Flags)
    static constexpr u8 FLAG_Z = 7; // Zero
    static constexpr u8 FLAG_N = 6; // Subtract
    static constexpr u8 FLAG_H = 5; // Half Carry
    static constexpr u8 FLAG_C = 4; // Carry

    [[nodiscard]] constexpr bool flag_z() const noexcept { return test_bit(f, FLAG_Z); }
    [[nodiscard]] constexpr bool flag_n() const noexcept { return test_bit(f, FLAG_N); }
    [[nodiscard]] constexpr bool flag_h() const noexcept { return test_bit(f, FLAG_H); }
    [[nodiscard]] constexpr bool flag_c() const noexcept { return test_bit(f, FLAG_C); }

    constexpr void set_flag_z(bool val) noexcept { write_bit(f, FLAG_Z, val); f &= 0xF0; }
    constexpr void set_flag_n(bool val) noexcept { write_bit(f, FLAG_N, val); f &= 0xF0; }
    constexpr void set_flag_h(bool val) noexcept { write_bit(f, FLAG_H, val); f &= 0xF0; }
    constexpr void set_flag_c(bool val) noexcept { write_bit(f, FLAG_C, val); f &= 0xF0; }

    constexpr void set_flags(bool in_z, bool in_n, bool in_h, bool in_c) noexcept {
        f = static_cast<u8>((in_z ? (1 << FLAG_Z) : 0) |
                            (in_n ? (1 << FLAG_N) : 0) |
                            (in_h ? (1 << FLAG_H) : 0) |
                            (in_c ? (1 << FLAG_C) : 0));
    }

    // Inicialización limpia oficial (Clean-Room Post-Boot para consola portátil DMG)
    void init_dmg_post_boot() noexcept {
        set_af(0x01B0);
        set_bc(0x0013);
        set_de(0x00D8);
        set_hl(0x014D);
        sp = 0xFFFE;
        pc = 0x0100;
    }
};

} // namespace tremu::core
