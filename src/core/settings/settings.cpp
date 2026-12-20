#include "core/settings/settings.hpp"
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <stdexcept>

namespace tremu::settings {

static std::string trim(const std::string& str) {
    size_t first = str.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    size_t last = str.find_last_not_of(" \t\r\n");
    return str.substr(first, (last - first + 1));
}

static bool parse_bool(const std::string& value) {
    if (value == "true" || value == "1") return true;
    if (value == "false" || value == "0") return false;
    throw std::invalid_argument("Invalid boolean setting: " + value);
}

SettingsManager& SettingsManager::instance() {
    static SettingsManager s_instance;
    return s_instance;
}

SettingsManager::SettingsManager() {
    reset_to_defaults();
    load_from_file();
}

void SettingsManager::reset_to_defaults() {
    graphics = GraphicsSettings{};
    emulation = EmulationSettings{};
    audio = AudioSettings{};
    controls = ControlBindings{};
    plugins = PluginSettings{};
    vision_overlays.clear();
}

bool SettingsManager::load_from_file(const std::string& filepath) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        return false;
    }

    std::string line;
    std::string current_section;

    while (std::getline(file, line)) {
        line = trim(line);
        if (line.empty() || line[0] == ';' || line[0] == '#') {
            continue;
        }

        if (line.front() == '[' && line.back() == ']') {
            current_section = line.substr(1, line.length() - 2);
            std::transform(current_section.begin(), current_section.end(), current_section.begin(), ::tolower);
            continue;
        }

        size_t eq_pos = line.find('=');
        if (eq_pos != std::string::npos) {
            std::string key = trim(line.substr(0, eq_pos));
            std::string val = trim(line.substr(eq_pos + 1));
            // Eliminar comentarios en la misma línea si los hay
            size_t comment_pos = val.find(';');
            if (comment_pos != std::string::npos) {
                val = trim(val.substr(0, comment_pos));
            }
            std::transform(key.begin(), key.end(), key.begin(), ::tolower);
            set_value(current_section, key, val);
        }
    }

    return true;
}

bool SettingsManager::save_to_file(const std::string& filepath) const {
    std::ofstream file(filepath);
    if (!file.is_open()) {
        return false;
    }

    file << "; ==========================================\n";
    file << "; VisEmu - Archivo de Configuracion General\n";
    file << "; ==========================================\n\n";

    file << "[graphics]\n";
    file << "scaling_mode = " << static_cast<int>(graphics.scaling_mode) << "\n";
    file << "palette_theme = " << static_cast<int>(graphics.palette_theme) << "\n";
    file << "lcd_ghosting_enabled = " << (graphics.lcd_ghosting_enabled ? 1 : 0) << "\n";
    file << "lcd_ghosting_factor = " << graphics.lcd_ghosting_factor << "\n";
    file << "lcd_grid_enabled = " << (graphics.lcd_grid_enabled ? 1 : 0) << "\n";
    file << "lcd_grid_intensity = " << graphics.lcd_grid_intensity << "\n";
    file << "crt_scanlines = " << (graphics.crt_scanlines ? 1 : 0) << "\n";
    file << "crt_scanlines_intensity = " << graphics.crt_scanlines_intensity << "\n";
    file << "ambient_glow_enabled = " << (graphics.ambient_glow_enabled ? 1 : 0) << "\n";
    file << "color_tint_enabled = " << (graphics.color_tint_enabled ? 1 : 0) << "\n";
    file << "color_tint = " << graphics.color_tint << "\n";
    file << "show_fps = " << (graphics.show_fps ? 1 : 0) << "\n\n";

    file << "[emulation]\n";
    file << "speed_multiplier = " << emulation.speed_multiplier << "\n";
    file << "pause_on_focus_loss = " << (emulation.pause_on_focus_loss ? 1 : 0) << "\n";
    file << "boot_clean_room = " << (emulation.boot_clean_room ? 1 : 0) << "\n\n";

    file << "[audio]\n";
    file << "master_volume = " << audio.master_volume << "\n";
    file << "master_muted = " << (audio.master_muted ? 1 : 0) << "\n";
    file << "ch1_muted = " << (audio.ch1_muted ? 1 : 0) << "\n";
    file << "ch1_volume = " << audio.ch1_volume << "\n";
    file << "ch2_muted = " << (audio.ch2_muted ? 1 : 0) << "\n";
    file << "ch2_volume = " << audio.ch2_volume << "\n";
    file << "ch3_muted = " << (audio.ch3_muted ? 1 : 0) << "\n";
    file << "ch3_volume = " << audio.ch3_volume << "\n";
    file << "ch4_muted = " << (audio.ch4_muted ? 1 : 0) << "\n";
    file << "ch4_volume = " << audio.ch4_volume << "\n";
    file << "ducking_volume = " << audio.ducking_volume << "\n\n";

    file << "[controls]\n";
    file << "key_up = " << controls.key_up << "\n";
    file << "key_down = " << controls.key_down << "\n";
    file << "key_left = " << controls.key_left << "\n";
    file << "key_right = " << controls.key_right << "\n";
    file << "key_a = " << controls.key_a << "\n";
    file << "key_b = " << controls.key_b << "\n";
    file << "key_select = " << controls.key_select << "\n";
    file << "key_start = " << controls.key_start << "\n";
    file << "default_dwell_time = " << controls.default_dwell_time << "\n";
    file << "default_autofire_rate = " << controls.default_autofire_rate << "\n";
    file << "switch_scan_interval = " << controls.switch_scan_interval << "\n";
    file << "orthogonal_dpad_lock = " << (controls.orthogonal_dpad_lock ? 1 : 0) << "\n\n";

    file << "[plugins]\n";
    file << "enable_worker_thread = " << (plugins.enable_worker_thread ? 1 : 0) << "\n";
    file << "worker_target_fps = " << plugins.worker_target_fps << "\n";
    file << "auto_run_on_rom_load = " << (plugins.auto_run_on_rom_load ? 1 : 0) << "\n";
    file << "auto_run_script_path = " << plugins.auto_run_script_path << "\n";
    file << "show_vision_overlay = " << (plugins.show_vision_overlay ? 1 : 0) << "\n";
    file << "tts_speech_rate = " << plugins.tts_speech_rate << "\n";

    return true;
}

