#include "core/bus/bus.hpp"

namespace tremu::core {

Bus::Bus()
    : cartridge(),
      timer([this](u8 bit) { request_interrupt(bit); }),
      serial([this](u8 bit) { request_interrupt(bit); }),
      joypad([this](u8 bit) { request_interrupt(bit); }),
      ppu([this](u8 bit) { request_interrupt(bit); }),
      apu() {
    reset();
}

void Bus::reset() noexcept {
    m_vram.fill(0);
    m_wram.fill(0);
    m_oam.fill(0);
    m_hram.fill(0);

    m_ie = 0x00;
    m_if = 0xE1;

    cartridge.reset_banking();
    timer.reset();
    serial.reset();
    joypad.reset();
    ppu.reset();
    apu.reset();
}

void Bus::tick(u32 t_cycles) noexcept {
    cartridge.tick(t_cycles);
    timer.tick(t_cycles);
    serial.tick(t_cycles);
    ppu.tick(t_cycles, m_vram, m_oam);
    apu.tick(t_cycles);
}

void Bus::do_dma(u8 high_byte) noexcept {
    u16 source_base = static_cast<u16>(high_byte) << 8;
    for (u16 i = 0; i < 0xA0; ++i) {
        m_oam[i] = read_byte(source_base + i);
    }
}

u8 Bus::read_byte(u16 address) const noexcept {
    u8 val = 0xFF;
    // 1. ROM Banco 0 y Banco 1..N (0x0000 - 0x7FFF)
    if (address < 0x8000) {
        val = cartridge.read_rom(address);
        for (const auto& patch : rom_patches) {
            if (patch.address == address) {
                if (patch.compare < 0 || static_cast<u8>(patch.compare) == val) {
                    val = patch.value;
                    break;
                }
            }
        }
        if (rom_read_hook) {
            if (auto patched = rom_read_hook(address, val); patched.has_value()) {
                val = *patched;
            }
        }
    }
    // 2. VRAM (0x8000 - 0x9FFF)
    else if (address < 0xA000) {
        val = m_vram[address - 0x8000];
    }
    // 3. RAM Externa del Cartucho (0xA000 - 0xBFFF)
    else if (address < 0xC000) {
        val = cartridge.read_ram(address);
    }
    // 4. WRAM Banco 0 y Banco 1 (0xC000 - 0xDFFF)
    else if (address < 0xE000) {
        val = m_wram[address - 0xC000];
    }
    // 5. Echo RAM (0xE000 - 0xFDFF -> Reflejo de 0xC000 - 0xDDFF)
    else if (address < 0xFE00) {
        val = m_wram[address - 0xE000];
    }
    // 6. OAM (0xFE00 - 0xFE9F)
    else if (address < 0xFEA0) {
        val = m_oam[address - 0xFE00];
    }
    // 7. Área no usable (0xFEA0 - 0xFEFF)
    else if (address < 0xFF00) {
        val = 0xFF;
    }
    // 8. Registros I/O (0xFF00 - 0xFF7F)
    else if (address < 0xFF80) {
        switch (address) {
            case 0xFF00: val = joypad.read_byte(); break;
            case 0xFF01:
            case 0xFF02: val = serial.read_byte(address); break;
            case 0xFF04:
            case 0xFF05:
            case 0xFF06:
            case 0xFF07: val = timer.read_byte(address); break;
            case 0xFF0F: val = m_if | 0xE0; break;
            default:
                if (address >= 0xFF10 && address <= 0xFF3F) {
                    val = apu.read_byte(address);
                } else if (address >= 0xFF40 && address <= 0xFF4B) {
                    val = ppu.read_byte(address);
                } else {
                    val = 0xFF;
                }
                break;
        }
    }
    // 9. High RAM (HRAM) (0xFF80 - 0xFFFE)
    else if (address < 0xFFFF) {
        val = m_hram[address - 0xFF80];
    }
    // 10. Interrupt Enable Register (IE) (0xFFFF)
    else {
        val = m_ie;
    }

    if (memory_hook) {
        memory_hook(address, val, false);
    }
    return val;
}

void Bus::write_byte(u16 address, u8 value) noexcept {
    if (memory_hook) {
        memory_hook(address, value, true);
    }

    // 1. Escritura a ROM / Controladores MBC (0x0000 - 0x7FFF)
    if (address < 0x8000) {
        cartridge.write_rom(address, value);
        return;
    }

    // 2. VRAM (0x8000 - 0x9FFF)
    if (address < 0xA000) {
        m_vram[address - 0x8000] = value;
        return;
    }

    // 3. RAM Externa del Cartucho (0xA000 - 0xBFFF)
    if (address < 0xC000) {
        cartridge.write_ram(address, value);
        return;
    }

    // 4. WRAM (0xC000 - 0xDFFF)
    if (address < 0xE000) {
        m_wram[address - 0xC000] = value;
        return;
    }

    // 5. Echo RAM (0xE000 - 0xFDFF)
    if (address < 0xFE00) {
        m_wram[address - 0xE000] = value;
        return;
    }

    // 6. OAM (0xFE00 - 0xFE9F)
    if (address < 0xFEA0) {
        m_oam[address - 0xFE00] = value;
        return;
    }

    // 7. Área no usable (0xFEA0 - 0xFEFF)
    if (address < 0xFF00) {
        return;
    }

    // 8. Registros I/O (0xFF00 - 0xFF7F)
    if (address < 0xFF80) {
        switch (address) {
            case 0xFF00:
                joypad.write_byte(value);
                return;

            case 0xFF01:
            case 0xFF02:
                serial.write_byte(address, value);
                return;

            case 0xFF04:
            case 0xFF05:
            case 0xFF06:
            case 0xFF07:
                timer.write_byte(address, value);
                return;

            case 0xFF0F:
                m_if = value;
                return;

            case 0xFF46:
                do_dma(value);
                return;

            default:
                // APU: 0xFF10 - 0xFF3F
                if (address >= 0xFF10 && address <= 0xFF3F) {
                    apu.write_byte(address, value);
                    return;
                }
                // PPU: 0xFF40 - 0xFF4B
                if (address >= 0xFF40 && address <= 0xFF4B) {
                    ppu.write_byte(address, value);
                    return;
                }
                return;
        }
    }

    // 9. High RAM (HRAM) (0xFF80 - 0xFFFE)
    if (address < 0xFFFF) {
        m_hram[address - 0xFF80] = value;
        return;
    }

    // 10. Interrupt Enable Register (IE) (0xFFFF)
    if (address == 0xFFFF) {
        m_ie = value;
        return;
    }
}

} // namespace tremu::core
