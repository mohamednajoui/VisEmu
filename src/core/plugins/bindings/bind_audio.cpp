#include "bindings_common.hpp"

namespace visemu::plugins {

void bind_audio(nb::module_ m) {
m.def("set_audio_ducking", [](bool active, float ducking_volume) {
        auto& a = tremu::settings::SettingsManager::instance().audio;
        a.ducking_active = active;
        if (ducking_volume >= 0.0f) {
            a.ducking_volume = std::clamp(ducking_volume, 0.0f, 1.0f);
        }
    }, nb::arg("active"), nb::arg("ducking_volume") = -1.0f,
       "Atenua o restaura el volumen de la musica (Audio Ducking) para lectores de pantalla o TTS");

    m.def("set_master_volume", [](float volume) {
        tremu::settings::SettingsManager::instance().audio.master_volume = std::clamp(volume, 0.0f, 1.0f);
    }, nb::arg("volume"), "Ajusta el volumen maestro (0.0 a 1.0)");

    m.def("set_master_mute", [](bool muted) {
        tremu::settings::SettingsManager::instance().audio.master_muted = muted;
    }, nb::arg("muted"), "Silencia o des-silencia el audio general");

    m.def("set_audio_channel", [](int channel, float volume, bool muted) {
        if (channel < 1 || channel > 4) {
            throw std::out_of_range("Canal de audio invalido: " + std::to_string(channel) + " (se esperaba 1..4)");
        }
        auto& audio = tremu::settings::SettingsManager::instance().audio;
        switch (channel) {
            case 1: audio.ch1_volume = std::clamp(volume, 0.0f, 1.0f); audio.ch1_muted = muted; break;
            case 2: audio.ch2_volume = std::clamp(volume, 0.0f, 1.0f); audio.ch2_muted = muted; break;
            case 3: audio.ch3_volume = std::clamp(volume, 0.0f, 1.0f); audio.ch3_muted = muted; break;
            case 4: audio.ch4_volume = std::clamp(volume, 0.0f, 1.0f); audio.ch4_muted = muted; break;
            default: break;
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) core->set_channel_muted(channel, muted);
    }, nb::arg("channel"), nb::arg("volume") = 1.0f, nb::arg("muted") = false,
       "Controla individualmente el volumen y mute de los canales de sonido DMG (1-4)");

    m.def("get_audio_samples", []() -> nb::list {
        nb::list samples_list;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return samples_list;
        auto samples = core->get_recent_audio_samples();
        for (float s : samples) {
            samples_list.append(s);
        }
        return samples_list;
    }, "Devuelve las muestras de audio recientes como una lista de floats (-1.0 a 1.0)");

    m.def("get_apu_state", []() -> nb::dict {
        nb::dict d;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return d;
        uint8_t nr50 = core->read_byte(0xFF24);
        uint8_t nr51 = core->read_byte(0xFF25);
        uint8_t nr52 = core->read_byte(0xFF26);
        d["NR50_master_vol"] = nr50;
        d["NR51_panning"] = nr51;
        d["NR52_sound_on"] = nr52;
        d["sound_enabled"] = (nr52 & 0x80) != 0;
        d["ch1_active"] = (nr52 & 0x01) != 0;
        d["ch2_active"] = (nr52 & 0x02) != 0;
        d["ch3_active"] = (nr52 & 0x04) != 0;
        d["ch4_active"] = (nr52 & 0x08) != 0;
        return d;
    }, "Devuelve el estado de los registros maestros del APU de audio ($FF24-$FF26)");

    m.def("get_master_volume", []() -> float {
        return tremu::settings::SettingsManager::instance().audio.master_volume;
    }, "Devuelve el volumen maestro actual");

    m.def("play_beep", [](float frequency, float duration, float volume, const std::string& waveform) {
        visemu::plugins::PluginManager::instance().enqueue_beep(frequency, duration, volume, waveform);
    }, nb::arg("frequency") = 440.0f, nb::arg("duration") = 0.2f, nb::arg("volume") = 0.5f, nb::arg("waveform") = "square",
       "Sintetiza y reproduce un tono de audio ('square', 'sine', 'triangle', 'sawtooth', 'noise')");

    m.def("play_note", [](int channel, float frequency, float duration) {
        const char* wave = "square";
        if (channel == 3) wave = "triangle";
        else if (channel == 4) wave = "noise";
        visemu::plugins::PluginManager::instance().enqueue_beep(frequency, duration, 0.7f, wave);
    }, nb::arg("channel") = 1, nb::arg("frequency") = 440.0f, nb::arg("duration") = 0.2f,
       "Reproduce una nota musical sintetizada");

    m.def("play_sound", [](const std::vector<float>& samples) {
        visemu::plugins::PluginManager::instance().enqueue_audio_samples(samples);
    }, nb::arg("samples"), "Inyecta un buffer de muestras de audio PCM estereo directo a la salida de sonido");

    m.def("get_audio_levels", []() -> nb::dict {
        nb::dict d;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) {
            auto lvl = core->get_apu_levels();
            d["ch1"] = lvl.ch1;
            d["ch2"] = lvl.ch2;
            d["ch3"] = lvl.ch3;
            d["ch4"] = lvl.ch4;
        } else {
            d["ch1"] = 0.0f;
            d["ch2"] = 0.0f;
            d["ch3"] = 0.0f;
            d["ch4"] = 0.0f;
        }
        return d;
    }, "Obtiene los niveles de volumen en tiempo real (0.0 a 1.0) de los 4 canales de la APU");