std::string SettingsManager::get_value(const std::string& section, const std::string& key) const {
    std::string s = section;
    std::string k = key;
    std::transform(s.begin(), s.end(), s.begin(), ::tolower);
    std::transform(k.begin(), k.end(), k.begin(), ::tolower);

    if (s == "graphics") {
        if (k == "scaling_mode") return std::to_string(static_cast<int>(graphics.scaling_mode));
        if (k == "palette_theme") return std::to_string(graphics.palette_theme);
        if (k == "lcd_ghosting_enabled") return graphics.lcd_ghosting_enabled ? "1" : "0";
        if (k == "lcd_ghosting_factor") return std::to_string(graphics.lcd_ghosting_factor);
        if (k == "lcd_grid_enabled") return graphics.lcd_grid_enabled ? "1" : "0";
        if (k == "lcd_grid_intensity") return std::to_string(graphics.lcd_grid_intensity);
        if (k == "crt_scanlines") return graphics.crt_scanlines ? "1" : "0";
        if (k == "crt_scanlines_intensity") return std::to_string(graphics.crt_scanlines_intensity);
        if (k == "ambient_glow_enabled") return graphics.ambient_glow_enabled ? "1" : "0";
        if (k == "color_tint_enabled") return graphics.color_tint_enabled ? "1" : "0";
        if (k == "color_tint") return std::to_string(graphics.color_tint);
        if (k == "show_fps") return graphics.show_fps ? "1" : "0";
    } else if (s == "emulation") {
        if (k == "speed" || k == "speed_multiplier") return std::to_string(emulation.speed_multiplier);
        if (k == "pause_on_focus_loss") return emulation.pause_on_focus_loss ? "1" : "0";
    } else if (s == "audio") {
        if (k == "master_volume") return std::to_string(audio.master_volume);
        if (k == "master_muted") return audio.master_muted ? "1" : "0";
        if (k == "ch1_muted") return audio.ch1_muted ? "1" : "0";
        if (k == "ch2_muted") return audio.ch2_muted ? "1" : "0";
        if (k == "ch3_muted") return audio.ch3_muted ? "1" : "0";
        if (k == "ch4_muted") return audio.ch4_muted ? "1" : "0";
        if (k == "ducking_active") return audio.ducking_active ? "1" : "0";
    } else if (s == "plugins") {
        if (k == "enable_worker") return plugins.enable_worker_thread ? "1" : "0";
        if (k == "target_fps") return std::to_string(plugins.worker_target_fps);
        if (k == "show_overlay" || k == "show_vision_overlay") return plugins.show_vision_overlay ? "1" : "0";
        if (k == "tts_rate") return std::to_string(plugins.tts_speech_rate);
    }
    return "";
}

