#pragma once

#include "core/types.hpp"
#include <array>
#include <vector>
#include <span>

namespace tremu::core {

class Apu {
public:
    explicit Apu();

    void reset() noexcept;
    void tick(u32 t_cycles) noexcept;

    // registres I/O de l'APU (0xFF10 - 0xFF3F)
    [[nodiscard]] u8 read_byte(u16 address) const noexcept;
    void write_byte(u16 address, u8 value) noexcept;

    // buffer estèreo intercalat (L, R a 48000 Hz)
    [[nodiscard]] std::span<const float> get_audio_buffer() const noexcept {
        return m_audio_buffer;
    }
    void clear_audio_buffer() noexcept {
        m_audio_buffer.clear();
    }

    struct ChannelLevels {
        float ch1 = 0.0f;
        float ch2 = 0.0f;
        float ch3 = 0.0f;
        float ch4 = 0.0f;
    };
    [[nodiscard]] ChannelLevels get_channel_levels() const noexcept {
        ChannelLevels l;
        if (m_ch1_enabled && !m_ch1_muted) l.ch1 = static_cast<float>(m_ch1_current_vol) / 15.0f;
        if (m_ch2_enabled && !m_ch2_muted) l.ch2 = static_cast<float>(m_ch2_current_vol) / 15.0f;
        if (m_ch3_enabled && !m_ch3_muted) {
            u8 shift = (m_ch3_volume >> 5) & 0x03;
            l.ch3 = (shift == 1) ? 1.0f : (shift == 2) ? 0.5f : (shift == 3) ? 0.25f : 0.0f;
        }
        if (m_ch4_enabled && !m_ch4_muted) l.ch4 = static_cast<float>(m_ch4_current_vol) / 15.0f;
        return l;
    }

    void set_channel_muted(int ch, bool muted) noexcept {
        if (ch == 1) m_ch1_muted = muted;
        else if (ch == 2) m_ch2_muted = muted;
        else if (ch == 3) m_ch3_muted = muted;
        else if (ch == 4) m_ch4_muted = muted;
    }

    [[nodiscard]] bool is_channel_muted(int ch) const noexcept {
        if (ch == 1) return m_ch1_muted;
        if (ch == 2) return m_ch2_muted;
        if (ch == 3) return m_ch3_muted;
        if (ch == 4) return m_ch4_muted;
        return false;
    }

private:
    friend class System;
    bool m_ch1_muted = false;
    bool m_ch2_muted = false;
    bool m_ch3_muted = false;
    bool m_ch4_muted = false;
    void step_frame_sequencer() noexcept;
    void step_volume_envelope(bool enabled, u8 vol_env_reg, u8& timer, u8& current_vol) noexcept;
    void step_ch1_sweep() noexcept;
    void sample_audio() noexcept;

    // registres de control
    u8 m_nr50 = 0x77; // 0xFF24: volum general L/R
    u8 m_nr51 = 0xF3; // 0xFF25: cap a on va cada canal (L/R)
    u8 m_nr52 = 0xF1; // 0xFF26: encès/apagat general

    // canal 1: ona quadrada amb sweep
    u8  m_ch1_sweep = 0x80; // NR10
    u8  m_ch1_duty_len = 0xBF; // NR11
    u8  m_ch1_vol_env = 0xF3; // NR12
    u16 m_ch1_freq = 0; // NR13 + NR14
    bool m_ch1_enabled = false;
    u32 m_ch1_timer = 0;
    u8  m_ch1_duty_step = 0;
    u8  m_ch1_current_vol = 0;
    u8  m_ch1_env_timer = 0;
    u8  m_ch1_length_timer = 0;
    bool m_ch1_length_enabled = false;
    u8  m_ch1_sweep_timer = 0;
    u16 m_ch1_shadow_freq = 0;
    bool m_ch1_sweep_enabled = false;

    // canal 2: ona quadrada normal
    u8  m_ch2_duty_len = 0x3F; // NR21
    u8  m_ch2_vol_env = 0x00; // NR22
    u16 m_ch2_freq = 0; // NR23 + NR24
    bool m_ch2_enabled = false;
    u32 m_ch2_timer = 0;
    u8  m_ch2_duty_step = 0;
    u8  m_ch2_current_vol = 0;
    u8  m_ch2_env_timer = 0;
    u8  m_ch2_length_timer = 0;
    bool m_ch2_length_enabled = false;

    // canal 3: ona de la RAM
    u8  m_ch3_enable = 0x7F; // NR30
    u8  m_ch3_length = 0xFF; // NR31
    u8  m_ch3_volume = 0x9F; // NR32
    u16 m_ch3_freq = 0; // NR33 + NR34
    bool m_ch3_enabled = false;
    u32 m_ch3_timer = 0;
    u8  m_ch3_wave_pos = 0;
    u16 m_ch3_length_timer = 0;
    bool m_ch3_length_enabled = false;
    std::array<u8, 16> m_wave_ram{}; // $FF30 - $FF3F

    // canal 4: soroll blanc
    u8  m_ch4_length = 0xFF; // NR41
    u8  m_ch4_vol_env = 0x00; // NR42
    u8  m_ch4_poly = 0x00; // NR43
    bool m_ch4_enabled = false;
    u32 m_ch4_timer = 0;
    u16 m_ch4_lfsr = 0x7FFF;
    u8  m_ch4_current_vol = 0;
    u8  m_ch4_env_timer = 0;
    u8  m_ch4_length_timer = 0;
    bool m_ch4_length_enabled = false;

    // seqüenciador de trames (512 Hz)
    u32 m_sequencer_timer = 0;
    u8  m_sequencer_step = 0;

    // filtre passaalt per treure el continu
    float m_filter_prev_in_l = 0.0f;
    float m_filter_prev_out_l = 0.0f;
    float m_filter_prev_in_r = 0.0f;
    float m_filter_prev_out_r = 0.0f;

    // acumulador per mostrejar a 48000 Hz sense deriva
    u32 m_sample_timer = 0;
    std::vector<float> m_audio_buffer;
};

} // namespace tremu::core
