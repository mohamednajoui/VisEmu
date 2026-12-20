#include "core/apu/apu.hpp"
#include <algorithm>
#include <cmath>

namespace tremu::core {

static constexpr std::array<std::array<u8, 8>, 4> DUTY_PATTERNS = {{
    {0, 0, 0, 0, 0, 0, 0, 1}, // 12.5%
    {1, 0, 0, 0, 0, 0, 0, 1}, // 25%
    {1, 0, 0, 0, 0, 1, 1, 1}, // 50%
    {0, 1, 1, 1, 1, 1, 1, 0}  // 75%
}};

Apu::Apu() {
    reset();
}

void Apu::reset() noexcept {
    m_nr50 = 0x77;
    m_nr51 = 0xF3;
    m_nr52 = 0xF1;

    m_ch1_sweep = 0x80;
    m_ch1_duty_len = 0xBF;
    m_ch1_vol_env = 0xF3;
    m_ch1_freq = 0;
    m_ch1_enabled = false;
    m_ch1_timer = 0;
    m_ch1_duty_step = 0;
    m_ch1_current_vol = 0;
    m_ch1_env_timer = 0;
    m_ch1_length_timer = 0;
    m_ch1_length_enabled = false;
    m_ch1_sweep_timer = 0;
    m_ch1_shadow_freq = 0;
    m_ch1_sweep_enabled = false;

    m_ch2_duty_len = 0x3F;
    m_ch2_vol_env = 0x00;
    m_ch2_freq = 0;
    m_ch2_enabled = false;
    m_ch2_timer = 0;
    m_ch2_duty_step = 0;
    m_ch2_current_vol = 0;
    m_ch2_env_timer = 0;
    m_ch2_length_timer = 0;
    m_ch2_length_enabled = false;

    m_ch3_enable = 0x7F;
    m_ch3_length = 0xFF;
    m_ch3_volume = 0x9F;
    m_ch3_freq = 0;
    m_ch3_enabled = false;
    m_ch3_timer = 0;
    m_ch3_wave_pos = 0;
    m_ch3_length_timer = 0;
    m_ch3_length_enabled = false;
    m_wave_ram.fill(0x00);

    m_ch4_length = 0xFF;
    m_ch4_vol_env = 0x00;
    m_ch4_poly = 0x00;
    m_ch4_enabled = false;
    m_ch4_timer = 0;
    m_ch4_lfsr = 0x7FFF;
    m_ch4_current_vol = 0;
    m_ch4_env_timer = 0;
    m_ch4_length_timer = 0;
    m_ch4_length_enabled = false;

    m_sequencer_timer = 0;
    m_sequencer_step = 0;
    m_sample_timer = 0;
    m_audio_buffer.clear();

    m_filter_prev_in_l = 0.0f;
    m_filter_prev_out_l = 0.0f;
    m_filter_prev_in_r = 0.0f;
    m_filter_prev_out_r = 0.0f;
}

void Apu::step_volume_envelope(bool enabled, u8 vol_env_reg, u8& timer, u8& current_vol) noexcept {
    if (!enabled) return;
    u8 period = vol_env_reg & 0x07;
    if (period == 0) return;

    if (timer > 0) {
        timer--;
    }
    if (timer == 0) {
        timer = period;
        bool increase = test_bit(vol_env_reg, 3);
        if (increase && current_vol < 15) {
            current_vol++;
        } else if (!increase && current_vol > 0) {
            current_vol--;
        }
    }
}

void Apu::step_ch1_sweep() noexcept {
    if (!m_ch1_enabled || !m_ch1_sweep_enabled) return;
    u8 period = (m_ch1_sweep >> 4) & 0x07;
    if (period == 0) return;

    if (m_ch1_sweep_timer > 0) {
        m_ch1_sweep_timer--;
    }
    if (m_ch1_sweep_timer == 0) {
        m_ch1_sweep_timer = (period == 0 ? 8 : period);
        u8 shift = m_ch1_sweep & 0x07;
        if (shift > 0) {
            u16 delta = m_ch1_shadow_freq >> shift;
            bool decrease = test_bit(m_ch1_sweep, 3);
            u16 new_freq = decrease ? (m_ch1_shadow_freq - delta) : (m_ch1_shadow_freq + delta);
            if (new_freq > 2047) {
                m_ch1_enabled = false;
            } else {
                m_ch1_shadow_freq = new_freq;
                m_ch1_freq = new_freq;
            }
        }
    }
}

void Apu::step_frame_sequencer() noexcept {
    m_sequencer_step = (m_sequencer_step + 1) % 8;

    // Pasos pares (0, 2, 4, 6): Reloj de longitud (256 Hz)
    if (m_sequencer_step % 2 == 0) {
        if (m_ch1_length_enabled && m_ch1_length_timer > 0) {
            if (--m_ch1_length_timer == 0) m_ch1_enabled = false;
        }
        if (m_ch2_length_enabled && m_ch2_length_timer > 0) {
            if (--m_ch2_length_timer == 0) m_ch2_enabled = false;
        }
        if (m_ch3_length_enabled && m_ch3_length_timer > 0) {
            if (--m_ch3_length_timer == 0) m_ch3_enabled = false;
        }
        if (m_ch4_length_enabled && m_ch4_length_timer > 0) {
            if (--m_ch4_length_timer == 0) m_ch4_enabled = false;
        }
    }

    // Pasos 2, 6: Barrido de frecuencia Ch1 (128 Hz)
    if (m_sequencer_step == 2 || m_sequencer_step == 6) {
        step_ch1_sweep();
    }

    // Paso 7: Envolvente de volumen (64 Hz)
    if (m_sequencer_step == 7) {
        step_volume_envelope(m_ch1_enabled, m_ch1_vol_env, m_ch1_env_timer, m_ch1_current_vol);
        step_volume_envelope(m_ch2_enabled, m_ch2_vol_env, m_ch2_env_timer, m_ch2_current_vol);
        step_volume_envelope(m_ch4_enabled, m_ch4_vol_env, m_ch4_env_timer, m_ch4_current_vol);
    }
}

void Apu::sample_audio() noexcept {
    if (!test_bit(m_nr52, 7)) {
        m_audio_buffer.push_back(0.0f);
        m_audio_buffer.push_back(0.0f);
        return;
    }

    float ch1_sample = 0.0f;
    if (m_ch1_enabled && !m_ch1_muted) {
        u8 duty_idx = (m_ch1_duty_len >> 6) & 0x03;
        float val = DUTY_PATTERNS[duty_idx][m_ch1_duty_step] ? 1.0f : -1.0f;
        ch1_sample = val * (static_cast<float>(m_ch1_current_vol) / 15.0f);
    }

    float ch2_sample = 0.0f;
    if (m_ch2_enabled && !m_ch2_muted) {
        u8 duty_idx = (m_ch2_duty_len >> 6) & 0x03;
        float val = DUTY_PATTERNS[duty_idx][m_ch2_duty_step] ? 1.0f : -1.0f;
        ch2_sample = val * (static_cast<float>(m_ch2_current_vol) / 15.0f);
    }

    float ch3_sample = 0.0f;
    if (m_ch3_enabled && !m_ch3_muted && test_bit(m_ch3_enable, 7)) {
        u8 byte = m_wave_ram[m_ch3_wave_pos / 2];
        u8 sample4 = (m_ch3_wave_pos % 2 == 0) ? (byte >> 4) : (byte & 0x0F);
        u8 shift = (m_ch3_volume >> 5) & 0x03;
        if (shift > 0) {
            sample4 >>= (shift - 1);
        } else {
            sample4 = 0;
        }
        ch3_sample = (static_cast<float>(sample4) / 7.5f) - 1.0f;
    }

    float ch4_sample = 0.0f;
    if (m_ch4_enabled && !m_ch4_muted) {
        float val = (!test_bit(m_ch4_lfsr, 0)) ? 1.0f : -1.0f;
        ch4_sample = val * (static_cast<float>(m_ch4_current_vol) / 15.0f);
    }

    // Mezcla estéreo según NR51 y NR50
    float raw_right = 0.0f;
    float raw_left = 0.0f;

    if (test_bit(m_nr51, 0)) raw_right += ch1_sample;
    if (test_bit(m_nr51, 1)) raw_right += ch2_sample;
    if (test_bit(m_nr51, 2)) raw_right += ch3_sample;
    if (test_bit(m_nr51, 3)) raw_right += ch4_sample;

    if (test_bit(m_nr51, 4)) raw_left += ch1_sample;
    if (test_bit(m_nr51, 5)) raw_left += ch2_sample;
    if (test_bit(m_nr51, 6)) raw_left += ch3_sample;
    if (test_bit(m_nr51, 7)) raw_left += ch4_sample;

    float vol_left  = (static_cast<float>((m_nr50 >> 4) & 0x07) + 1.0f) / 8.0f;
    float vol_right = (static_cast<float>(m_nr50 & 0x07) + 1.0f) / 8.0f;

    // Filtro High-Pass DC Blocking para eliminar componentes continuas y ruido estático
    constexpr float alpha = 0.996f;
    float filtered_l = alpha * (m_filter_prev_out_l + raw_left - m_filter_prev_in_l);
    float filtered_r = alpha * (m_filter_prev_out_r + raw_right - m_filter_prev_in_r);
    m_filter_prev_in_l = raw_left;   m_filter_prev_out_l = filtered_l;
    m_filter_prev_in_r = raw_right;  m_filter_prev_out_r = filtered_r;

    float final_l = std::clamp((filtered_l * 0.25f) * vol_left, -1.0f, 1.0f);
    float final_r = std::clamp((filtered_r * 0.25f) * vol_right, -1.0f, 1.0f);

    m_audio_buffer.push_back(final_l);
    m_audio_buffer.push_back(final_r);
}

void Apu::tick(u32 t_cycles) noexcept {
    // 1. Secuenciador de tramas (cada 8192 ciclos T = 512 Hz)
    m_sequencer_timer += t_cycles;
    while (m_sequencer_timer >= 8192) {
        m_sequencer_timer -= 8192;
        step_frame_sequencer();
    }

    // 2. Canales 1 y 2 (Generación de onda cuadrada)
    if (m_ch1_enabled) {
        m_ch1_timer += t_cycles;
        u32 period = (2048 - m_ch1_freq) * 4;
        if (period > 0 && m_ch1_timer >= period) {
            m_ch1_timer %= period;
            m_ch1_duty_step = (m_ch1_duty_step + 1) % 8;
        }
    }

    if (m_ch2_enabled) {
        m_ch2_timer += t_cycles;
        u32 period = (2048 - m_ch2_freq) * 4;
        if (period > 0 && m_ch2_timer >= period) {
            m_ch2_timer %= period;
            m_ch2_duty_step = (m_ch2_duty_step + 1) % 8;
        }
    }

    // 3. Canal 3 (Onda arbitraria)
    if (m_ch3_enabled) {
        m_ch3_timer += t_cycles;
        u32 period = (2048 - m_ch3_freq) * 2;
        if (period > 0 && m_ch3_timer >= period) {
            m_ch3_timer %= period;
            m_ch3_wave_pos = (m_ch3_wave_pos + 1) % 32;
        }
    }

    // 4. Canal 4 (Ruido blanco)
    if (m_ch4_enabled) {
        m_ch4_timer += t_cycles;
        u8 s = (m_ch4_poly >> 4) & 0x0F;
        u8 r = m_ch4_poly & 0x07;
        u32 period = (r == 0 ? 8 : (r * 16)) << s;
        if (period > 0 && m_ch4_timer >= period) {
            m_ch4_timer %= period;
            bool xor_res = test_bit(m_ch4_lfsr, 0) ^ test_bit(m_ch4_lfsr, 1);
            m_ch4_lfsr = (m_ch4_lfsr >> 1) | (xor_res ? 0x4000 : 0);
            if (test_bit(m_ch4_poly, 3)) { // Paso de 7 bits
                m_ch4_lfsr = (m_ch4_lfsr & ~0x0040) | (xor_res ? 0x0040 : 0);
            }
        }
    }

    // 5. Muestreo de audio exacto a 48000 Hz sin desincronización
    // 4194304 Hz CPU clock -> 48000 Hz sample clock
    m_sample_timer += 48000 * t_cycles;
    while (m_sample_timer >= 4194304) {
        m_sample_timer -= 4194304;
        sample_audio();
    }
}

u8 Apu::read_byte(u16 address) const noexcept {
    switch (address) {
        case 0xFF10: return m_ch1_sweep | 0x80;
        case 0xFF11: return m_ch1_duty_len | 0x3F;
        case 0xFF12: return m_ch1_vol_env;
        case 0xFF14: return (m_ch1_length_enabled ? 0x40 : 0x00) | 0xBF;
        case 0xFF16: return m_ch2_duty_len | 0x3F;
        case 0xFF17: return m_ch2_vol_env;
        case 0xFF19: return (m_ch2_length_enabled ? 0x40 : 0x00) | 0xBF;
        case 0xFF1A: return m_ch3_enable | 0x7F;
        case 0xFF1C: return m_ch3_volume | 0x9F;
        case 0xFF1E: return (m_ch3_length_enabled ? 0x40 : 0x00) | 0xBF;
        case 0xFF21: return m_ch4_vol_env;
        case 0xFF22: return m_ch4_poly;
        case 0xFF23: return (m_ch4_length_enabled ? 0x40 : 0x00) | 0xBF;
        case 0xFF24: return m_nr50;
        case 0xFF25: return m_nr51;
        case 0xFF26: {
            u8 res = (m_nr52 & 0x80);
            if (m_ch1_enabled) res |= 0x01;
            if (m_ch2_enabled) res |= 0x02;
            if (m_ch3_enabled) res |= 0x04;
            if (m_ch4_enabled) res |= 0x08;
            return res | 0x70;
        }
        default:
            if (address >= 0xFF30 && address <= 0xFF3F) {
                return m_wave_ram[address - 0xFF30];
            }
            return 0xFF;
    }
}

void Apu::write_byte(u16 address, u8 value) noexcept {
    if (!test_bit(m_nr52, 7) && address != 0xFF26) {
        return; // Todos los registros están bloqueados si la APU está apagada
    }

    switch (address) {
        case 0xFF10:
            m_ch1_sweep = value;
            break;
        case 0xFF11:
            m_ch1_duty_len = value;
            m_ch1_length_timer = 64 - (value & 0x3F);
            break;
        case 0xFF12:
            m_ch1_vol_env = value;
            m_ch1_current_vol = (value >> 4) & 0x0F;
            break;
        case 0xFF13:
            m_ch1_freq = (m_ch1_freq & 0x0700) | value;
            break;
        case 0xFF14:
            m_ch1_freq = (m_ch1_freq & 0x00FF) | (static_cast<u16>(value & 0x07) << 8);
            m_ch1_length_enabled = test_bit(value, 6);
            if (test_bit(value, 7)) { // Trigger
                m_ch1_enabled = true;
                if (m_ch1_length_timer == 0) m_ch1_length_timer = 64;
                m_ch1_current_vol = (m_ch1_vol_env >> 4) & 0x0F;
                m_ch1_env_timer = m_ch1_vol_env & 0x07;
                m_ch1_shadow_freq = m_ch1_freq;
                u8 sweep_p = (m_ch1_sweep >> 4) & 0x07;
                u8 sweep_s = m_ch1_sweep & 0x07;
                m_ch1_sweep_timer = (sweep_p == 0 ? 8 : sweep_p);
                m_ch1_sweep_enabled = (sweep_p > 0 || sweep_s > 0);
            }
            break;

        case 0xFF16:
            m_ch2_duty_len = value;
            m_ch2_length_timer = 64 - (value & 0x3F);
            break;
        case 0xFF17:
            m_ch2_vol_env = value;
            m_ch2_current_vol = (value >> 4) & 0x0F;
            break;
        case 0xFF18:
            m_ch2_freq = (m_ch2_freq & 0x0700) | value;
            break;
        case 0xFF19:
            m_ch2_freq = (m_ch2_freq & 0x00FF) | (static_cast<u16>(value & 0x07) << 8);
            m_ch2_length_enabled = test_bit(value, 6);
            if (test_bit(value, 7)) { // Trigger
                m_ch2_enabled = true;
                if (m_ch2_length_timer == 0) m_ch2_length_timer = 64;
                m_ch2_current_vol = (m_ch2_vol_env >> 4) & 0x0F;
                m_ch2_env_timer = m_ch2_vol_env & 0x07;
            }
            break;

        case 0xFF1A:
            m_ch3_enable = value;
            if (!test_bit(value, 7)) m_ch3_enabled = false;
            break;
        case 0xFF1B:
            m_ch3_length = value;
            m_ch3_length_timer = 256 - value;
            break;
        case 0xFF1C:
            m_ch3_volume = value;
            break;
        case 0xFF1D:
            m_ch3_freq = (m_ch3_freq & 0x0700) | value;
            break;
        case 0xFF1E:
            m_ch3_freq = (m_ch3_freq & 0x00FF) | (static_cast<u16>(value & 0x07) << 8);
            m_ch3_length_enabled = test_bit(value, 6);
            if (test_bit(value, 7)) { // Trigger
                m_ch3_enabled = true;
                if (m_ch3_length_timer == 0) m_ch3_length_timer = 256;
                m_ch3_wave_pos = 0;
            }
            break;

        case 0xFF20:
            m_ch4_length = value;
            m_ch4_length_timer = 64 - (value & 0x3F);
            break;
        case 0xFF21:
            m_ch4_vol_env = value;
            m_ch4_current_vol = (value >> 4) & 0x0F;
            break;
        case 0xFF22:
            m_ch4_poly = value;
            break;
        case 0xFF23:
            m_ch4_length_enabled = test_bit(value, 6);
            if (test_bit(value, 7)) { // Trigger
                m_ch4_enabled = true;
                if (m_ch4_length_timer == 0) m_ch4_length_timer = 64;
                m_ch4_lfsr = 0x7FFF;
                m_ch4_current_vol = (m_ch4_vol_env >> 4) & 0x0F;
                m_ch4_env_timer = m_ch4_vol_env & 0x07;
            }
            break;

        case 0xFF24:
            m_nr50 = value;
            break;
        case 0xFF25:
            m_nr51 = value;
            break;
        case 0xFF26:
            if (test_bit(value, 7)) {
                m_nr52 |= 0x80;
            } else {
                // Apagado de la APU: reset de registros
                m_nr52 = 0x00;
                m_ch1_enabled = false;
                m_ch2_enabled = false;
                m_ch3_enabled = false;
                m_ch4_enabled = false;
            }
            break;

        default:
            if (address >= 0xFF30 && address <= 0xFF3F) {
                m_wave_ram[address - 0xFF30] = value;
            }
            break;
    }
}

} // namespace tremu::core
