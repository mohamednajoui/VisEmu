#include "bindings_common.hpp"

namespace visemu::plugins {

void bind_settings(nb::module_ m) {
    m.def("get_setting", [](const std::string& section, const std::string& key) -> std::string {
        return tremu::settings::SettingsManager::instance().get_value(section, key);
    }, nb::arg("section"), nb::arg("key"), "Obtiene un valor de configuracion por seccion y clave");

    m.def("set_setting", [](const std::string& section, const std::string& key, const std::string& value) {
        tremu::settings::SettingsManager::instance().set_value(section, key, value);
    }, nb::arg("section"), nb::arg("key"), nb::arg("value"), "Establece un valor de configuracion");

    m.def("save_settings", [](const std::string& filepath) -> bool {
        return tremu::settings::SettingsManager::instance().save_to_file(filepath);
    }, nb::arg("filepath") = "visemu_settings.ini", "Guarda la configuracion en el archivo INI en disco");

    m.def("load_settings", [](const std::string& filepath) -> bool {
        return tremu::settings::SettingsManager::instance().load_from_file(filepath);
    }, nb::arg("filepath") = "visemu_settings.ini", "Carga la configuracion desde un archivo INI en disco");

    m.def("reset_settings", []() {
        tremu::settings::SettingsManager::instance().reset_to_defaults();
    }, "Restablece todos los ajustes a los valores de fabrica");

    m.def("get_all_settings", []() -> nb::dict {
        auto& sm = tremu::settings::SettingsManager::instance();
        nb::dict root;

        nb::dict gfx;
        gfx["scaling_mode"] = static_cast<int>(sm.graphics.scaling_mode);
        gfx["palette_theme"] = sm.graphics.palette_theme;
        gfx["lcd_ghosting_enabled"] = sm.graphics.lcd_ghosting_enabled;
        gfx["lcd_ghosting_factor"] = sm.graphics.lcd_ghosting_factor;
        gfx["lcd_grid_enabled"] = sm.graphics.lcd_grid_enabled;
        gfx["lcd_grid_intensity"] = sm.graphics.lcd_grid_intensity;
        gfx["show_fps"] = sm.graphics.show_fps;
        gfx["crt_scanlines"] = sm.graphics.crt_scanlines;
        gfx["crt_scanlines_intensity"] = sm.graphics.crt_scanlines_intensity;
        gfx["camera_zoom"] = sm.graphics.camera_zoom;
        gfx["ambient_glow_enabled"] = sm.graphics.ambient_glow_enabled;
        root["graphics"] = gfx;

        nb::dict emu;
        emu["speed_multiplier"] = sm.emulation.speed_multiplier;
        emu["pause_on_focus_loss"] = sm.emulation.pause_on_focus_loss;
        emu["boot_clean_room"] = sm.emulation.boot_clean_room;
        root["emulation"] = emu;

        nb::dict aud;
        aud["master_volume"] = sm.audio.master_volume;
        aud["master_muted"] = sm.audio.master_muted;
        aud["ch1_muted"] = sm.audio.ch1_muted;
        aud["ch2_muted"] = sm.audio.ch2_muted;
        aud["ch3_muted"] = sm.audio.ch3_muted;
        aud["ch4_muted"] = sm.audio.ch4_muted;
        aud["ducking_volume"] = sm.audio.ducking_volume;
        aud["ducking_active"] = sm.audio.ducking_active;
        root["audio"] = aud;

        nb::dict ctrl;
        ctrl["default_dwell_time"] = sm.controls.default_dwell_time;
        ctrl["default_autofire_rate"] = sm.controls.default_autofire_rate;
        ctrl["switch_scan_interval"] = sm.controls.switch_scan_interval;
        ctrl["orthogonal_dpad_lock"] = sm.controls.orthogonal_dpad_lock;
        root["controls"] = ctrl;

        nb::dict plg;
        plg["enable_worker_thread"] = sm.plugins.enable_worker_thread;
        plg["worker_target_fps"] = sm.plugins.worker_target_fps;
        plg["auto_run_on_rom_load"] = sm.plugins.auto_run_on_rom_load;
        plg["auto_run_script_path"] = sm.plugins.auto_run_script_path;
        plg["show_vision_overlay"] = sm.plugins.show_vision_overlay;
        plg["tts_speech_rate"] = sm.plugins.tts_speech_rate;
        root["plugins"] = plg;

        return root;
    }, "Devuelve un diccionario estructurado con todas las secciones de configuracion activas");

    m.def("get_plugin_settings", []() -> nb::dict {
        auto& p = tremu::settings::SettingsManager::instance().plugins;
        nb::dict d;
        d["enable_worker_thread"] = p.enable_worker_thread;
        d["worker_target_fps"] = p.worker_target_fps;
        d["auto_run_on_rom_load"] = p.auto_run_on_rom_load;
        d["auto_run_script_path"] = p.auto_run_script_path;
        d["show_vision_overlay"] = p.show_vision_overlay;
        d["tts_speech_rate"] = p.tts_speech_rate;
        return d;
    }, "Obtiene la configuracion especifica del subsistema de plugins y accesibilidad");

    m.def("set_plugin_settings", [](std::optional<int> worker_target_fps,
                                    std::optional<bool> show_vision_overlay,
                                    std::optional<float> tts_speech_rate,
                                    std::optional<bool> auto_run_on_rom_load) {
        auto& p = tremu::settings::SettingsManager::instance().plugins;
        if (worker_target_fps.has_value()) {
            if (worker_target_fps.value() <= 0 || worker_target_fps.value() > 240) {
                throw std::invalid_argument("worker_target_fps debe estar en el rango [1, 240]");
            }
            p.worker_target_fps = worker_target_fps.value();
        }
        if (show_vision_overlay.has_value()) {
            p.show_vision_overlay = show_vision_overlay.value();
        }
        if (tts_speech_rate.has_value()) {
            if (tts_speech_rate.value() <= 0.0f || std::isnan(tts_speech_rate.value())) {
                throw std::invalid_argument("tts_speech_rate debe ser mayor a 0");
            }
            p.tts_speech_rate = std::clamp(tts_speech_rate.value(), 0.25f, 4.0f);
        }
        if (auto_run_on_rom_load.has_value()) {
            p.auto_run_on_rom_load = auto_run_on_rom_load.value();
        }
    }, nb::arg("worker_target_fps") = nb::none(),
       nb::arg("show_vision_overlay") = nb::none(),
       nb::arg("tts_speech_rate") = nb::none(),
       nb::arg("auto_run_on_rom_load") = nb::none(),
       "Actualiza selectivamente los ajustes del subsistema de plugins");

    m.def("get_graphics_settings", []() -> nb::dict {
        auto& g = tremu::settings::SettingsManager::instance().graphics;
        nb::dict d;
        d["scaling_mode"] = static_cast<int>(g.scaling_mode);
        d["palette_theme"] = g.palette_theme;
        d["lcd_ghosting_enabled"] = g.lcd_ghosting_enabled;
        d["lcd_ghosting_factor"] = g.lcd_ghosting_factor;
        d["lcd_grid_enabled"] = g.lcd_grid_enabled;
        d["lcd_grid_intensity"] = g.lcd_grid_intensity;
        d["show_fps"] = g.show_fps;
        d["crt_scanlines"] = g.crt_scanlines;
        d["crt_scanlines_intensity"] = g.crt_scanlines_intensity;
        d["camera_zoom"] = g.camera_zoom;
        d["ambient_glow_enabled"] = g.ambient_glow_enabled;
        return d;
    }, "Obtiene el diccionario de ajustes graficos y de post-procesado LCD");

    m.def("set_graphics_settings", [](std::optional<int> scaling_mode,
                                      std::optional<int> palette_theme,
                                      std::optional<bool> lcd_ghosting_enabled,
                                      std::optional<float> lcd_ghosting_factor,
                                      std::optional<bool> lcd_grid_enabled,
                                      std::optional<float> lcd_grid_intensity,
                                      std::optional<bool> show_fps,
                                      std::optional<bool> crt_scanlines,
                                      std::optional<float> crt_scanlines_intensity,
                                      std::optional<bool> ambient_glow_enabled) {
        auto& g = tremu::settings::SettingsManager::instance().graphics;
        if (scaling_mode.has_value()) {
            if (scaling_mode.value() < 0 || scaling_mode.value() > 5) {
                throw std::invalid_argument("scaling_mode debe estar en el rango [0, 5]");
            }
            g.scaling_mode = static_cast<tremu::settings::ScalingMode>(scaling_mode.value());
        }
        if (palette_theme.has_value()) {
            if (palette_theme.value() < 0 || palette_theme.value() > 3) {
                throw std::invalid_argument("palette_theme debe estar en el rango [0, 3]");
            }
            g.palette_theme = static_cast<uint8_t>(palette_theme.value());
        }
        if (lcd_ghosting_enabled.has_value()) g.lcd_ghosting_enabled = lcd_ghosting_enabled.value();
        if (lcd_ghosting_factor.has_value()) {
            if (std::isnan(lcd_ghosting_factor.value()) || lcd_ghosting_factor.value() < 0.0f || lcd_ghosting_factor.value() > 0.8f) {
                throw std::invalid_argument("lcd_ghosting_factor debe estar en el rango [0.0, 0.8]");
            }
            g.lcd_ghosting_factor = lcd_ghosting_factor.value();
        }
        if (lcd_grid_enabled.has_value()) g.lcd_grid_enabled = lcd_grid_enabled.value();
        if (lcd_grid_intensity.has_value()) {
            if (std::isnan(lcd_grid_intensity.value()) || lcd_grid_intensity.value() < 0.0f || lcd_grid_intensity.value() > 0.5f) {
                throw std::invalid_argument("lcd_grid_intensity debe estar en el rango [0.0, 0.5]");
            }
            g.lcd_grid_intensity = lcd_grid_intensity.value();
        }
        if (show_fps.has_value()) g.show_fps = show_fps.value();
        if (crt_scanlines.has_value()) g.crt_scanlines = crt_scanlines.value();
        if (crt_scanlines_intensity.has_value()) {
            if (std::isnan(crt_scanlines_intensity.value()) || crt_scanlines_intensity.value() < 0.0f || crt_scanlines_intensity.value() > 1.0f) {
                throw std::invalid_argument("crt_scanlines_intensity debe estar en el rango [0.0, 1.0]");
            }
            g.crt_scanlines_intensity = crt_scanlines_intensity.value();
        }
        if (ambient_glow_enabled.has_value()) g.ambient_glow_enabled = ambient_glow_enabled.value();
    }, nb::arg("scaling_mode") = nb::none(),
       nb::arg("palette_theme") = nb::none(),
       nb::arg("lcd_ghosting_enabled") = nb::none(),
       nb::arg("lcd_ghosting_factor") = nb::none(),
       nb::arg("lcd_grid_enabled") = nb::none(),
       nb::arg("lcd_grid_intensity") = nb::none(),
       nb::arg("show_fps") = nb::none(),
       nb::arg("crt_scanlines") = nb::none(),
       nb::arg("crt_scanlines_intensity") = nb::none(),
       nb::arg("ambient_glow_enabled") = nb::none(),
       "Actualiza selectivamente los ajustes graficos y de post-procesado LCD");

    m.def("get_audio_settings", []() -> nb::dict {
        auto& a = tremu::settings::SettingsManager::instance().audio;
        nb::dict d;
        d["master_volume"] = a.master_volume;
        d["master_muted"] = a.master_muted;
        d["ch1_muted"] = a.ch1_muted;
        d["ch1_volume"] = a.ch1_volume;
        d["ch2_muted"] = a.ch2_muted;
        d["ch2_volume"] = a.ch2_volume;
        d["ch3_muted"] = a.ch3_muted;
        d["ch3_volume"] = a.ch3_volume;
        d["ch4_muted"] = a.ch4_muted;
        d["ch4_volume"] = a.ch4_volume;
        d["ducking_volume"] = a.ducking_volume;
        d["ducking_active"] = a.ducking_active;
        return d;
    }, "Obtiene el diccionario de ajustes del mezclador de audio y atenuacion asistiva");

    m.def("set_audio_settings", [](std::optional<float> master_volume,
                                   std::optional<bool> master_muted,
                                   std::optional<float> ducking_volume,
                                   std::optional<bool> ducking_active) {
        auto& a = tremu::settings::SettingsManager::instance().audio;
        if (master_volume.has_value()) {
            if (std::isnan(master_volume.value()) || master_volume.value() < 0.0f || master_volume.value() > 1.0f) {
                throw std::invalid_argument("master_volume debe estar en el rango [0.0, 1.0]");
            }
            a.master_volume = master_volume.value();
        }
        if (master_muted.has_value()) a.master_muted = master_muted.value();
        if (ducking_volume.has_value()) {
            if (std::isnan(ducking_volume.value()) || ducking_volume.value() < 0.0f || ducking_volume.value() > 1.0f) {
                throw std::invalid_argument("ducking_volume debe estar en el rango [0.0, 1.0]");
            }
            a.ducking_volume = ducking_volume.value();
        }
        if (ducking_active.has_value()) a.ducking_active = ducking_active.value();
    }, nb::arg("master_volume") = nb::none(),
       nb::arg("master_muted") = nb::none(),
       nb::arg("ducking_volume") = nb::none(),
       nb::arg("ducking_active") = nb::none(),
       "Actualiza selectivamente los ajustes principales de volumen y atenuacion de audio");
}

} // namespace visemu::plugins
