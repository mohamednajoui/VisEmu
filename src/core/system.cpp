#include "core/system.hpp"
#include "core/cpu/disassembler.hpp"
#include <cstring>
#include <cstdio>
#include <tuple>
#include <bit>
#include <type_traits>
#include "core/state_io.hpp"

namespace tremu::core {

System::System()
    : m_bus(), m_cpu(m_bus) {
    reset();
}

bool System::load_rom(std::span<const uint8_t> rom_bytes) {
    std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
    bool ok = m_bus.cartridge.load(rom_bytes);
    if (ok) {
        m_rom_identity = fingerprint(rom_bytes);
        reset();
    }
    return ok;
}

void System::reset() {
    std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
    m_bus.reset();
    m_cpu.reset();
    m_total_cycles = 0;
    m_recent_audio.clear();
}

uint32_t System::step_instruction() {
    std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
    uint16_t pc = m_cpu.get_registers().pc;
    if (m_instruction_hook) {
        m_instruction_hook(pc);
    }
    uint32_t t_cycles = m_cpu.step();
    m_total_cycles += t_cycles;
    return t_cycles;
}

uint32_t System::step_frame() {
    std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
    // cada frame de la DMG dura 70224 cicles T, posem el tope per si la pantalla està apagada i no arriba VBlank
    constexpr uint32_t MAX_CYCLES_PER_FRAME = 70224;
    uint32_t cycles_done = 0;

    m_bus.ppu.clear_frame_ready();

    while (!m_bus.ppu.has_new_frame() && cycles_done < MAX_CYCLES_PER_FRAME) {
        cycles_done += step_instruction();
    }

    return cycles_done;
}

void System::set_button_state(Button button, bool pressed) {
    std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
    m_bus.joypad.set_button_state(button, pressed);
}

void System::set_serial_callback(SerialOutputCallback callback) {
    std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
    m_bus.serial.set_output_callback(std::move(callback));
}

uint8_t System::read_byte(uint16_t address) const {
    std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
    return m_bus.read_byte(address);
}

void System::write_byte(uint16_t address, uint8_t value) {
    std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
    m_bus.write_byte(address, value);
}

CpuRegistersView System::get_cpu_registers() const {
    std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
    const auto& reg = m_cpu.get_registers();
    return CpuRegistersView{
        .a = reg.a,
        .f = reg.f,
        .b = reg.b,
        .c = reg.c,
        .d = reg.d,
        .e = reg.e,
        .h = reg.h,
        .l = reg.l,
        .sp = reg.sp,
        .pc = reg.pc,
        .flag_z = reg.flag_z(),
        .flag_n = reg.flag_n(),
        .flag_h = reg.flag_h(),
        .flag_c = reg.flag_c(),
        .ime = m_cpu.is_ime(),
        .halted = m_cpu.is_halted()
    };
}

std::string System::disassemble(uint16_t address, uint8_t* out_length) const {
    uint8_t bytes[4] = {
        m_bus.read_byte(address),
        m_bus.read_byte(static_cast<uint16_t>(address + 1)),
        m_bus.read_byte(static_cast<uint16_t>(address + 2)),
        m_bus.read_byte(static_cast<uint16_t>(address + 3))
    };
    auto dis = disassemble_instruction(std::span<const uint8_t>(bytes, 4), 0);
    if (out_length) {
        *out_length = (dis.length > 0) ? dis.length : 1;
    }
    char buf[64];
    snprintf(buf, sizeof(buf), "$%04X: %s", address, dis.mnemonic.c_str());
    return std::string(buf);
}

std::span<const float> System::get_recent_audio_samples() const {
    std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
    auto buf = m_bus.apu.get_audio_buffer();
    if (!buf.empty()) {
        m_recent_audio.assign(buf.begin(), buf.end());
    }
    return m_recent_audio;
}

// només guardem l'estat real del hardware, les preferències i callbacks del host no hi entren
template<class Self> auto System::state_fields(Self& self) {
    return std::tie(
        self.m_total_cycles,
        self.m_cpu.m_reg.a,
        self.m_cpu.m_reg.f,
        self.m_cpu.m_reg.b,
        self.m_cpu.m_reg.c,
        self.m_cpu.m_reg.d,
        self.m_cpu.m_reg.e,
        self.m_cpu.m_reg.h,
        self.m_cpu.m_reg.l,
        self.m_cpu.m_reg.sp,
        self.m_cpu.m_reg.pc,
        self.m_cpu.m_ime,
        self.m_cpu.m_ime_pending,
        self.m_cpu.m_halted,
        self.m_cpu.m_halt_bug,
        self.m_bus.m_vram,
        self.m_bus.m_wram,
        self.m_bus.m_oam,
        self.m_bus.m_hram,
        self.m_bus.m_ie,
        self.m_bus.m_if,
        self.m_bus.cartridge.m_ram_enabled,
        self.m_bus.cartridge.m_rom_bank,
        self.m_bus.cartridge.m_ram_bank,
        self.m_bus.cartridge.m_banking_mode,
        self.m_bus.cartridge.m_rtc_registers,
        self.m_bus.cartridge.m_rtc_latched,
        self.m_bus.cartridge.m_rtc_select,
        self.m_bus.cartridge.m_rtc_latch_prep,
        self.m_bus.cartridge.m_rtc_cycles,
        self.m_bus.ppu.m_lcdc,
        self.m_bus.ppu.m_stat,
        self.m_bus.ppu.m_scy,
        self.m_bus.ppu.m_scx,
        self.m_bus.ppu.m_ly,
        self.m_bus.ppu.m_lyc,
        self.m_bus.ppu.m_bgp,
        self.m_bus.ppu.m_obp0,
        self.m_bus.ppu.m_obp1,
        self.m_bus.ppu.m_wy,
        self.m_bus.ppu.m_wx,
        self.m_bus.ppu.m_dot_clock,
        self.m_bus.ppu.m_window_line,
        self.m_bus.ppu.m_frame_ready,
        self.m_bus.ppu.m_framebuffer,
        self.m_bus.joypad.m_select_bits,
        self.m_bus.joypad.m_btn_right,
        self.m_bus.joypad.m_btn_left,
        self.m_bus.joypad.m_btn_up,
        self.m_bus.joypad.m_btn_down,
        self.m_bus.joypad.m_btn_a,
        self.m_bus.joypad.m_btn_b,
        self.m_bus.joypad.m_btn_select,
        self.m_bus.joypad.m_btn_start,
        self.m_bus.timer.m_internal_counter,
        self.m_bus.timer.m_tima,
        self.m_bus.timer.m_tma,
        self.m_bus.timer.m_tac,
        self.m_bus.timer.m_previous_bit,
        self.m_bus.timer.m_tima_overflow_delay,
        self.m_bus.serial.m_sb,
        self.m_bus.serial.m_sc,
        self.m_bus.serial.m_transferring,
        self.m_bus.serial.m_transfer_cycles,
        self.m_bus.apu.m_nr50,
        self.m_bus.apu.m_nr51,
        self.m_bus.apu.m_nr52,
        self.m_bus.apu.m_ch1_sweep,
        self.m_bus.apu.m_ch1_duty_len,
        self.m_bus.apu.m_ch1_vol_env,
        self.m_bus.apu.m_ch1_freq,
        self.m_bus.apu.m_ch1_enabled,
        self.m_bus.apu.m_ch1_timer,
        self.m_bus.apu.m_ch1_duty_step,
        self.m_bus.apu.m_ch1_current_vol,
        self.m_bus.apu.m_ch1_env_timer,
        self.m_bus.apu.m_ch1_length_timer,
        self.m_bus.apu.m_ch1_length_enabled,
        self.m_bus.apu.m_ch1_sweep_timer,
        self.m_bus.apu.m_ch1_shadow_freq,
        self.m_bus.apu.m_ch1_sweep_enabled,
        self.m_bus.apu.m_ch2_duty_len,
        self.m_bus.apu.m_ch2_vol_env,
        self.m_bus.apu.m_ch2_freq,
        self.m_bus.apu.m_ch2_enabled,
        self.m_bus.apu.m_ch2_timer,
        self.m_bus.apu.m_ch2_duty_step,
        self.m_bus.apu.m_ch2_current_vol,
        self.m_bus.apu.m_ch2_env_timer,
        self.m_bus.apu.m_ch2_length_timer,
        self.m_bus.apu.m_ch2_length_enabled,
        self.m_bus.apu.m_ch3_enable,
        self.m_bus.apu.m_ch3_length,
        self.m_bus.apu.m_ch3_volume,
        self.m_bus.apu.m_ch3_freq,
        self.m_bus.apu.m_ch3_enabled,
        self.m_bus.apu.m_ch3_timer,
        self.m_bus.apu.m_ch3_wave_pos,
        self.m_bus.apu.m_ch3_length_timer,
        self.m_bus.apu.m_ch3_length_enabled,
        self.m_bus.apu.m_wave_ram,
        self.m_bus.apu.m_ch4_length,
        self.m_bus.apu.m_ch4_vol_env,
        self.m_bus.apu.m_ch4_poly,
        self.m_bus.apu.m_ch4_enabled,
        self.m_bus.apu.m_ch4_timer,
        self.m_bus.apu.m_ch4_lfsr,
        self.m_bus.apu.m_ch4_current_vol,
        self.m_bus.apu.m_ch4_env_timer,
        self.m_bus.apu.m_ch4_length_timer,
        self.m_bus.apu.m_ch4_length_enabled,
        self.m_bus.apu.m_sequencer_timer,
        self.m_bus.apu.m_sequencer_step,
        self.m_bus.apu.m_filter_prev_in_l,
        self.m_bus.apu.m_filter_prev_out_l,
        self.m_bus.apu.m_filter_prev_in_r,
        self.m_bus.apu.m_filter_prev_out_r,
        self.m_bus.apu.m_sample_timer);
}

std::vector<uint8_t> System::save_state() const {
    std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
    static_assert(std::endian::native == std::endian::little);
    if (!has_cartridge()) return {};
    std::vector<uint8_t> state;
    state.reserve(120000 + m_bus.cartridge.get_ram_size());
    const char magic[] = "VISEMU_2";
    state.insert(state.end(), magic, magic + 8);
    auto append = [&](const auto& value) {
        using T = std::remove_cvref_t<decltype(value)>;
        if constexpr (std::is_same_v<T, bool>) {
            state.push_back(value ? 1 : 0);
        } else {
            const auto* data = reinterpret_cast<const uint8_t*>(&value);
            state.insert(state.end(), data, data + sizeof(value));
        }
    };
    append(m_rom_identity);
    std::apply([&](const auto&... field) { (append(field), ...); }, state_fields(*this));
    const auto ram = m_bus.cartridge.get_ram();
    state.insert(state.end(), ram.begin(), ram.end());
    append(fingerprint(state));
    return state;
}

bool System::load_state(std::span<const uint8_t> bytes) {
    std::lock_guard<std::recursive_mutex> lock(m_system_mutex);
    if (!has_cartridge() || bytes.size() < 24 || std::memcmp(bytes.data(), "VISEMU_2", 8) != 0) return false;
    uint64_t identity = 0, checksum = 0;
    std::memcpy(&identity, bytes.data() + 8, 8);
    std::memcpy(&checksum, bytes.data() + bytes.size() - 8, 8);
    if (identity != m_rom_identity || checksum != fingerprint(bytes.first(bytes.size() - 8))) return false;
    const auto fields = state_fields(*this);
    auto field_size = [](const auto& field) -> size_t {
        return std::is_same_v<std::remove_cvref_t<decltype(field)>, bool> ? 1 : sizeof(field);
    };
    const size_t size = std::apply([&](const auto&... field) { return (field_size(field) + ...); }, fields);
    auto& ram = m_bus.cartridge.get_ram_raw();
    if (bytes.size() != 24 + size + ram.size()) return false;
    size_t offset = 16;
    // comprovem tot el savestate abans de tocar cap registre, així si està corrupte no trenquem la partida
    auto validate = [&](const auto& field) {
        using T = std::remove_cvref_t<decltype(field)>;
        bool valid = true;
        if constexpr (std::is_same_v<T, bool>) valid = bytes[offset] <= 1;
        if constexpr (std::is_same_v<T, u8>) {
            const u8 value = bytes[offset];
            if (&field == &m_bus.ppu.m_ly) valid = value <= 153;
            if (&field == &m_bus.apu.m_ch1_duty_step || &field == &m_bus.apu.m_ch2_duty_step ||
                &field == &m_bus.apu.m_sequencer_step) valid = value < 8;
            if (&field == &m_bus.apu.m_ch3_wave_pos) valid = value < 32;
        }
        offset += field_size(field);
        return valid;
    };
    if (!std::apply([&](const auto&... field) { return (validate(field) && ...); }, fields)) return false;
    offset = 16;
    auto restore = [&](auto& field) {
        using T = std::remove_cvref_t<decltype(field)>;
        if constexpr (std::is_same_v<T, bool>) field = bytes[offset] != 0;
        else std::memcpy(&field, bytes.data() + offset, sizeof(field));
        offset += field_size(field);
    };
    std::apply([&](auto&... field) { (restore(field), ...); }, fields);
    std::copy_n(bytes.data() + offset, ram.size(), ram.begin());
    m_bus.apu.clear_audio_buffer();
    m_recent_audio.clear();
    return true;
}

std::unique_ptr<IEmulatorCore> create_emulator_core() {
    return std::make_unique<System>();
}

} // namespace tremu::core
