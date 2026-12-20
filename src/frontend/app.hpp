#pragma once

#include "tremu/core.hpp"
#include "frontend/aid_profile.hpp"
#include "frontend/emulation_clock.hpp"
#include "frontend/audio_output.hpp"
#include <SDL3/SDL.h>
#include <imgui.h>
#include <string>
#include <memory>
#include <vector>
#include <array>

namespace visemu::frontend {
class NodeStudioWindow;
}

namespace tremu::frontend {

class App {
public:
    App();
    ~App();

    bool init(const char* title, int width, int height);
    void run();
    void shutdown();

    bool load_rom(const std::string& filepath);
    void set_paused(bool paused);
    [[nodiscard]] bool is_paused() const noexcept { return m_paused; }

private:
    void handle_input_event(const SDL_Event& event);
    void update_screen_texture();
    void reset_audio_timing();
    void process_audio(double seconds, bool playing);
    void refresh_rom_catalog();

    // Paneles Dear ImGui
    void render_main_menu_bar();
    void render_game_viewport();
    enum class Page { Library, Game, Aids, Create };
    enum class Workshop { Closed, Create, Edit, Manage };
    void run_workshop();
    void set_mod_session(bool running);
    void reset_game(bool notify_scripts);
    bool store_aid(core::Button button, const Aid& aid, bool show_pad);
    Workshop m_workshop = Workshop::Closed;
    void navigate(Page page);
    void release_controls();
    void render_library();
    void render_aids();
    void edit_aid(core::Button button);
    void render_creator();
    void render_controller(ImVec2 origin, float unit);
    void render_scan_bar(float width);
    void load_aids();
    bool save_aids();
    void render_debugger_panel();
    void render_memory_viewer_panel();
    void render_python_plugins_panel();
    void render_settings_panel();
    void render_quick_toolbar();
    void render_tile_sprite_inspector();
    void render_audio_visualizer();
    void render_cheats_and_cartridge_panel();

    // Guardado automático de batería (.sav) y estados visuales con miniatura OpenGL
    bool m_battery_load_failed = false;
    bool auto_save_battery_sram();
    void auto_load_battery_sram(const std::string& rom_path);
    bool perform_quick_save(int slot);
    bool perform_quick_load(int slot);

    // Temas visuales retro consola portátil
    enum class UITheme : uint8_t {
        DMGClassic   = 0, // consola portátil Clásico DMG-01 (1989)
        DMGDark      = 1, // consola portátil DMG Dark (Analizador Fósforo)
        PocketSilver = 2, // consola portátil plateada (1996 Plata)
        AtomicPurple = 3  // consola portátil a color (1998 Atomic Purple)
    };

    void apply_ui_theme(UITheme theme);

    // Diálogo nativo para seleccionar cualquier ROM (.gb, .gbc, .bin)
    std::string open_rom_file_dialog();

    // Notificaciones emergentes dinámicas (Toast Notifications)
    struct ToastNotification {
        std::string message;
        std::string title = "VisEmu";
        std::string icon = "";
        ImVec4 color = ImVec4(0.2f, 0.85f, 0.45f, 1.0f);
        float max_duration = 3.5f;
        float timer = 3.5f;
    };
    std::vector<ToastNotification> m_toasts;
    void add_toast(const std::string& message, const std::string& title = "VisEmu", const std::string& icon = "", const ImVec4& color = ImVec4(0.2f, 0.85f, 0.45f, 1.0f), float duration = 3.5f);
    void render_toasts();

    // Estilo visual retro de hardware
    void setup_modern_theme();

    UITheme          m_ui_theme = UITheme::DMGDark;
    ImFont*          m_font_default = nullptr;
    ImFont*          m_font_large = nullptr;
    ImFont*          m_font_mono = nullptr;

    SDL_Window*      m_window = nullptr;
    SDL_GLContext    m_gl_context = nullptr;
    AudioOutput m_audio_output;
    EmulationClock m_emulation_clock;
    std::vector<float> m_audio_mix;
    double m_idle_audio_fraction = 0.0;
    uint64_t m_last_audio_cycle = 0;
    unsigned int     m_logo_light = 0;
    unsigned int     m_logo_dark = 0;
    unsigned int     m_screen_texture = 0; // GLuint

    std::unique_ptr<tremu::core::IEmulatorCore> m_core;
    tremu::accessibility::AccessibilityPipeline m_accessibility_pipeline;

    bool m_running = true;
    bool m_paused = false;
    bool m_step_single_frame = false;
    bool m_step_single_inst = false;

    float m_emulation_speed = 1.0f;
    tremu::core::PaletteTheme m_current_palette = tremu::core::PaletteTheme::OriginalGreen;

