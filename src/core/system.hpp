#pragma once

#include "tremu/core.hpp"
#include "core/bus/bus.hpp"
#include "core/cpu/cpu.hpp"
#include <fstream>
#include <mutex>
#include "core/state_io.hpp"

namespace tremu::core {

class System : public IEmulatorCore {
public:
    System();
    ~System() override = default;

    bool load_rom(std::span<const uint8_t> rom_bytes) override;
    void reset() override;
    [[nodiscard]] std::string get_cartridge_title() const override {
        return m_bus.cartridge.get_title();
    }
    [[nodiscard]] bool has_cartridge() const override {
        return m_bus.cartridge.is_valid();
    }

    uint32_t step_instruction() override;
    uint32_t step_frame() override;

    void set_button_state(Button button, bool pressed) override;
    void set_serial_callback(SerialOutputCallback callback) override;

    [[nodiscard]] uint8_t read_byte(uint16_t address) const override;
    void write_byte(uint16_t address, uint8_t value) override;

    [[nodiscard]] CpuRegistersView get_cpu_registers() const override;
    [[nodiscard]] uint64_t get_total_cycles() const override { return m_total_cycles; }

    [[nodiscard]] std::span<const uint32_t, 160 * 144> get_framebuffer() const override {
        return m_bus.ppu.get_framebuffer();
    }
    [[nodiscard]] bool has_new_frame() const override { return m_bus.ppu.has_new_frame(); }
    void clear_frame_ready() override { m_bus.ppu.clear_frame_ready(); }

    void set_palette_theme(PaletteTheme theme) override {
        m_bus.ppu.set_palette_theme(theme);
    }
    [[nodiscard]] PaletteTheme get_palette_theme() const override {
        return m_bus.ppu.get_palette_theme();
    }
    void set_custom_palette(uint32_t c0, uint32_t c1, uint32_t c2, uint32_t c3) override {
        m_bus.ppu.set_custom_palette(c0, c1, c2, c3);
    }
    void set_cpu_register(const std::string& reg, uint16_t value) override {
        auto& r = m_cpu.get_registers();
        if (reg == "A" || reg == "a") r.a = static_cast<uint8_t>(value);
        else if (reg == "B" || reg == "b") r.b = static_cast<uint8_t>(value);
        else if (reg == "C" || reg == "c") r.c = static_cast<uint8_t>(value);
        else if (reg == "D" || reg == "d") r.d = static_cast<uint8_t>(value);
        else if (reg == "E" || reg == "e") r.e = static_cast<uint8_t>(value);
        else if (reg == "H" || reg == "h") r.h = static_cast<uint8_t>(value);
        else if (reg == "L" || reg == "l") r.l = static_cast<uint8_t>(value);
        else if (reg == "F" || reg == "f") r.f = static_cast<uint8_t>(value);
        else if (reg == "PC" || reg == "pc") r.pc = value;
        else if (reg == "SP" || reg == "sp") r.sp = value;
    }

    [[nodiscard]] std::span<const float> get_audio_buffer() const override {
        return m_bus.apu.get_audio_buffer();
    }
    void clear_audio_buffer() override {
        std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
        const auto samples = m_bus.apu.get_audio_buffer();
        if (!samples.empty()) m_recent_audio.assign(samples.begin(), samples.end());
        m_bus.apu.clear_audio_buffer();
    }

    [[nodiscard]] std::span<const uint8_t> get_vram() const override { return m_bus.get_vram(); }
    [[nodiscard]] std::span<const uint8_t> get_wram() const override { return m_bus.get_wram(); }
    [[nodiscard]] std::span<const uint8_t> get_oam() const override { return m_bus.get_oam(); }
    [[nodiscard]] std::span<const uint8_t> get_hram() const override { return m_bus.get_hram(); }

    [[nodiscard]] std::string get_cartridge_type_name() const override { return m_bus.cartridge.get_cartridge_type_name(); }
    [[nodiscard]] size_t get_rom_size() const override { return m_bus.cartridge.get_rom_size(); }
    [[nodiscard]] size_t get_ram_size() const override { return m_bus.cartridge.get_ram_size(); }

    [[nodiscard]] std::vector<uint8_t> save_state() const override;
    bool load_state(std::span<const uint8_t> state_bytes) override;

    [[nodiscard]] std::span<const uint8_t> get_cartridge_ram() const override {
        return m_bus.cartridge.get_ram();
    }
    void set_cartridge_ram(std::span<const uint8_t> ram) override {
        auto& target = m_bus.cartridge.get_ram_raw();
        if (!target.empty() && target.size() == ram.size()) {
            std::copy(ram.begin(), ram.end(), target.begin());
        }
    }

    [[nodiscard]] std::string disassemble(uint16_t address, uint8_t* out_length = nullptr) const override;
    [[nodiscard]] std::span<const float> get_recent_audio_samples() const override;
    [[nodiscard]] std::span<const uint8_t> get_rom_data() const override {
        return m_bus.cartridge.get_rom();
    }
    void request_interrupt(uint8_t bit) override {
        m_bus.request_interrupt(bit);
    }
    [[nodiscard]] std::pair<uint8_t, uint8_t> get_interrupts() const override {
        return { m_bus.get_ie(), m_bus.get_if() };
    }
    [[nodiscard]] ApuLevels get_apu_levels() const override {
        auto lvl = m_bus.apu.get_channel_levels();
        return { lvl.ch1, lvl.ch2, lvl.ch3, lvl.ch4 };
    }
    void set_channel_muted(int ch, bool muted) override { m_bus.apu.set_channel_muted(ch, muted); }
    [[nodiscard]] bool is_channel_muted(int ch) const override { return m_bus.apu.is_channel_muted(ch); }

