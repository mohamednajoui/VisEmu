#ifdef NDEBUG
#undef NDEBUG
#endif
#include <iostream>
#include <cassert>
#include <filesystem>
#include "core/settings/settings.hpp"

int main() {
    std::cout << "===========================================" << std::endl;
    std::cout << "[TEST] Ejecutando Settings Unit Tests (VisEmu)" << std::endl;
    std::cout << "===========================================" << std::endl;

    auto& settings = tremu::settings::SettingsManager::instance();

    // 1. Verificar valores por defecto
    std::cout << "[1] Verificando configuraciones por defecto..." << std::endl;
    settings.reset_to_defaults();

    assert(settings.graphics.scaling_mode == tremu::settings::ScalingMode::Aspect10_9);
    assert(settings.graphics.palette_theme == 0);
    assert(settings.graphics.lcd_ghosting_factor >= 0.20f && settings.graphics.lcd_ghosting_factor <= 0.40f);
    assert(settings.emulation.speed_multiplier == 1.0f);
    assert(settings.emulation.pause_on_focus_loss == false);
    assert(settings.audio.master_volume == 0.85f);
    assert(settings.audio.master_muted == false);
    assert(settings.audio.ducking_active == false);
    assert(settings.audio.ducking_volume >= 0.20f && settings.audio.ducking_volume <= 0.35f);
    assert(settings.controls.default_dwell_time >= 0.5f);
    assert(settings.controls.orthogonal_dpad_lock == false);
    assert(settings.plugins.enable_worker_thread == true);
    assert(settings.plugins.show_vision_overlay == true);
    std::cout << "    -> Valores por defecto OK!" << std::endl;

    // 2. Modificación dinámica y persistencia en INI
    std::cout << "[2] Guardando configuracion personalizada en INI..." << std::endl;
    settings.graphics.scaling_mode = tremu::settings::ScalingMode::Integer2x;
    settings.graphics.lcd_ghosting_enabled = true;
    settings.graphics.lcd_ghosting_factor = 0.55f;
    settings.graphics.crt_scanlines = true;
    settings.graphics.crt_scanlines_intensity = 0.35f;
    settings.graphics.ambient_glow_enabled = true;
    settings.graphics.color_tint_enabled = true;
    settings.graphics.color_tint = 0x80336699;
    settings.emulation.speed_multiplier = 2.0f;
    settings.audio.master_volume = 0.8f;
    settings.audio.ducking_volume = 0.15f;
    settings.plugins.worker_target_fps = 60;
    settings.plugins.auto_run_script_path = "plugins/custom_bot.py";

    const std::string test_ini = "test_visemu_settings.ini";
    bool saved = settings.save_to_file(test_ini);
    (void)saved;
    assert(saved && "El archivo INI debe guardarse correctamente");
    assert(std::filesystem::exists(test_ini));
    std::cout << "    -> Guardado en " << test_ini << " OK!" << std::endl;

    // 3. Restaurar defaults y luego cargar el archivo guardado
    std::cout << "[3] Recargando archivo INI desde disco..." << std::endl;
    settings.reset_to_defaults();
    assert(settings.emulation.speed_multiplier == 1.0f);

    bool loaded = settings.load_from_file(test_ini);
    (void)loaded;
    assert(loaded && "El archivo INI debe cargarse correctamente");
    assert(settings.graphics.scaling_mode == tremu::settings::ScalingMode::Integer2x);
    assert(settings.graphics.lcd_ghosting_enabled == true);
    assert(std::abs(settings.graphics.lcd_ghosting_factor - 0.55f) < 0.01f);
    assert(settings.graphics.crt_scanlines == true);
    assert(std::abs(settings.graphics.crt_scanlines_intensity - 0.35f) < 0.01f);
    assert(settings.graphics.ambient_glow_enabled == true);
    assert(settings.graphics.color_tint_enabled == true);
    assert(settings.graphics.color_tint == 0x80336699);
    assert(std::abs(settings.emulation.speed_multiplier - 2.0f) < 0.01f);
    assert(std::abs(settings.audio.master_volume - 0.8f) < 0.01f);
    assert(std::abs(settings.audio.ducking_volume - 0.15f) < 0.01f);
    assert(settings.plugins.worker_target_fps == 60);
    assert(settings.plugins.auto_run_script_path == "plugins/custom_bot.py");
    std::cout << "    -> Recarga y deserialización de ajustes OK!" << std::endl;

    // 4. API de get_value / set_value (Cohesión con Python)
    std::cout << "[4] Probando API generica get_value y set_value para Python..." << std::endl;
    settings.set_value("emulation", "speed_multiplier", "0.5");
    assert(std::abs(settings.emulation.speed_multiplier - 0.5f) < 0.01f);
    std::string speed_str = settings.get_value("emulation", "speed_multiplier");
    assert(!speed_str.empty());

    settings.set_value("audio", "ducking_active", "true");
    assert(settings.audio.ducking_active == true);
    assert(settings.get_value("audio", "ducking_active") == "1");

    settings.set_value("audio", "ch1_muted", "true");
    assert(settings.audio.ch1_muted == true);

    settings.set_value("graphics", "crt_scanlines", "1");
    assert(settings.graphics.crt_scanlines == true);
    assert(settings.get_value("graphics", "crt_scanlines") == "1");

    settings.set_value("graphics", "ambient_glow_enabled", "0");
    assert(settings.graphics.ambient_glow_enabled == false);
    assert(settings.get_value("graphics", "ambient_glow_enabled") == "0");

    settings.set_value("graphics", "color_tint_enabled", "1");
    assert(settings.graphics.color_tint_enabled == true);
    assert(settings.get_value("graphics", "color_tint_enabled") == "1");

    settings.set_value("plugins", "show_vision_overlay", "false");
    assert(settings.plugins.show_vision_overlay == false);
    std::cout << "    -> API generica Python get/set OK!" << std::endl;

    // 5. Gestión de cajas de Vision Overlay
    std::cout << "[5] Probando Vision Overlays..." << std::endl;
    settings.clear_vision_overlays();
    assert(settings.vision_overlays.empty());

    settings.add_vision_overlay(10.0f, 20.0f, 50.0f, 30.0f, "Objeto", 0xFFFF0000);
    assert(settings.vision_overlays.size() == 1);
    assert(settings.vision_overlays[0].label == "Objeto");
    assert(settings.vision_overlays[0].x == 10.0f);

    settings.clear_vision_overlays();
    assert(settings.vision_overlays.empty());
    std::cout << "    -> Vision Overlays OK!" << std::endl;

    // Limpieza
    std::filesystem::remove(test_ini);

    std::cout << "===========================================" << std::endl;
    std::cout << "TODOS LOS TESTS DE AJUSTES PASARON AL 100%!" << std::endl;
    std::cout << "===========================================" << std::endl;
    return 0;
}
