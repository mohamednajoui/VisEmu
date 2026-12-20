#pragma once

#include <cstdint>
#include <cstddef>
#include <span>
#include <string>
#include <functional>
#include <memory>
#include <array>
#include <vector>
#include <optional>

namespace tremu::core {

enum class Button : uint8_t {
    Right  = 0,
    Left   = 1,
    Up     = 2,
    Down   = 3,
    A      = 4,
    B      = 5,
    Select = 6,
    Start  = 7
};

enum class PaletteTheme : uint8_t {
    OriginalGreen = 0,
    PocketGrey    = 1,
    HighContrast  = 2,
    InvertedNight = 3
};

struct CpuRegistersView {
    uint8_t a, f, b, c, d, e, h, l;
    uint16_t sp, pc;
    bool flag_z, flag_n, flag_h, flag_c;
    bool ime;
    bool halted;
};

using SerialOutputCallback = std::function<void(char)>;

class IEmulatorCore {
public:
    virtual ~IEmulatorCore() = default;

    // Carga de cartucho
    virtual bool load_rom(std::span<const uint8_t> rom_bytes) = 0;
    virtual void reset() = 0;
    virtual std::string get_cartridge_title() const { return ""; }
    virtual bool has_cartridge() const { return false; }

    // Ejecución
    virtual uint32_t step_instruction() = 0; // Retorna ciclos T ejecutados
    virtual uint32_t step_frame() = 0;       // Ejecuta ~70224 ciclos T (1 frame)

    // Entradas
    virtual void set_button_state(Button button, bool pressed) = 0;

    // Redirección de puerto serie
    virtual void set_serial_callback(SerialOutputCallback callback) = 0;

    // Introspección directa de memoria
    virtual uint8_t read_byte(uint16_t address) const = 0;
    virtual void write_byte(uint16_t address, uint8_t value) = 0;

    // Estado de la CPU
    virtual CpuRegistersView get_cpu_registers() const = 0;
    virtual uint64_t get_total_cycles() const = 0;

    // Salidas Multimedia (Fase 2)
    virtual std::span<const uint32_t, 160 * 144> get_framebuffer() const = 0;
    virtual bool has_new_frame() const = 0;
    virtual void clear_frame_ready() = 0;
    virtual void set_palette_theme(PaletteTheme theme) = 0;
    virtual PaletteTheme get_palette_theme() const = 0;
    virtual void set_custom_palette(uint32_t c0, uint32_t c1, uint32_t c2, uint32_t c3) { (void)c0; (void)c1; (void)c2; (void)c3; }
    virtual void set_cpu_register(const std::string& reg, uint16_t value) { (void)reg; (void)value; }

    virtual std::span<const float> get_audio_buffer() const = 0;
    virtual void clear_audio_buffer() = 0;

    // VRAM / WRAM / OAM / HRAM para inspección de depuración y plugins
    virtual std::span<const uint8_t> get_vram() const = 0;
    virtual std::span<const uint8_t> get_wram() const = 0;
    virtual std::span<const uint8_t> get_oam() const = 0;
    virtual std::span<const uint8_t> get_hram() const { return {}; }

    // Metadatos de Cartucho
    virtual std::string get_cartridge_type_name() const { return "ROM"; }
    virtual size_t get_rom_size() const { return 0; }
    virtual size_t get_ram_size() const { return 0; }

    // Estados de Guardado (Save States)
    virtual std::vector<uint8_t> save_state() const { return {}; }
    virtual bool load_state(std::span<const uint8_t> state_bytes) { (void)state_bytes; return false; }

    virtual std::span<const uint8_t> get_cartridge_ram() const { return {}; }
    virtual void set_cartridge_ram(std::span<const uint8_t> ram) { (void)ram; }
    virtual uint16_t read_word(uint16_t address) const {
        return static_cast<uint16_t>(read_byte(address) | (read_byte(address + 1) << 8));
    }
    virtual void write_word(uint16_t address, uint16_t value) {
        write_byte(address, static_cast<uint8_t>(value & 0xFF));
        write_byte(address + 1, static_cast<uint8_t>((value >> 8) & 0xFF));
    }