    void set_layer_visible(const std::string& layer, bool visible) override {
        m_bus.ppu.set_layer_visible(layer, visible);
    }
    [[nodiscard]] bool is_layer_visible(const std::string& layer) const override {
        return m_bus.ppu.is_layer_visible(layer);
    }
    [[nodiscard]] std::array<uint32_t, 4> get_current_palette_colors() const override {
        return m_bus.ppu.get_current_colors();
    }

    [[nodiscard]] RtcData get_rtc_data() const override {
        auto r = m_bus.cartridge.get_rtc_data();
        return RtcData{ r.seconds, r.minutes, r.hours, r.day_low, r.day_high };
    }
    void set_rtc_data(const RtcData& rtc) override {
        Cartridge::RtcData r{ rtc.seconds, rtc.minutes, rtc.hours, rtc.day_low, rtc.day_high };
        m_bus.cartridge.set_rtc_data(r);
    }

    [[nodiscard]] uint16_t get_current_rom_bank() const override {
        return m_bus.cartridge.get_rom_bank();
    }
    [[nodiscard]] uint8_t get_current_ram_bank() const override {
        return m_bus.cartridge.get_ram_bank();
    }
    [[nodiscard]] size_t get_rom_bank_count() const override {
        size_t sz = m_bus.cartridge.get_rom_size();
        return sz == 0 ? 2 : std::max<size_t>(2, sz / 0x4000);
    }
    [[nodiscard]] size_t get_ram_bank_count() const override {
        size_t sz = m_bus.cartridge.get_ram_size();
        return sz == 0 ? 0 : (sz + 0x1FFF) / 0x2000;
    }

    void set_cpu_flag(const std::string& flag, bool value) override {
        auto& r = m_cpu.get_registers();
        if (flag == "z" || flag == "Z") r.set_flag_z(value);
        else if (flag == "n" || flag == "N") r.set_flag_n(value);
        else if (flag == "h" || flag == "H") r.set_flag_h(value);
        else if (flag == "c" || flag == "C") r.set_flag_c(value);
    }

    void set_scanline_palette(int scanline, uint32_t c0, uint32_t c1, uint32_t c2, uint32_t c3) override {
        m_bus.ppu.set_scanline_palette(scanline, c0, c1, c2, c3);
    }
    void clear_scanline_palettes() override {
        m_bus.ppu.clear_scanline_palettes();
    }
    void set_scanline_scroll_x(int scanline, int8_t offset) override {
        m_bus.ppu.set_scanline_scroll_x(scanline, offset);
    }
    void clear_scanline_scroll() override {
        m_bus.ppu.clear_scanline_scroll();
    }

    bool dump_sram_to_file(const std::string& path) const override {
        std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
        const auto ram = m_bus.cartridge.get_ram();
        return !ram.empty() && write_file_atomic(tremu::core::utf8_path(path), ram);
    }

    bool load_sram_from_file(const std::string& path) override {
        std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
        auto& target = m_bus.cartridge.get_ram_raw();
        std::vector<uint8_t> data;
        if (target.empty() || !read_file(tremu::core::utf8_path(path), data, target.size()) || data.size() != target.size()) return false;
        target = std::move(data);
        return true;
    }

    void set_instruction_hook(InstructionHook hook) override {
        std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
        m_instruction_hook = std::move(hook);
    }
    void set_memory_access_hook(MemoryAccessHook hook) override {
        std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
        m_bus.memory_hook = std::move(hook);
    }
    void set_scanline_hook(ScanlineHook hook) override {
        std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
        m_bus.ppu.set_scanline_hook(std::move(hook));
    }
    void set_serial_hook(SerialHook hook) override {
        std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
        m_bus.serial.set_output_callback([h = std::move(hook)](char c) {
            if (h) h(static_cast<uint8_t>(c));
        });
    }
    void set_rom_read_hook(RomReadHook hook) override {
        std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
        m_bus.rom_read_hook = std::move(hook);
    }
    void set_rom_patches(std::span<const RomPatch> patches) override {
        std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
        m_bus.rom_patches.clear();
        m_bus.rom_patches.reserve(patches.size());
        for (const auto& p : patches) {
            m_bus.rom_patches.push_back({ p.address, p.value, p.compare });
        }
    }
    void clear_rom_patches() override {
        std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
        m_bus.rom_patches.clear();
    }
    void send_serial_byte(uint8_t byte) override {
        std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
        m_bus.serial.inject_byte(byte);
    }
    void set_rom_bank(uint16_t bank) override {
        std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
        m_bus.cartridge.set_rom_bank(bank);
    }
    void set_ram_bank(uint8_t bank) override {
        std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
        m_bus.cartridge.set_ram_bank(bank);
    }

    [[nodiscard]] Bus& get_bus() noexcept { return m_bus; }
    [[nodiscard]] Cpu& get_cpu() noexcept { return m_cpu; }

private:
    template<class Self> static auto state_fields(Self& self);
    uint64_t m_rom_identity = 0;
    mutable std::recursive_mutex m_system_mutex;
    InstructionHook m_instruction_hook;
    Bus m_bus;
    Cpu m_cpu;
    uint64_t m_total_cycles = 0;
    mutable std::vector<float> m_recent_audio;
};

} // namespace tremu::core
