#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include <array>

namespace tremu::settings {

enum class ScalingMode : uint8_t {
    Aspect10_9 = 0,    // Mantener relación de aspecto 10:9 con barras negras laterales/superiores
    Integer1x  = 1,    // 160x144
    Integer2x  = 2,    // 320x288
    Integer3x  = 3,    // 480x432
    Integer4x  = 4,    // 640x576
    Stretch    = 5     // Estirar a ventana completa
};

struct GraphicsSettings {
    ScalingMode scaling_mode = ScalingMode::Aspect10_9;
    uint8_t     palette_theme = 0;       // 0: DMG Verde, 1: Pocket Gris, 2: Alto Contraste, 3: Noche
    bool        lcd_ghosting_enabled = true; // Simulación de persistencia LCD DMG
    float       lcd_ghosting_factor = 0.25f; // 0.0f a 0.80f
    bool        lcd_grid_enabled = true;     // Simulación de cuadrícula de píxeles DMG
    float       lcd_grid_intensity = 0.12f;  // 0.0f a 0.50f
    bool        show_fps = true;

    // Efectos de cámara y post-procesado avanzados (controlables desde Python y GUI)
    float       screen_shake_intensity = 0.0f; // Amplitud del temblor en píxeles
    float       screen_shake_timer     = 0.0f; // Tiempo restante de temblor en segundos
    float       screen_flash_timer     = 0.0f; // Tiempo restante de flash
    uint32_t    screen_flash_color     = 0xFFFFFFFF;
    bool        color_tint_enabled     = false;
    uint32_t    color_tint             = 0x00000000;
    bool        crt_scanlines          = false;
    float       crt_scanlines_intensity = 0.25f;
    float       camera_offset_x        = 0.0f;
    float       camera_offset_y        = 0.0f;
    float       camera_zoom            = 1.0f;
    bool        ambient_glow_enabled   = true; // Efecto Ambilight en la pantalla
};

struct EmulationSettings {
    float speed_multiplier = 1.0f; // 0.25x (cámara lenta asistiva) a 4.0x (avance rápido)
    bool  pause_on_focus_loss = false;
    bool  boot_clean_room = true;
};

struct AudioSettings {
    float master_volume = 0.85f; // 0.0f - 1.0f
    bool  master_muted = false;
    
    // Mezclador de los 4 canales de consola portátil
    bool  ch1_muted = false;
    float ch1_volume = 1.0f;
    bool  ch2_muted = false;
    float ch2_volume = 1.0f;
    bool  ch3_muted = false;
    float ch3_volume = 1.0f;
    bool  ch4_muted = false;
    float ch4_volume = 1.0f;

    // Atenuación asistiva (Audio Ducking) para lectores de pantalla / TTS
    float ducking_volume = 0.25f;
    bool  ducking_active = false;
};

struct ControlBindings {
    uint32_t key_up     = 82; // SDL_SCANCODE_UP
    uint32_t key_down   = 81; // SDL_SCANCODE_DOWN
    uint32_t key_left   = 80; // SDL_SCANCODE_LEFT
    uint32_t key_right  = 79; // SDL_SCANCODE_RIGHT
    uint32_t key_a      = 29; // SDL_SCANCODE_Z
    uint32_t key_b      = 27; // SDL_SCANCODE_X
    uint32_t key_select = 42; // SDL_SCANCODE_BACKSPACE
    uint32_t key_start  = 40; // SDL_SCANCODE_RETURN