    // Desensamblado e Inspección de CPU
    virtual std::string disassemble(uint16_t address, uint8_t* out_length = nullptr) const {
        if (out_length) *out_length = 1;
        (void)address;
        return "NOP";
    }
    virtual std::span<const float> get_recent_audio_samples() const { return {}; }
    virtual std::span<const uint8_t> get_rom_data() const { return {}; }
    virtual void request_interrupt(uint8_t bit) { (void)bit; }
    virtual std::pair<uint8_t, uint8_t> get_interrupts() const { return {uint8_t(0), uint8_t(0)}; }

    struct ApuLevels { float ch1 = 0.0f; float ch2 = 0.0f; float ch3 = 0.0f; float ch4 = 0.0f; };
    virtual ApuLevels get_apu_levels() const { return {}; }
    virtual void set_channel_muted(int ch, bool muted) { (void)ch; (void)muted; }
    virtual bool is_channel_muted(int ch) const { (void)ch; return false; }

    // Capas PPU y colores
    virtual void set_layer_visible(const std::string& layer, bool visible) { (void)layer; (void)visible; }
    virtual bool is_layer_visible(const std::string& layer) const { (void)layer; return true; }
    virtual std::array<uint32_t, 4> get_current_palette_colors() const { return {}; }

    // RTC MBC3 (un juego, etc.)
    struct RtcData { uint8_t seconds = 0; uint8_t minutes = 0; uint8_t hours = 0; uint8_t day_low = 0; uint8_t day_high = 0; };
    virtual RtcData get_rtc_data() const { return {}; }
    virtual void set_rtc_data(const RtcData& rtc) { (void)rtc; }

    // Bancos de memoria ROM y RAM
    virtual uint16_t get_current_rom_bank() const { return 1; }
    virtual uint8_t get_current_ram_bank() const { return 0; }
    virtual size_t get_rom_bank_count() const { return 1; }
    virtual size_t get_ram_bank_count() const { return 1; }

    // Modificación de flags de CPU
    virtual void set_cpu_flag(const std::string& flag, bool value) { (void)flag; (void)value; }

    // Efectos Raster y Paletas por Scanline (Copper FX)
    virtual void set_scanline_palette(int scanline, uint32_t c0, uint32_t c1, uint32_t c2, uint32_t c3) {
        (void)scanline; (void)c0; (void)c1; (void)c2; (void)c3;
    }
    virtual void clear_scanline_palettes() {}
    virtual void set_scanline_scroll_x(int scanline, int8_t offset) { (void)scanline; (void)offset; }
    virtual void clear_scanline_scroll() {}

    // Volcado y carga directa de memoria SRAM (Save Data)
    virtual bool dump_sram_to_file(const std::string& path) const { (void)path; return false; }
    virtual bool load_sram_from_file(const std::string& path) { (void)path; return false; }

    // Ganchos de Hardware en tiempo real (Hooks de Profiler, Watchpoints, Scanlines y Serial)
    using InstructionHook = std::function<void(uint16_t pc)>;
    using MemoryAccessHook = std::function<void(uint16_t addr, uint8_t val, bool is_write)>;
    using ScanlineHook = std::function<void(uint8_t line)>;
    using SerialHook = std::function<void(uint8_t byte)>;
    using RomReadHook = std::function<std::optional<uint8_t>(uint16_t addr, uint8_t rom_val)>;

    struct RomPatch {
        uint16_t address = 0;
        uint8_t  value = 0;
        int16_t  compare = -1; // -1 indica que no hay byte de comparacion (codigo Game Genie de 6 caracteres)
    };

    virtual void set_instruction_hook(InstructionHook hook) { (void)hook; }
    virtual void set_memory_access_hook(MemoryAccessHook hook) { (void)hook; }
    virtual void set_scanline_hook(ScanlineHook hook) { (void)hook; }
    virtual void set_serial_hook(SerialHook hook) { (void)hook; }
    virtual void set_rom_read_hook(RomReadHook hook) { (void)hook; }
    virtual void set_rom_patches(std::span<const RomPatch> patches) { (void)patches; }
    virtual void clear_rom_patches() {}
    virtual void send_serial_byte(uint8_t byte) { (void)byte; }
    virtual void set_rom_bank(uint16_t bank) { (void)bank; }
    virtual void set_ram_bank(uint8_t bank) { (void)bank; }
};

// Factoría de creación del Core
std::unique_ptr<IEmulatorCore> create_emulator_core();

} // namespace tremu::core