    // Ventanas y modos del banco de trabajo hardware
    bool m_show_debugger = false;
    bool m_show_memory_viewer = false;
    bool m_show_python_plugins = false;
    bool m_show_settings = false;
    int m_settings_page = 0;
    bool m_confirm_reset = false;
    bool m_show_tile_viewer = false;
    bool m_show_audio_visualizer = false;
    bool m_show_cheats_panel = false;
    bool m_show_node_studio = false;
    Page m_page = Page::Library;
    bool m_resume_on_return = false;
    bool m_reset_scroll = false;
    bool m_open_options = false;
    char m_rom_search_filter[128] = "";

    std::unique_ptr<visemu::frontend::NodeStudioWindow> m_node_studio;
    int  m_selected_save_slot = 0;

    struct SaveSlotPreview {
        unsigned int gl_tex = 0;
        bool occupied = false;
        char timestamp[32] = "Espacio libre";
        char rom_title[48] = "";
    };
    std::array<SaveSlotPreview, 10> m_save_previews{};

    // Estado del Depurador SM83
    bool m_debugger_follow_pc = true;
    int  m_step_over_temp_bp = -1;
    char m_disasm_goto_buf[8] = "0100";
    char m_bp_input_buf[8] = "0100";
    char m_wp_input_buf[8] = "C000";
    bool m_wp_on_read = false;
    bool m_wp_on_write = true;
    char m_sym_addr_buf[8] = "0100";
    char m_sym_name_buf[64] = "MainLoop";

    // Estado del Estudio de Trucos, Buscador RAM y Cartucho/RTC
    char m_cheat_name_input[48] = "Vidas Infinitas";
    char m_cheat_addr_input[8] = "C000";
    int  m_cheat_val_input = 99;
    char m_gg_name_input[48] = "Codigo Game Genie";
    char m_gg_code_input[16] = "001-019-E6E";
    int  m_ram_search_val = 0;
    int  m_ram_diff_op_idx = 0;
    std::vector<uint16_t> m_ram_search_results;
    char m_sram_file_path[256] = "partida_guardada.sav";

    // Catálogo en caché de ROMs detectadas en disco con metadatos reales de cabecera ($0100-$014F)
    struct RomCatalogEntry {
        std::string display_name;
        std::string clean_title;
        std::string internal_title;
        std::string region_badge;
        std::string cart_type_label;
        std::string full_path;
        std::string sav_path;
        size_t size_kb = 0;
        size_t sram_kb = 0;
        bool has_battery = false;
        bool has_rtc = false;
        bool has_sav_file = false;
        bool is_gbc = false;
        bool is_sgb = false;
    };
    std::vector<RomCatalogEntry> m_rom_catalog;

    // Estado de reasignación de controles
    int m_rebinding_key_index = -1; // -1: ninguno, 0: Up, 1: Down, 2: Left, 3: Right, 4: A, 5: B, 6: Select, 7: Start

    // Post-procesamiento gráfico (LCD Ghosting, Grid y Ambilight en vivo)
    std::vector<uint32_t> m_previous_framebuffer;
    std::vector<uint32_t> m_postprocessed_framebuffer;
    float m_ambient_r = 25.0f;
    float m_ambient_g = 95.0f;
    float m_ambient_b = 55.0f;
    float m_sram_autosave_timer = 0.0f;

    // Monitor de rendimiento FPS y Audio
    float    m_current_fps = 60.0f;
    uint64_t m_fps_timer = 0;
    uint32_t m_fps_frame_count = 0;
    float    m_audio_vu_l = 0.0f;
    float    m_audio_vu_r = 0.0f;

    // Accesibilidad
    AidProfile m_profile;
    std::string m_aids_path;
    std::string m_aids_temp_path;
    core::Button m_edit_button = core::Button::A;
    accessibility::AccessibilityPipeline m_preview;
    float m_header_height = 0;

    // Modo de barrido para un solo pulsador (Single-Switch Scanning)
    float m_switch_scan_timer = 0.0f;
    int   m_switch_scan_idx = 0;
    float m_switch_pulse = 0;
    core::Button m_switch_button = core::Button::A;
    void  trigger_switch_selection();

    // Plugins Python
    char m_python_script_path[256] = "plugins/copper_raster_fx.py";
    char m_python_code_buffer[65536] = "import visemu\nvisemu.system.log('=== VisEmu Python Console Listo ===')\n";
    uint64_t m_frame_counter = 0;

    std::string m_loaded_rom_path;
    std::string m_loaded_rom_title;
    char m_manual_rom_path[512] = "";
    bool m_show_load_rom_dialog = false;
    std::string m_status_message = "Listo para cargar un cartucho ROM de consola portátil.";
};

} // namespace tremu::frontend