void SettingsManager::set_value(const std::string& section, const std::string& key, const std::string& value) {
    std::string s = section;
    std::string k = key;
    std::transform(s.begin(), s.end(), s.begin(), ::tolower);
    std::transform(k.begin(), k.end(), k.begin(), ::tolower);

    try {
        if (s == "graphics") {
            if (k == "scaling_mode") graphics.scaling_mode = static_cast<ScalingMode>(std::stoi(value));
            else if (k == "palette_theme") graphics.palette_theme = static_cast<uint8_t>(std::stoi(value));
            else if (k == "lcd_ghosting_enabled") graphics.lcd_ghosting_enabled = parse_bool(value);
            else if (k == "lcd_ghosting_factor") graphics.lcd_ghosting_factor = std::stof(value);
            else if (k == "lcd_grid_enabled") graphics.lcd_grid_enabled = parse_bool(value);
            else if (k == "lcd_grid_intensity") graphics.lcd_grid_intensity = std::stof(value);
            else if (k == "crt_scanlines") graphics.crt_scanlines = parse_bool(value);
            else if (k == "crt_scanlines_intensity") graphics.crt_scanlines_intensity = std::stof(value);
            else if (k == "ambient_glow_enabled") graphics.ambient_glow_enabled = parse_bool(value);
            else if (k == "color_tint_enabled") graphics.color_tint_enabled = parse_bool(value);
            else if (k == "color_tint") graphics.color_tint = static_cast<uint32_t>(std::stoul(value));
            else if (k == "show_fps") graphics.show_fps = parse_bool(value);
        } else if (s == "emulation") {
            if (k == "speed" || k == "speed_multiplier") emulation.speed_multiplier = std::stof(value);
            else if (k == "pause_on_focus_loss") emulation.pause_on_focus_loss = parse_bool(value);
            else if (k == "boot_clean_room") emulation.boot_clean_room = parse_bool(value);
        } else if (s == "audio") {
            if (k == "master_volume") audio.master_volume = std::stof(value);
            else if (k == "master_muted") audio.master_muted = parse_bool(value);
            else if (k == "ch1_muted") audio.ch1_muted = parse_bool(value);
            else if (k == "ch1_volume") audio.ch1_volume = std::stof(value);
            else if (k == "ch2_muted") audio.ch2_muted = parse_bool(value);
            else if (k == "ch2_volume") audio.ch2_volume = std::stof(value);
            else if (k == "ch3_muted") audio.ch3_muted = parse_bool(value);
            else if (k == "ch3_volume") audio.ch3_volume = std::stof(value);
            else if (k == "ch4_muted") audio.ch4_muted = parse_bool(value);
            else if (k == "ch4_volume") audio.ch4_volume = std::stof(value);
            else if (k == "ducking_volume") audio.ducking_volume = std::stof(value);
            else if (k == "ducking_active") audio.ducking_active = parse_bool(value);
        } else if (s == "controls") {
            if (k == "key_up") controls.key_up = std::stoul(value);
            else if (k == "key_down") controls.key_down = std::stoul(value);
            else if (k == "key_left") controls.key_left = std::stoul(value);
            else if (k == "key_right") controls.key_right = std::stoul(value);
            else if (k == "key_a") controls.key_a = std::stoul(value);
            else if (k == "key_b") controls.key_b = std::stoul(value);
            else if (k == "key_select") controls.key_select = std::stoul(value);
            else if (k == "key_start") controls.key_start = std::stoul(value);
            else if (k == "default_dwell_time") controls.default_dwell_time = std::stof(value);
            else if (k == "default_autofire_rate") controls.default_autofire_rate = std::stof(value);
            else if (k == "switch_scan_interval") controls.switch_scan_interval = std::stof(value);
            else if (k == "orthogonal_dpad_lock") controls.orthogonal_dpad_lock = parse_bool(value);
        } else if (s == "plugins") {
            if (k == "enable_worker" || k == "enable_worker_thread") plugins.enable_worker_thread = parse_bool(value);
            else if (k == "target_fps" || k == "worker_target_fps") plugins.worker_target_fps = std::stoi(value);
            else if (k == "auto_run_on_rom_load") plugins.auto_run_on_rom_load = parse_bool(value);
            else if (k == "auto_run_script_path") plugins.auto_run_script_path = value;
            else if (k == "show_vision_overlay" || k == "show_overlay") plugins.show_vision_overlay = parse_bool(value);
            else if (k == "tts_speech_rate" || k == "tts_rate") plugins.tts_speech_rate = std::stof(value);
        }
    } catch (...) {
        // Ignorar conversiones fallidas
    }
}

} // namespace tremu::settings