    m.def("set_channel_volume", [](int channel, float volume) {
        if (channel < 1 || channel > 4) {
            throw std::out_of_range("Canal de audio invalido: " + std::to_string(channel) + " (se esperaba 1..4)");
        }
        auto& audio = tremu::settings::SettingsManager::instance().audio;
        volume = std::clamp(volume, 0.0f, 1.0f);
        if (channel == 1) audio.ch1_volume = volume;
        else if (channel == 2) audio.ch2_volume = volume;
        else if (channel == 3) audio.ch3_volume = volume;
        else if (channel == 4) audio.ch4_volume = volume;
    }, nb::arg("channel"), nb::arg("volume"), "Ajusta el volumen individual de un canal de audio (1..4)");

    m.def("get_apu_registers", []() -> nb::dict {
        nb::dict d;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return d;
        static const struct RegEntry { const char* name; uint16_t addr; } s_apu_regs[] = {
            { "NR10", 0xFF10 }, { "NR11", 0xFF11 }, { "NR12", 0xFF12 }, { "NR13", 0xFF13 }, { "NR14", 0xFF14 },
            { "NR21", 0xFF16 }, { "NR22", 0xFF17 }, { "NR23", 0xFF18 }, { "NR24", 0xFF19 },
            { "NR30", 0xFF1A }, { "NR31", 0xFF1B }, { "NR32", 0xFF1C }, { "NR33", 0xFF1D }, { "NR34", 0xFF1E },
            { "NR41", 0xFF20 }, { "NR42", 0xFF21 }, { "NR43", 0xFF22 }, { "NR44", 0xFF23 },
            { "NR50", 0xFF24 }, { "NR51", 0xFF25 }, { "NR52", 0xFF26 }
        };
        for (const auto& reg : s_apu_regs) {
            d[reg.name] = core->read_byte(reg.addr);
        }
        return d;
    }, "Devuelve un diccionario con los 21 registros de sonido de hardware APU ($FF10-$FF26)");

