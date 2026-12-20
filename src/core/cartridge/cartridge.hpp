#pragma once

#include "core/types.hpp"
#include <vector>
#include <string>
#include <span>
#include <memory>

namespace tremu::core {

enum class CartridgeType : u8 {
    RomOnly      = 0x00,
    Mbc1         = 0x01,
    Mbc1Ram      = 0x02,
    Mbc1RamBat   = 0x03,
    Mbc2         = 0x05,
    Mbc2Bat      = 0x06,
    Mbc3TimerBat = 0x0F,
    Mbc3TimerRamBat = 0x10,
    Mbc3         = 0x11,
    Mbc3Ram      = 0x12,
    Mbc3RamBat   = 0x13,
    Mbc5         = 0x19,
    Mbc5Ram      = 0x1A,
    Mbc5RamBat   = 0x1B,
    Mbc5Rumble   = 0x1C,
    Mbc5RumbleRam = 0x1D,
    Mbc5RumbleRamBat = 0x1E,
    Unknown      = 0xFF
};

class Cartridge {
public:
    explicit Cartridge() = default;

    static bool valid_header(std::span<const u8> header, size_t rom_size) noexcept;
    bool load(std::span<const u8> rom_data);
    void tick(u32 cycles) noexcept;
    void reset_banking() noexcept;
    [[nodiscard]] bool has_rtc() const noexcept {
        return m_type == CartridgeType::Mbc3TimerBat || m_type == CartridgeType::Mbc3TimerRamBat;
    }

    [[nodiscard]] u8 read_rom(u16 address) const noexcept;
    void write_rom(u16 address, u8 value) noexcept;

    [[nodiscard]] u8 read_ram(u16 address) const noexcept;
    void write_ram(u16 address, u8 value) noexcept;

    [[nodiscard]] const std::string& get_title() const noexcept { return m_title; }
    [[nodiscard]] CartridgeType get_type() const noexcept { return m_type; }
    [[nodiscard]] bool is_valid() const noexcept { return m_valid; }

    [[nodiscard]] bool is_mbc1() const noexcept {
        return m_type == CartridgeType::Mbc1 || m_type == CartridgeType::Mbc1Ram || m_type == CartridgeType::Mbc1RamBat;
    }
    [[nodiscard]] bool is_mbc2() const noexcept {
        return m_type == CartridgeType::Mbc2 || m_type == CartridgeType::Mbc2Bat;
    }
    [[nodiscard]] bool is_mbc3() const noexcept {
        return m_type == CartridgeType::Mbc3 || m_type == CartridgeType::Mbc3Ram || m_type == CartridgeType::Mbc3RamBat
            || m_type == CartridgeType::Mbc3TimerBat || m_type == CartridgeType::Mbc3TimerRamBat;
    }
    [[nodiscard]] bool is_mbc5() const noexcept {
        return m_type == CartridgeType::Mbc5 || m_type == CartridgeType::Mbc5Ram || m_type == CartridgeType::Mbc5RamBat
            || m_type == CartridgeType::Mbc5Rumble || m_type == CartridgeType::Mbc5RumbleRam || m_type == CartridgeType::Mbc5RumbleRamBat;
    }

    [[nodiscard]] std::string get_cartridge_type_name() const;
    [[nodiscard]] size_t get_rom_size() const noexcept { return m_rom.size(); }
    [[nodiscard]] size_t get_ram_size() const noexcept { return m_ram.size(); }
    [[nodiscard]] std::span<const u8> get_rom() const noexcept { return m_rom; }
    [[nodiscard]] std::span<const u8> get_ram() const noexcept { return m_ram; }
    [[nodiscard]] std::vector<u8>& get_ram_raw() noexcept { return m_ram; }

    [[nodiscard]] u16 get_rom_bank() const noexcept { return m_rom_bank; }
    [[nodiscard]] u8 get_ram_bank() const noexcept { return m_ram_bank; }
    [[nodiscard]] bool is_ram_enabled() const noexcept { return m_ram_enabled; }

    void set_rom_bank(u16 bank) noexcept { m_rom_bank = bank; }
    void set_ram_bank(u8 bank) noexcept { m_ram_bank = bank; }
    void set_ram_enabled(bool enabled) noexcept { m_ram_enabled = enabled; }

    struct RtcData {
        u8 seconds = 0;
        u8 minutes = 0;
        u8 hours = 0;
        u8 day_low = 0;
        u8 day_high = 0;
    };
    [[nodiscard]] RtcData get_rtc_data() const noexcept {
        return { m_rtc_registers[0], m_rtc_registers[1], m_rtc_registers[2], m_rtc_registers[3], m_rtc_registers[4] };
    }
    void set_rtc_data(const RtcData& rtc) noexcept {
        m_rtc_registers[0] = rtc.seconds;
        m_rtc_registers[1] = rtc.minutes;
        m_rtc_registers[2] = rtc.hours;
        m_rtc_registers[3] = rtc.day_low;
        m_rtc_registers[4] = rtc.day_high;
    }

private:
    friend class System;
    void parse_header();

    std::vector<u8> m_rom;
    std::vector<u8> m_ram;

    std::string m_title;
    CartridgeType m_type = CartridgeType::Unknown;
    u8 m_rom_size_code = 0;
    u8 m_ram_size_code = 0;
    bool m_valid = false;

    // Estado MBC
    bool m_ram_enabled = false;
    u16  m_rom_bank = 1;     // Bancos 1-127 (MBC1/3) o 0-511 (MBC5)
    u8   m_ram_bank = 0;     // Bancos 0-3 (MBC1/3) o 0-15 (MBC5)
    bool m_banking_mode = false; // Modo ROM/RAM (MBC1)

    // RTC (Real Time Clock) para MBC3
    u8   m_rtc_registers[5] = {0}; // S, M, H, DL, DH
    u8   m_rtc_latched[5] = {0};
    u8   m_rtc_select = 0;
    u8   m_rtc_latch_prep = 0xFF;
    u32  m_rtc_cycles = 0;
};

} // namespace tremu::core
