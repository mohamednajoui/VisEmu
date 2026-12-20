#include "core/cartridge/cartridge.hpp"
#include <algorithm>
#include <iostream>

namespace tremu::core {

bool Cartridge::valid_header(std::span<const u8> header, size_t rom_size) noexcept {
    if (header.size() < 0x150 || rom_size < 0x8000 || rom_size > 8 * 1024 * 1024) return false;
    const u8 size_code = header[0x148];
    const size_t banks = size_code <= 8 ? (size_t{2} << size_code) :
        size_code == 0x52 ? 72 : size_code == 0x53 ? 80 : size_code == 0x54 ? 96 : 0;
    if (!banks || banks * 0x4000 != rom_size || header[0x149] > 5 || header[0x143] == 0xC0) return false;
    const u8 type = header[0x147];
    if (!(type <= 3 || type == 5 || type == 6 || (type >= 0x0F && type <= 0x13) ||
          (type >= 0x19 && type <= 0x1E))) return false;
    // la checksum de la capçalera és una resta rara des de 0x134 fins a 0x14C
    u8 checksum = 0;
    for (size_t i = 0x134; i <= 0x14C; ++i) checksum = static_cast<u8>(checksum - header[i] - 1);
    return checksum == header[0x14D];
}

bool Cartridge::load(std::span<const u8> rom_data) {
    if (!valid_header(rom_data, rom_data.size())) return false;

    m_rom.assign(rom_data.begin(), rom_data.end());
    parse_header();

    // reservem la RAM externa segons el byte 0x149 de la capçalera
    size_t ram_size = 0;
    switch (m_ram_size_code) {
        case 0x01: ram_size = 2   * 1024; break;
        case 0x02: ram_size = 8   * 1024; break;
        case 0x03: ram_size = 32  * 1024; break;
        case 0x04: ram_size = 128 * 1024; break;
        case 0x05: ram_size = 64  * 1024; break;
        default:   ram_size = 0;          break;
    }

    if (is_mbc2()) ram_size = 512;
    m_ram.assign(ram_size, 0);
    std::fill_n(m_rtc_registers, 5, u8{0});
    std::fill_n(m_rtc_latched, 5, u8{0});
    m_rtc_cycles = 0;
    reset_banking();
    m_valid = true;
    return true;
}

void Cartridge::reset_banking() noexcept {
    m_ram_enabled = false;
    m_rom_bank = 1;
    m_ram_bank = 0;
    m_banking_mode = false;
    m_rtc_select = 0;
    m_rtc_latch_prep = 0xFF;
}

void Cartridge::tick(u32 cycles) noexcept {
    if (!has_rtc() || (m_rtc_registers[4] & 0x40)) return;
    m_rtc_cycles += cycles;
    while (m_rtc_cycles >= 4194304) {
        m_rtc_cycles -= 4194304;
        if (++m_rtc_registers[0] < 60) continue;
        m_rtc_registers[0] = 0;
        if (++m_rtc_registers[1] < 60) continue;
        m_rtc_registers[1] = 0;
        if (++m_rtc_registers[2] < 24) continue;
        m_rtc_registers[2] = 0;
        unsigned days = (m_rtc_registers[4] & 1u) * 256u + m_rtc_registers[3] + 1u;
        m_rtc_registers[3] = static_cast<u8>(days);
        m_rtc_registers[4] = static_cast<u8>((m_rtc_registers[4] & 0xC0) | ((days >> 8) & 1u));
        if (days >= 512) m_rtc_registers[4] |= 0x80;
    }
}

void Cartridge::parse_header() {
    // títol del joc a la capçalera (0x0134 - 0x0143)
    m_title.clear();
    for (size_t i = 0x0134; i <= 0x0143; ++i) {
        char c = static_cast<char>(m_rom[i]);
        if (c == '\0') break;
        if (c >= 32 && c <= 126) {
            m_title += c;
        }
    }

    // tipus de cartutx i mides
    m_type = static_cast<CartridgeType>(m_rom[0x0147]);
    m_rom_size_code = m_rom[0x0148];
    m_ram_size_code = m_rom[0x0149];

}

u8 Cartridge::read_rom(u16 address) const noexcept {
    if (m_rom.empty()) return 0xFF;

    if (address < 0x4000) {
        // banc 00, en mode 1 del MBC1 els 2 bits alts també afecten aquesta zona
        size_t bank = 0;
        if (is_mbc1() && m_banking_mode) {
            bank = (m_ram_bank << 5);
        }
        size_t actual_addr = (bank * 0x4000 + address) % m_rom.size();
        return m_rom[actual_addr];
    } 
    else if (address < 0x8000) {
        // banc intercanviable (0x4000 - 0x7FFF)
        size_t bank = m_rom_bank;
        if (is_mbc1()) {
            bank |= (m_ram_bank << 5);
        }
        size_t actual_addr = (bank * 0x4000 + (address - 0x4000)) % m_rom.size();
        return m_rom[actual_addr];
    }

    return 0xFF;
}

void Cartridge::write_rom(u16 address, u8 value) noexcept {
    // ROM ONLY
    if (m_type == CartridgeType::RomOnly) {
        return;
    }

    // MBC1
    if (is_mbc1()) {
        if (address < 0x2000) {
            // per activar la RAM s'ha d'escriure un valor acabat en 0xA
            m_ram_enabled = ((value & 0x0F) == 0x0A);
        } 
        else if (address < 0x4000) {
            // 5 bits baixos del banc de ROM, al MBC1 el banc 0 passa a ser 1
            u8 bank = value & 0x1F;
            if (bank == 0) bank = 1;
            m_rom_bank = bank;
        } 
        else if (address < 0x6000) {
            // 2 bits alts o banc de RAM segons el mode
            m_ram_bank = value & 0x03;
        } 
        else if (address < 0x8000) {
            // canvia entre mode de bancs simples i avançat
            m_banking_mode = test_bit(value, 0);
        }
    }
    // MBC2
    else if (is_mbc2()) {
        if (address < 0x4000) {
            if ((address & 0x0100) == 0) {
                // Habilitación de RAM
                m_ram_enabled = ((value & 0x0F) == 0x0A);
            } else {
                // Selección de banco ROM (4 bits)
                u8 bank = value & 0x0F;
                if (bank == 0) bank = 1;
                m_rom_bank = bank;
            }
        }
    }
    // MBC3, el dels jocs amb rellotge intern com Pokémon Or/Plata
    else if (is_mbc3()) {
        if (address < 0x2000) {
            // Habilitar RAM y temporizador RTC
            m_ram_enabled = ((value & 0x0F) == 0x0A);
        }
        else if (address < 0x4000) {
            // Banco de ROM de 7 bits ($2000 - $3FFF)
            u8 bank = value & 0x7F;
            if (bank == 0) bank = 1;
            m_rom_bank = bank;
        }
        else if (address < 0x6000) {
            // Banco de RAM ($00 - $03) o Registro RTC ($08 - $0C)
            if (value <= 0x03) {
                m_ram_bank = value;
                m_rtc_select = 0;
            } else if (has_rtc() && value >= 0x08 && value <= 0x0C) {
                m_rtc_select = value;
            }
        }
        else if (address < 0x8000) {
            // per congelar la lectura del rellotge cal escriure 0x00 i després 0x01
            if (m_rtc_latch_prep == 0x00 && value == 0x01) {
                for (int i = 0; i < 5; ++i) {
                    m_rtc_latched[i] = m_rtc_registers[i];
                }
            }
            m_rtc_latch_prep = value;
        }
    }
    // MBC5 (juegos con bancos de memoria ampliados)
    else if (is_mbc5()) {
        if (address < 0x2000) {
            // Habilitar RAM ($0000 - $1FFF)
            m_ram_enabled = ((value & 0x0F) == 0x0A);
        }
        else if (address < 0x3000) {
            // 8 bits inferiores del banco de ROM ($2000 - $2FFF)
            m_rom_bank = (m_rom_bank & 0x0100) | value;
        }
        else if (address < 0x4000) {
            // 9º bit (bit 0) del banco de ROM ($3000 - $3FFF)
            m_rom_bank = (m_rom_bank & 0x00FF) | (static_cast<u16>(value & 0x01) << 8);
        }
        else if (address < 0x6000) {
            // Banco de RAM ($4000 - $5FFF, 4 bits -> hasta 16 bancos)
            m_ram_bank = value & 0x0F;
        }
    }
}

u8 Cartridge::read_ram(u16 address) const noexcept {
    if (!m_ram_enabled) {
        return 0xFF;
    }

    // Acceso a registros RTC en MBC3
    if (has_rtc() && m_rtc_select >= 0x08 && m_rtc_select <= 0x0C) {
        return m_rtc_latched[m_rtc_select - 0x08];
    }

    if (m_ram.empty()) {
        return 0xFF;
    }

    size_t bank = (is_mbc1() && !m_banking_mode) ? 0 : m_ram_bank;
    size_t offset = (address - 0xA000);
    size_t actual_addr = (bank * 0x2000 + offset) % m_ram.size();
    return is_mbc2() ? static_cast<u8>(0xF0 | m_ram[actual_addr]) : m_ram[actual_addr];
}

void Cartridge::write_ram(u16 address, u8 value) noexcept {
    if (!m_ram_enabled) {
        return;
    }

    // Escritura a registros RTC en MBC3
    if (has_rtc() && m_rtc_select >= 0x08 && m_rtc_select <= 0x0C) {
        m_rtc_registers[m_rtc_select - 0x08] = value;
        return;
    }

    if (m_ram.empty()) {
        return;
    }

    size_t bank = (is_mbc1() && !m_banking_mode) ? 0 : m_ram_bank;
    size_t offset = (address - 0xA000);
    size_t actual_addr = (bank * 0x2000 + offset) % m_ram.size();
    m_ram[actual_addr] = is_mbc2() ? value & 0x0F : value;
}

std::string Cartridge::get_cartridge_type_name() const {
    switch (m_type) {
        case CartridgeType::RomOnly: return "ROM ONLY";
        case CartridgeType::Mbc1: return "MBC1";
        case CartridgeType::Mbc1Ram: return "MBC1 + RAM";
        case CartridgeType::Mbc1RamBat: return "MBC1 + RAM + BATTERY";
        case CartridgeType::Mbc2: return "MBC2";
        case CartridgeType::Mbc2Bat: return "MBC2 + BATTERY";
        case CartridgeType::Mbc3TimerBat: return "MBC3 + TIMER + BATTERY";
        case CartridgeType::Mbc3TimerRamBat: return "MBC3 + TIMER + RAM + BATTERY";
        case CartridgeType::Mbc3: return "MBC3";
        case CartridgeType::Mbc3Ram: return "MBC3 + RAM";
        case CartridgeType::Mbc3RamBat: return "MBC3 + RAM + BATTERY";
        case CartridgeType::Mbc5: return "MBC5";
        case CartridgeType::Mbc5Ram: return "MBC5 + RAM";
        case CartridgeType::Mbc5RamBat: return "MBC5 + RAM + BATTERY";
        case CartridgeType::Mbc5Rumble: return "MBC5 + RUMBLE";
        case CartridgeType::Mbc5RumbleRam: return "MBC5 + RUMBLE + RAM";
        case CartridgeType::Mbc5RumbleRamBat: return "MBC5 + RUMBLE + RAM + BATTERY";
        default: return "DESCONOCIDO";
    }
}

} // namespace tremu::core