    m.def("set_apu_register", [](const std::string& reg_name, uint8_t value) -> bool {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return false;
        std::string s = reg_name;
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(::toupper(c)); });
        uint16_t addr = 0;
        if (s == "NR10" || s == "0xFF10") addr = 0xFF10;
        else if (s == "NR11" || s == "0xFF11") addr = 0xFF11;
        else if (s == "NR12" || s == "0xFF12") addr = 0xFF12;
        else if (s == "NR13" || s == "0xFF13") addr = 0xFF13;
        else if (s == "NR14" || s == "0xFF14") addr = 0xFF14;
        else if (s == "NR21" || s == "0xFF16") addr = 0xFF16;
        else if (s == "NR22" || s == "0xFF17") addr = 0xFF17;
        else if (s == "NR23" || s == "0xFF18") addr = 0xFF18;
        else if (s == "NR24" || s == "0xFF19") addr = 0xFF19;
        else if (s == "NR30" || s == "0xFF1A") addr = 0xFF1A;
        else if (s == "NR31" || s == "0xFF1B") addr = 0xFF1B;
        else if (s == "NR32" || s == "0xFF1C") addr = 0xFF1C;
        else if (s == "NR33" || s == "0xFF1D") addr = 0xFF1D;
        else if (s == "NR34" || s == "0xFF1E") addr = 0xFF1E;
        else if (s == "NR41" || s == "0xFF20") addr = 0xFF20;
        else if (s == "NR42" || s == "0xFF21") addr = 0xFF21;
        else if (s == "NR43" || s == "0xFF22") addr = 0xFF22;
        else if (s == "NR44" || s == "0xFF23") addr = 0xFF23;
        else if (s == "NR50" || s == "0xFF24") addr = 0xFF24;
        else if (s == "NR51" || s == "0xFF25") addr = 0xFF25;
        else if (s == "NR52" || s == "0xFF26") addr = 0xFF26;
        if (addr != 0) {
            core->write_byte(addr, value);
            return true;
        }
        throw std::invalid_argument("Registro APU desconocido: '" + reg_name + "'");
    }, nb::arg("reg_name"), nb::arg("value"), "Escribe en un registro APU por nombre ('NR10'..'NR52')");

    m.def("get_wave_ram", []() -> nb::bytes {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return nb::bytes("", 0);
        uint8_t wram[16];
        for (uint16_t i = 0; i < 16; ++i) {
            wram[i] = core->read_byte(0xFF30 + i);
        }
        return nb::bytes(reinterpret_cast<const char*>(wram), 16);
    }, "Devuelve los 16 bytes de la tabla Wave RAM del Canal 3 ($FF30-$FF3F)");

    m.def("set_wave_ram", [](nb::bytes data) -> bool {
        if (data.size() != 16) {
            throw std::invalid_argument("Wave RAM requiere exactamente 16 bytes (recibidos " + std::to_string(data.size()) + ")");
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return false;
        const uint8_t* ptr = reinterpret_cast<const uint8_t*>(data.c_str());
        for (uint16_t i = 0; i < 16; ++i) {
            core->write_byte(0xFF30 + i, ptr[i]);
        }
        return true;
    }, nb::arg("data"), "Sobrescribe los 16 bytes de Wave RAM del Canal 3 ($FF30-$FF3F)");

    m.def("synthesize_tone", [](float freq, float duration, float volume, const std::string& wave_type, float attack, float decay) {
        int sample_rate = 48000;
        int total_samples = static_cast<int>(duration * sample_rate);
        if (total_samples <= 0) return;
        std::vector<float> buffer(total_samples * 2);
        int attack_samples = static_cast<int>(attack * sample_rate);
        int decay_samples = static_cast<int>(decay * sample_rate);

        float phase = 0.0f;
        float phase_step = freq / sample_rate;

        for (int i = 0; i < total_samples; ++i) {
            float env = 1.0f;
            if (i < attack_samples && attack_samples > 0) {
                env = static_cast<float>(i) / attack_samples;
            } else if (i > total_samples - decay_samples && decay_samples > 0) {
                env = static_cast<float>(total_samples - i) / decay_samples;
            }

            float sample = 0.0f;
            if (wave_type == "sine") {
                sample = std::sin(phase * 6.2831853f);
            } else if (wave_type == "triangle") {
                sample = 2.0f * std::abs(2.0f * (phase - std::floor(phase + 0.5f))) - 1.0f;
            } else if (wave_type == "sawtooth") {
                sample = 2.0f * (phase - std::floor(phase)) - 1.0f;
            } else if (wave_type == "noise") {
                sample = ((rand() % 1000) / 500.0f - 1.0f);
            } else {
                sample = (phase - std::floor(phase) < 0.5f) ? 1.0f : -1.0f;
            }

            sample *= volume * env;
            buffer[i * 2 + 0] = sample;
            buffer[i * 2 + 1] = sample;

            phase += phase_step;
            if (phase >= 1.0f) phase -= 1.0f;
        }
        visemu::plugins::PluginManager::instance().enqueue_audio_samples(buffer);
    }, nb::arg("frequency") = 440.0f, nb::arg("duration") = 0.25f, nb::arg("volume") = 0.5f,
       nb::arg("wave_type") = "square", nb::arg("attack") = 0.02f, nb::arg("decay") = 0.05f,
       "Sintetiza un tono musical con envolvente ADSR ('square', 'sine', 'triangle', 'sawtooth', 'noise')");

    m.def("set_channel_mute", [](int channel, bool muted) {
        if (channel < 1 || channel > 4) {
            throw std::out_of_range("Canal de audio invalido: " + std::to_string(channel) + " (se esperaba 1..4)");
        }
        auto& audio = tremu::settings::SettingsManager::instance().audio;
        switch (channel) {
            case 1: audio.ch1_muted = muted; break;
            case 2: audio.ch2_muted = muted; break;
            case 3: audio.ch3_muted = muted; break;
            case 4: audio.ch4_muted = muted; break;
            default: break;
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (core) core->set_channel_muted(channel, muted);
    }, nb::arg("channel"), nb::arg("muted"), "Silencia o reactiva un canal especifico de la APU (1 a 4)");

    m.def("play_sound_effect", [](const std::string& fx_name) {
        std::string s = fx_name;
        std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });
        
        if (s == "coin") {
            visemu::plugins::PluginManager::instance().enqueue_beep(987.77f, 0.08f, 0.45f, "square");
            std::this_thread::sleep_for(std::chrono::milliseconds(70));
            visemu::plugins::PluginManager::instance().enqueue_beep(1318.51f, 0.28f, 0.45f, "square");
        } else if (s == "jump") {
            size_t n = static_cast<size_t>(48000 * 0.18f);
            std::vector<float> samples(n * 2);
            float f_start = 180.0f, f_end = 650.0f;
            float phase = 0.0f;
            for (size_t i = 0; i < n; ++i) {
                float t = static_cast<float>(i) / n;
                float cur_f = f_start + (f_end - f_start) * t;
                phase += cur_f / 48000.0f;
                float s_val = ((phase - std::floor(phase)) < 0.5f ? 1.0f : -1.0f) * 0.4f * (1.0f - t * 0.5f);
                samples[i * 2] = s_val;
                samples[i * 2 + 1] = s_val;
            }
            visemu::plugins::PluginManager::instance().enqueue_audio_samples(samples);
        } else if (s == "laser") {
            size_t n = static_cast<size_t>(48000 * 0.15f);
            std::vector<float> samples(n * 2);
            float f_start = 1200.0f, f_end = 150.0f;
            float phase = 0.0f;
            for (size_t i = 0; i < n; ++i) {
                float t = static_cast<float>(i) / n;
                float cur_f = f_start + (f_end - f_start) * (t * t);
                phase += cur_f / 48000.0f;
                float s_val = ((phase - std::floor(phase)) < 0.5f ? 1.0f : -1.0f) * 0.4f * (1.0f - t);
                samples[i * 2] = s_val;
                samples[i * 2 + 1] = s_val;
            }
            visemu::plugins::PluginManager::instance().enqueue_audio_samples(samples);
        } else if (s == "explosion") {
            size_t n = static_cast<size_t>(48000 * 0.35f);
            std::vector<float> samples(n * 2);
            for (size_t i = 0; i < n; ++i) {
                float t = static_cast<float>(i) / n;
                float noise = ((static_cast<float>(rand()) / static_cast<float>(RAND_MAX)) * 2.0f - 1.0f);
                float s_val = noise * 0.5f * (1.0f - t);
                samples[i * 2] = s_val;
                samples[i * 2 + 1] = s_val;
            }
            visemu::plugins::PluginManager::instance().enqueue_audio_samples(samples);
        } else if (s == "powerup") {
            visemu::plugins::PluginManager::instance().enqueue_beep(330.0f, 0.08f, 0.4f, "square");
            visemu::plugins::PluginManager::instance().enqueue_beep(392.0f, 0.08f, 0.4f, "square");
            visemu::plugins::PluginManager::instance().enqueue_beep(659.0f, 0.08f, 0.4f, "square");
            visemu::plugins::PluginManager::instance().enqueue_beep(784.0f, 0.20f, 0.4f, "square");
        } else if (s == "alert") {
            visemu::plugins::PluginManager::instance().enqueue_beep(880.0f, 0.1f, 0.5f, "square");
            visemu::plugins::PluginManager::instance().enqueue_beep(440.0f, 0.15f, 0.5f, "square");
        } else {
            throw std::invalid_argument("Efecto de sonido retro desconocido: '" + fx_name + "' (se esperaba 'coin', 'jump', 'laser', 'explosion', 'powerup' o 'alert')");
        }
    }, nb::arg("preset_name"), "Reproduce un efecto de sonido retro sintetizado ('coin', 'jump', 'laser', 'explosion', 'powerup', 'alert')");

    m.def("set_channel_panning", [](int channel, bool left, bool right) {
        if (channel < 1 || channel > 4) {
            throw std::out_of_range("Canal de audio invalido: " + std::to_string(channel) + " (se esperaba 1..4)");
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return;
        uint8_t nr51 = core->read_byte(0xFF25);
        int r_bit = channel - 1;
        int l_bit = channel + 3;
        if (right) nr51 |= (1 << r_bit); else nr51 &= ~(1 << r_bit);
        if (left)  nr51 |= (1 << l_bit); else nr51 &= ~(1 << l_bit);
        core->write_byte(0xFF25, nr51);
    }, nb::arg("channel"), nb::arg("left"), nb::arg("right"), "Controla el paneo estereo L/R individual para un canal de audio (1..4)");

    m.def("set_stereo_volume", [](int left_volume, int right_volume) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return;
        uint8_t l = static_cast<uint8_t>(std::clamp(left_volume, 0, 7));
        uint8_t r = static_cast<uint8_t>(std::clamp(right_volume, 0, 7));
        uint8_t nr50 = (l << 4) | r;
        core->write_byte(0xFF24, nr50);
    }, nb::arg("left_volume"), nb::arg("right_volume"), "Ajusta el volumen maestro analogico estereo (0 a 7 por oido) mediante NR50");

    m.def("get_audio_waveform", [](size_t num_samples) {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        const auto samples = core ? core->get_recent_audio_samples() : std::span<const float>{};
        size_t n = std::min(num_samples, samples.size());
        auto buffer = std::make_unique_for_overwrite<float[]>(n);
        if (n) std::copy_n(samples.end() - n, n, buffer.get());

        size_t shape[1] = { n };
        int64_t strides[1] = { 1 };
        nb::capsule owner(buffer.get(), [](void* p) noexcept {
            delete[] static_cast<float*>(p);
        });

        return nb::ndarray<nb::numpy, float>(
            buffer.release(),
            1,
            shape,
            owner,
            strides
        );
    }, nb::arg("num_samples") = 256, "Devuelve las ultimas N muestras de audio crudo como array NumPy 1D");

    m.def("set_channel_frequency", [](int channel, float freq_hz) -> bool {
        if (channel < 1 || channel > 3) {
            throw std::out_of_range("Canal de audio para frecuencia invalido: " + std::to_string(channel) + " (se esperaba 1..3)");
        }
        if (freq_hz < 64.0f || freq_hz > 131072.0f || std::isnan(freq_hz)) {
            throw std::invalid_argument("Frecuencia fuera del rango operativo de la consola portátil (64 Hz - 131072 Hz)");
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return false;
        int raw = static_cast<int>(2048.0f - (131072.0f / freq_hz));
        raw = std::clamp(raw, 0, 2047);
        uint8_t low = static_cast<uint8_t>(raw & 0xFF);
        uint8_t high = static_cast<uint8_t>((raw >> 8) & 0x07);
        if (channel == 1) {
            core->write_byte(0xFF13, low);
            uint8_t cur = core->read_byte(0xFF14) & 0xF8;
            core->write_byte(0xFF14, cur | high | 0x80);
            return true;
        } else if (channel == 2) {
            core->write_byte(0xFF18, low);
            uint8_t cur = core->read_byte(0xFF19) & 0xF8;
            core->write_byte(0xFF19, cur | high | 0x80);
            return true;
        } else if (channel == 3) {
            core->write_byte(0xFF1D, low);
            uint8_t cur = core->read_byte(0xFF1E) & 0xF8;
            core->write_byte(0xFF1E, cur | high | 0x80);
            return true;
        }
        return false;
    }, nb::arg("channel"), nb::arg("frequency_hz"), "Modifica la frecuencia de tono en Hz de los canales 1, 2 o 3");

    m.def("set_channel_duty", [](int channel, int duty_mode) -> bool {
        if (channel != 1 && channel != 2) {
            throw std::out_of_range("Solo los canales 1 y 2 soportan duty cycle");
        }
        if (duty_mode < 0 || duty_mode > 3) {
            throw std::invalid_argument("duty_mode debe estar en el rango 0..3 (0: 12.5%, 1: 25%, 2: 50%, 3: 75%)");
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return false;
        uint8_t duty_bits = static_cast<uint8_t>(duty_mode << 6);
        if (channel == 1) {
            uint8_t cur = core->read_byte(0xFF11) & 0x3F;
            core->write_byte(0xFF11, cur | duty_bits);
            return true;
        } else if (channel == 2) {
            uint8_t cur = core->read_byte(0xFF16) & 0x3F;
            core->write_byte(0xFF16, cur | duty_bits);
            return true;
        }
        return false;
    }, nb::arg("channel"), nb::arg("duty_mode"), "Modifica el ciclo de trabajo de ondas cuadradas (0: 12.5%, 1: 25%, 2: 50%, 3: 75%)");

    m.def("set_channel_envelope", [](int channel, uint8_t volume, bool increase, uint8_t sweep_step) -> bool {
        if (channel != 1 && channel != 2 && channel != 4) {
            throw std::out_of_range("Solo los canales 1, 2 y 4 soportan envolvente analogica");
        }
        if (volume > 15) {
            throw std::invalid_argument("El volumen inicial de envolvente debe ser 0..15");
        }
        if (sweep_step > 7) {
            throw std::invalid_argument("El paso de barrido de envolvente (sweep_step) debe ser 0..7");
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return false;
        uint8_t val = ((volume & 0x0F) << 4) | (increase ? 0x08 : 0x00) | (sweep_step & 0x07);
        if (channel == 1) { core->write_byte(0xFF12, val); return true; }
        else if (channel == 2) { core->write_byte(0xFF17, val); return true; }
        else if (channel == 4) { core->write_byte(0xFF21, val); return true; }
        return false;
    }, nb::arg("channel"), nb::arg("volume"), nb::arg("increase") = false, nb::arg("sweep_step") = 3, "Modifica la envolvente de volumen analógica por hardware");

    m.def("export_audio_wav", [](const std::string& filepath) -> bool {
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return false;
        auto samples = core->get_recent_audio_samples();
        if (samples.empty()) return false;
        std::ofstream wav(filepath, std::ios::binary);
        if (!wav.is_open()) return false;

        uint32_t num_samples = static_cast<uint32_t>(samples.size());
        uint32_t sample_rate = 48000;
        uint16_t num_channels = 2, bits_per_sample = 16, format = 1;
        uint32_t byte_rate = sample_rate * num_channels * (bits_per_sample / 8);
        uint16_t block_align = num_channels * (bits_per_sample / 8);
        uint32_t data_size = num_samples * (bits_per_sample / 8);
        uint32_t chunk_size = 36 + data_size, sub1 = 16;

        wav.write("RIFF", 4);
        wav.write(reinterpret_cast<const char*>(&chunk_size), 4);
        wav.write("WAVEfmt ", 8);
        wav.write(reinterpret_cast<const char*>(&sub1), 4);
        wav.write(reinterpret_cast<const char*>(&format), 2);
        wav.write(reinterpret_cast<const char*>(&num_channels), 2);
        wav.write(reinterpret_cast<const char*>(&sample_rate), 4);
        wav.write(reinterpret_cast<const char*>(&byte_rate), 4);
        wav.write(reinterpret_cast<const char*>(&block_align), 2);
        wav.write(reinterpret_cast<const char*>(&bits_per_sample), 2);
        wav.write("data", 4);
        wav.write(reinterpret_cast<const char*>(&data_size), 4);

        for (float s : samples) {
            int16_t val = static_cast<int16_t>(std::clamp(s, -1.0f, 1.0f) * 32767.0f);
            wav.write(reinterpret_cast<const char*>(&val), 2);
        }
        return true;
    }, nb::arg("filepath") = "audio_dump.wav", "Exporta las muestras de audio recientes a un archivo WAV PCM estereo");

    m.def("start_audio_recording", [](const std::string& filepath) -> bool {
        return visemu::plugins::PluginManager::instance().start_audio_recording(filepath);
    }, nb::arg("filepath") = "visemu_recording.wav",
       "Inicia la grabacion continua de audio del juego a un archivo WAV PCM estereo");

    m.def("stop_audio_recording", []() -> bool {
        return visemu::plugins::PluginManager::instance().stop_audio_recording();
    }, "Detiene la grabacion continua de audio y guarda el archivo WAV en disco");

    m.def("is_recording_audio", []() -> bool {
        return visemu::plugins::PluginManager::instance().is_recording_audio();
    }, "Indica si actualmente se esta grabando audio continuo a disco");

    m.def("is_channel_muted", [](int channel) -> bool {
        if (channel < 1 || channel > 4) {
            throw std::out_of_range("Canal de audio invalido: " + std::to_string(channel) + " (se esperaba 1..4)");
        }
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        if (!core) return false;
        return core->is_channel_muted(channel);
    }, nb::arg("channel"), "Comprueba si un canal de audio APU esta silenciado");
}

} // namespace visemu::plugins