    // Parámetros por defecto de la capa de accesibilidad
    float default_dwell_time = 0.8f;     // Segundos
    float default_autofire_rate = 8.0f;  // Hz
    float switch_scan_interval = 0.8f;   // Segundos
    bool  orthogonal_dpad_lock = false;  // Bloqueo de 4 direcciones
};

struct VisionOverlayRect {
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    uint32_t color = 0x00FF00FF; // RGBA
    std::string label;
};

struct CustomTextOverlay {
    float x = 0.0f;
    float y = 0.0f;
    float scale = 1.0f;
    uint32_t color = 0xFFFFFFFF;
    std::string text;
};

struct CustomLineOverlay {
    float x1 = 0.0f;
    float y1 = 0.0f;
    float x2 = 0.0f;
    float y2 = 0.0f;
    float thickness = 1.5f;
    uint32_t color = 0x00FF00FF;
};

struct CustomCircleOverlay {
    float cx = 0.0f;
    float cy = 0.0f;
    float radius = 5.0f;
    float thickness = 1.5f;
    uint32_t color = 0x00FF00FF;
    bool filled = false;
};

struct CustomRectOverlay {
    float x = 0.0f;
    float y = 0.0f;
    float w = 10.0f;
    float h = 10.0f;
    float thickness = 1.5f;
    uint32_t color = 0x00FF00FF;
    bool filled = false;
    float rounding = 0.0f;
};

struct CustomTriangleOverlay {
    float x1 = 0.0f, y1 = 0.0f;
    float x2 = 0.0f, y2 = 0.0f;
    float x3 = 0.0f, y3 = 0.0f;
    float thickness = 1.5f;
    uint32_t color = 0x00FF00FF;
    bool filled = false;
};

struct PluginSettings {
    bool        enable_worker_thread = true;
    int         worker_target_fps = 30; // 10, 15, 30, 60 FPS
    bool        auto_run_on_rom_load = false;
    std::string auto_run_script_path;
    bool        show_vision_overlay = true; // Superposición de cajas de IA
    float       tts_speech_rate = 1.0f;     // Velocidad de voz asistiva
};

class SettingsManager {
public:
    static SettingsManager& instance();

    GraphicsSettings  graphics;
    EmulationSettings emulation;
    AudioSettings     audio;
    ControlBindings   controls;
    PluginSettings    plugins;

    // Primitivas de renderizado de visión y HUD generadas por Python
    std::vector<VisionOverlayRect> vision_overlays;
    std::vector<CustomTextOverlay> text_overlays;
    std::vector<CustomLineOverlay> line_overlays;
    std::vector<CustomCircleOverlay> circle_overlays;
    std::vector<CustomRectOverlay> rect_overlays;
    std::vector<CustomTriangleOverlay> triangle_overlays;

    bool load_from_file(const std::string& filepath = "visemu_settings.ini");
    bool save_to_file(const std::string& filepath = "visemu_settings.ini") const;
    void reset_to_defaults();

    // Métodos accesibles desde Python
    std::string get_value(const std::string& section, const std::string& key) const;
    void set_value(const std::string& section, const std::string& key, const std::string& value);

    void clear_vision_overlays() {
        vision_overlays.clear();
        text_overlays.clear();
        line_overlays.clear();
        circle_overlays.clear();
        rect_overlays.clear();
        triangle_overlays.clear();
    }
    void add_vision_overlay(float x, float y, float w, float h, const std::string& label, uint32_t color) {
        vision_overlays.push_back({x, y, w, h, color, label});
    }
    void add_text_overlay(float x, float y, const std::string& text, uint32_t color, float scale = 1.0f) {
        text_overlays.push_back({x, y, scale, color, text});
    }
    void add_line_overlay(float x1, float y1, float x2, float y2, uint32_t color, float thickness = 1.5f) {
        line_overlays.push_back({x1, y1, x2, y2, thickness, color});
    }
    void add_circle_overlay(float cx, float cy, float radius, uint32_t color, bool filled = false, float thickness = 1.5f) {
        circle_overlays.push_back({cx, cy, radius, thickness, color, filled});
    }
    void add_rect_overlay(float x, float y, float w, float h, uint32_t color, bool filled = false, float thickness = 1.5f, float rounding = 0.0f) {
        rect_overlays.push_back({x, y, w, h, thickness, color, filled, rounding});
    }
    void add_triangle_overlay(float x1, float y1, float x2, float y2, float x3, float y3, uint32_t color, bool filled = false, float thickness = 1.5f) {
        triangle_overlays.push_back({x1, y1, x2, y2, x3, y3, thickness, color, filled});
    }

private:
    SettingsManager();
};

} // namespace tremu::settings
