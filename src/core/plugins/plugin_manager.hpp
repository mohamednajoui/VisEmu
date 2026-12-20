#pragma once

#include "tremu/core.hpp"
#include "tremu/accessibility.hpp"

#include <string>
#include <vector>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <atomic>
#include <functional>
#include <span>
#include <unordered_set>
#include <unordered_map>
#include <tuple>
#include <deque>
#include <condition_variable>

namespace visemu::plugins {

struct MemoryWriteCmd {
    uint16_t address;
    uint8_t  value;
};

struct ButtonCmd {
    tremu::core::Button button;
    bool                pressed;
};

struct LatchCmd {
    tremu::core::Button button;
    bool                enabled;
};

struct AutoFireCmd {
    tremu::core::Button button;
    bool                enabled;
    float               rate_hz;
};

class CoreAccessGuard {
public:
    CoreAccessGuard(std::recursive_mutex& mutex, tremu::core::IEmulatorCore* core);
    CoreAccessGuard(CoreAccessGuard&&) noexcept = default;
    CoreAccessGuard& operator=(CoreAccessGuard&&) noexcept = default;

    explicit operator bool() const noexcept { return m_core != nullptr; }
    tremu::core::IEmulatorCore* operator->() const noexcept { return m_core; }

private:
    std::unique_lock<std::recursive_mutex> m_lock;
    tremu::core::IEmulatorCore* m_core;
};

struct DwellCmd {
    tremu::core::Button button;
    float               duration;
};

struct CustomPaletteCmd {
    uint32_t c0;
    uint32_t c1;
    uint32_t c2;
    uint32_t c3;
};

struct RecordedFrameInput {
    uint64_t frame_index = 0;
    uint8_t buttons_mask = 0;
};

struct Watchpoint {
    uint16_t address = 0;
    bool on_read = true;
    bool on_write = true;
    std::function<void(uint16_t, bool, uint8_t, uint16_t)> callback = nullptr;
    int overshoot_count = 0;
};

struct FrameCallbackEntry {
    uint32_t id = 0;
    std::function<void()> fn;
    int overshoot_count = 0;
    bool workshop = false;
};

struct StartCallbackEntry {
    uint32_t id = 0;
    std::function<void()> fn;
};

struct ScanlineCallbackEntry {
    uint32_t id = 0;
    std::function<void(uint8_t)> fn;
    int overshoot_count = 0;
};

struct SerialCallbackEntry {
    uint32_t id = 0;
    std::function<void(uint8_t)> fn;
    int overshoot_count = 0;
};

struct CheatEntry {
    std::string name;
    uint16_t address = 0;
    uint8_t value = 0;
    int compare = -1;
    bool is_game_genie = false;
    bool enabled = true;
};

struct WatchpointHit {
    uint16_t address = 0;
    bool is_write = false;
    uint8_t value = 0;
    uint16_t pc = 0;
};

class PluginManager {
public:
    static PluginManager& instance();

    PluginManager();
    ~PluginManager();

    // Ciclo de vida del interprete embebido
    bool initialize(tremu::core::IEmulatorCore* core, tremu::accessibility::AccessibilityPipeline* pipeline);
    void shutdown();
    [[nodiscard]] bool is_initialized() const noexcept { return m_initialized; }

    // Publicación de nuevo cuadro desde el hilo del emulador (60 FPS)
    void publish_frame(std::span<const uint32_t> fb_rgba, uint64_t frame_index);

    // Vaciado de comandos generados por Python hacia el emulador
    void drain_commands(tremu::core::IEmulatorCore& core, tremu::accessibility::AccessibilityPipeline& pipeline);

    // Ejecución de scripts en el hilo de trabajo asíncrono
    bool run_script_file(const std::string& filepath);
    bool run_code_string(const std::string& python_code);
    bool run_script_file_sync(const std::string& filepath);
    bool run_code_string_sync(const std::string& python_code);
    void stop_script();

    [[nodiscard]] bool is_script_running() const noexcept { return m_script_running; }
    [[nodiscard]] std::string get_current_script() const;

    // Consola y registros en vivo para la interfaz Dear ImGui
    void log(const std::string& message);
    [[nodiscard]] std::vector<std::string> get_logs();
    void clear_logs();

    // Acceso interno para las funciones del módulo Python 'visemu'
    uint8_t* get_latest_framebuffer_ptr() noexcept;
    void get_framebuffer_snapshot(uint8_t* out_rgba_dest);
    void get_pixel_rgba(int x, int y, uint8_t out_rgba[4]);
    void set_pixel_rgba(int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a);
    [[nodiscard]] CoreAccessGuard lock_core() { return CoreAccessGuard(m_core_access_mutex, m_core); }
    tremu::accessibility::AccessibilityPipeline* get_pipeline() noexcept { return m_pipeline; }

    void enqueue_button(tremu::core::Button btn, bool pressed);
    void enqueue_memory_write(uint16_t address, uint8_t value);
    void enqueue_latch(tremu::core::Button btn, bool enabled);
    void enqueue_autofire(tremu::core::Button btn, bool enabled, float rate_hz);
    void enqueue_dwell(tremu::core::Button btn, float duration);
    void enqueue_release_all_latches();
    void enqueue_custom_palette(uint32_t c0, uint32_t c1, uint32_t c2, uint32_t c3);

    // Callbacks por cuadro
    uint32_t register_frame_callback(std::function<void()> callback, bool workshop = false);
    bool unregister_frame_callback(uint32_t token);
    void clear_frame_callbacks();
    void set_on_frame_callback(std::function<void()> cb);

    // Callbacks de inicio / ciclo de vida
    uint32_t register_start_callback(std::function<void()> callback);
    bool unregister_start_callback(uint32_t token);
    void clear_start_callbacks();
    void trigger_start_callbacks();

    void set_status_message(const std::string& msg);
    [[nodiscard]] std::string get_status_message();

    // Estados de Guardado (Save States Slots 0..9 y Archivo)
    bool save_state_slot(int slot);
    bool load_state_slot(int slot);
    bool save_state_to_file(const std::string& path);
    bool load_state_from_file(const std::string& path);

    // Motor de Trucos (Memory Freeze)
    void freeze_memory(uint16_t address, uint8_t value);
    void unfreeze_memory(uint16_t address);
    void clear_frozen_memory();
    [[nodiscard]] std::vector<std::pair<uint16_t, uint8_t>> get_frozen_memory();

    // Motor de Trucos Nombrados y Game Genie
    void add_freeze_cheat(const std::string& name, uint16_t address, uint8_t value);
    bool add_game_genie_cheat(const std::string& name, const std::string& code, uint16_t& out_addr, uint8_t& out_val, int& out_cmp);
    bool disable_cheat(const std::string& name);
    bool enable_cheat(const std::string& name);
    void clear_named_cheats();
    void sync_rom_patches_to_core();
    [[nodiscard]] std::vector<CheatEntry> get_all_cheats();

    // Búsqueda de Memoria
    [[nodiscard]] std::vector<uint16_t> search_memory(uint8_t value);

    // Capturas de Pantalla (BMP)
    bool save_screenshot_bmp(const std::string& filepath);

    // Inspección de Mosaicos y Mapas VRAM
    [[nodiscard]] std::vector<uint8_t> get_tile_pixels(int tile_id);
    [[nodiscard]] std::vector<uint8_t> get_tile_data(int tile_id);
    [[nodiscard]] std::vector<uint8_t> get_bg_map(int map_index);

    // Modificación directa de sprites OAM, mosaicos y mapas VRAM
    void set_oam_sprite(size_t index, uint8_t y, uint8_t x, uint8_t tile, uint8_t flags);
    void set_bg_tile(int map_index, int x, int y, uint8_t tile_id);
    void set_vram_tile(int tile_id, const std::vector<uint8_t>& tile_bytes);

    // Audio inyectado y sintetizador de ondas
    void enqueue_beep(float frequency, float duration, float volume, const std::string& waveform);
    void enqueue_audio_samples(const std::vector<float>& samples);
    void mix_injected_audio(std::span<float> buffer);

    // Primitivas gráficas para HUD, radares y anotaciones visuales

    // Motor de búsqueda de memoria diferencial (Cheat Search & Game Hacker)
    void take_memory_snapshot();
    [[nodiscard]] std::vector<uint16_t> memory_diff(const std::string& op, int value, int delta);

    // Grabación de entradas Joypad (TAS & Macros)
    void start_input_recording();
    std::vector<RecordedFrameInput> stop_input_recording();
    [[nodiscard]] bool is_recording_inputs() const noexcept;
    void queue_input_macro(const std::vector<uint8_t>& macro_masks);

    // Watchpoints de memoria (lectura y escritura)
    void add_watchpoint(uint16_t addr, bool on_read = true, bool on_write = true, std::function<void(uint16_t, bool, uint8_t, uint16_t)> callback = nullptr);
    void remove_watchpoint(uint16_t addr);
    void clear_watchpoints();
    [[nodiscard]] std::vector<WatchpointHit> get_watchpoint_hits();
    void record_watchpoint_hit(uint16_t addr, bool is_write, uint8_t val, uint16_t pc);

    // Callbacks de Scanline PPU
    uint32_t register_scanline_callback(uint8_t line, std::function<void(uint8_t)> callback);
    bool unregister_scanline_callback(uint32_t token);
    void clear_scanline_callbacks();
    void on_scanline(uint8_t line);

    // Cable Link Serial
    void send_serial_byte(uint8_t byte);
    uint32_t register_serial_callback(std::function<void(uint8_t)> callback);
    bool unregister_serial_callback(uint32_t token);
    void clear_serial_callbacks();
    void on_serial_output(uint8_t byte);

    // Gancho de acceso a memoria
    void on_memory_access(uint16_t addr, uint8_t val, bool is_write);

    // Volcado de todos los 384 mosaicos de VRAM (384 * 8 * 8)
    [[nodiscard]] std::vector<uint8_t> get_all_tiles_pixels();

    // Framebuffer custom override desde Python
    void set_framebuffer_override(const uint8_t* rgba_data, size_t size);
    void clear_framebuffer_override();
    [[nodiscard]] bool has_framebuffer_override() const noexcept { return m_has_custom_fb; }
    bool copy_custom_framebuffer(std::vector<uint32_t>& out_fb);

    // Ratón interactivo sobre el viewport LCD
    struct MouseViewportState {
        int x = -1;
        int y = -1;
        bool left = false;
        bool right = false;
        bool hover = false;
    };
    void update_mouse_viewport(int x, int y, bool left, bool right, bool hover);
    [[nodiscard]] MouseViewportState get_mouse_viewport();

    // Efectos de sacudida y destello de pantalla (Screen Shake & Flash)
    void screen_shake(float amplitude, int frames);
    void screen_flash(uint32_t color, int frames);
    [[nodiscard]] float get_screen_shake_amp() const noexcept { return m_screen_shake_amp; }
    [[nodiscard]] int get_screen_shake_frames() const noexcept { return m_screen_shake_frames; }
    void decrement_screen_shake() noexcept { if (m_screen_shake_frames > 0) m_screen_shake_frames--; }
    [[nodiscard]] uint32_t get_screen_flash_color() const noexcept { return m_screen_flash_col; }
    [[nodiscard]] int get_screen_flash_frames() const noexcept { return m_screen_flash_frames; }
    [[nodiscard]] int get_screen_flash_max_frames() const noexcept { return m_screen_flash_max_frames; }
    void decrement_screen_flash() noexcept { if (m_screen_flash_frames > 0) m_screen_flash_frames--; }

    // Profiler de instrucciones SM83 y análisis de rendimiento
    void start_profiler();
    void stop_profiler();
    void reset_profiler();
    [[nodiscard]] bool is_profiler_active() const noexcept { return m_profiler_active; }
    void record_pc_hit(uint16_t pc);
    [[nodiscard]] std::vector<std::pair<uint16_t, uint64_t>> get_profiler_hotspots(size_t top_n);

    // Inyección atómica de Joypad para agentes de IA / Bots
    void inject_joypad_mask(uint8_t mask);

    // Tabla de Símbolos y Desensamblado Simbólico
    void add_symbol(uint16_t address, const std::string& name);
    bool load_symbols_file(const std::string& filepath);
    [[nodiscard]] std::string get_symbol(uint16_t address);
    [[nodiscard]] int32_t get_symbol_address(const std::string& name);
    void clear_symbols();
    [[nodiscard]] std::unordered_map<uint16_t, std::string> get_all_symbols();

    // Grabación Continua de Audio WAV
    bool start_audio_recording(const std::string& filepath = "visemu_recording.wav");
    bool stop_audio_recording();
    [[nodiscard]] bool is_recording_audio() const noexcept { return m_is_recording_audio; }
    void feed_recorded_audio(std::span<const float> samples);

    // Notificaciones flotantes animadas (Toast Notifications)
    struct ToastMsg {
        std::string message;
        std::string title;
        std::string icon;
        float duration = 3.5f;
        uint32_t color = 0xFF40D040;
    };
    void enqueue_toast(const std::string& message, const std::string& title, const std::string& icon, float duration, uint32_t color);
    [[nodiscard]] std::vector<ToastMsg> drain_toasts();

    // Tema visual y título de ventana solicitados desde Python
    std::atomic<int> req_change_ui_theme = -1;
    void set_window_title(const std::string& title);
    [[nodiscard]] std::string drain_window_title();

    // Volcado de memoria 64 KB y estados de guardado en memoria
    [[nodiscard]] std::vector<uint8_t> get_memory_dump();
    [[nodiscard]] std::vector<uint8_t> save_state_bytes();
    bool load_state_bytes(std::span<const uint8_t> bytes);

    // Consulta de controles
    [[nodiscard]] bool is_button_down(tremu::core::Button btn);
    [[nodiscard]] std::vector<bool> get_all_button_states();
    [[nodiscard]] bool button_pressed(tremu::core::Button button) const noexcept;

    // Control de emulación y estado de pausa real
    [[nodiscard]] bool is_paused() const noexcept { return m_is_paused.load(); }
    void set_paused(bool paused) noexcept { m_is_paused.store(paused); }

    // Control de emulación solicitado por Python
    std::atomic<bool> req_pause = false;
    std::atomic<bool> req_resume = false;
    std::atomic<bool> req_reset = false;
    std::atomic<bool> req_step_frame = false;
    std::atomic<bool> req_step_instruction = false;
    std::atomic<int>  req_rewind_steps = 0;
    std::string       req_load_rom_path;
    std::mutex        req_rom_mutex;

    // Breakpoints
    void add_breakpoint(uint16_t addr) {
        std::lock_guard<std::mutex> lock(m_bp_mutex);
        m_breakpoints.insert(addr);
    }
    void remove_breakpoint(uint16_t addr) {
        std::lock_guard<std::mutex> lock(m_bp_mutex);
        m_breakpoints.erase(addr);
    }
    void clear_breakpoints() {
        std::lock_guard<std::mutex> lock(m_bp_mutex);
        m_breakpoints.clear();
    }
    [[nodiscard]] std::vector<uint16_t> get_breakpoints() {
        std::lock_guard<std::mutex> lock(m_bp_mutex);
        return { m_breakpoints.begin(), m_breakpoints.end() };
    }
    [[nodiscard]] bool check_breakpoint(uint16_t addr) {
        std::lock_guard<std::mutex> lock(m_bp_mutex);
        return m_breakpoints.count(addr) > 0;
    }

    // Rebobinado (Rewind Snapshots Ring Buffer)
    void clear_rewind_history() {
        std::lock_guard<std::mutex> lock(m_rewind_mutex);
        m_rewind_history.clear();
        req_rewind_steps = 0;
    }
    void push_rewind_snapshot(std::vector<uint8_t> state) {
        if (state.empty()) return;
        std::lock_guard<std::mutex> lock(m_rewind_mutex);
        if (m_rewind_history.size() >= 120) { // Hasta 120 snapshots
            m_rewind_history.pop_front();
        }
        m_rewind_history.push_back(std::move(state));
    }
    bool pop_rewind_snapshot(std::vector<uint8_t>& out_state) {
        std::lock_guard<std::mutex> lock(m_rewind_mutex);
        if (m_rewind_history.empty()) return false;
        out_state = std::move(m_rewind_history.back());
        m_rewind_history.pop_back();
        return true;
    }
    [[nodiscard]] size_t get_rewind_snapshots_count() {
        std::lock_guard<std::mutex> lock(m_rewind_mutex);
        return m_rewind_history.size();
    }

private:
    std::mutex                           m_bp_mutex;
    std::unordered_set<uint16_t>         m_breakpoints;
    std::mutex                           m_rewind_mutex;
    std::deque<std::vector<uint8_t>>     m_rewind_history;

    std::mutex                           m_freeze_mutex;
    std::vector<std::pair<uint16_t, uint8_t>> m_frozen_memory;
    void worker_loop();
    void join_script_thread();

    tremu::core::IEmulatorCore*                  m_core = nullptr;
    tremu::accessibility::AccessibilityPipeline* m_pipeline = nullptr;
    std::recursive_mutex                         m_core_access_mutex;

    std::atomic<bool> m_initialized = false;
    std::atomic<bool> m_worker_running = false;
    std::atomic<bool> m_script_running = false;
    std::atomic<bool> m_script_stop_requested = false;
    std::atomic<unsigned long> m_script_thread_id = 0;
    mutable std::mutex m_script_mutex;
    std::thread m_script_thread;
    int               m_overshoot_count = 0;
    std::string       m_active_script_name;

    // Double buffering para el framebuffer zero-copy accesible desde Python
    std::vector<uint8_t> m_framebuffer_back; // 160 * 144 * 4 bytes RGBA
    std::vector<uint8_t> m_framebuffer_work; // Copia estable para el hilo de Python
    std::mutex           m_fb_mutex;
    std::atomic<bool>    m_new_frame_available = false;
    uint64_t             m_published_frame_index = 0;
    uint8_t              m_published_buttons = 0;

    // Colas de comandos entrantes desde Python hacia el emulador
    std::mutex                  m_cmd_mutex;
    std::vector<ButtonCmd>      m_button_queue;
    std::vector<MemoryWriteCmd> m_mem_queue;
    std::vector<LatchCmd>       m_latch_queue;
    std::vector<AutoFireCmd>    m_autofire_queue;
    std::vector<DwellCmd>       m_dwell_queue;
    bool                        m_release_all_latches_queued = false;
    std::vector<CustomPaletteCmd> m_palette_queue;

    // Hilo de trabajo asíncrono para no interrumpir los 60 FPS
    std::thread m_worker_thread;

    // Callbacks de eventos para scripts Python
    std::mutex                      m_callback_mutex;
    std::vector<FrameCallbackEntry> m_frame_callbacks;

    std::mutex                      m_start_mutex;
    std::vector<StartCallbackEntry> m_start_callbacks;

    std::atomic<uint32_t>           m_next_callback_id{ 1 };

    // Registro de consola
    std::mutex               m_log_mutex;
    std::vector<std::string> m_logs;
    std::string              m_status_message;

    // Buffer de audio inyectado (tonos sintetizados y PCM)
    std::mutex         m_audio_mutex;
    std::vector<float> m_injected_audio_queue;

    // Framebuffer custom override
    std::mutex            m_custom_fb_mutex;
    std::vector<uint32_t> m_custom_fb;
    std::atomic<bool>     m_has_custom_fb = false;

    // Toasts flotantes
    std::mutex            m_toast_mutex;
    std::vector<ToastMsg> m_toasts;

    // Título de ventana
    std::mutex            m_title_mutex;
    std::string           m_req_window_title;

    // Primitivas gráficas para HUD

    // Motor de búsqueda de memoria diferencial
    std::mutex                    m_mem_diff_mutex;
    std::vector<uint8_t>          m_memory_baseline;

    // Grabación y macros TAS
    std::mutex                      m_tas_mutex;
    bool                            m_is_recording_inputs = false;
    std::vector<RecordedFrameInput> m_recorded_inputs;
    std::deque<uint8_t>             m_macro_playback_queue;

    // Watchpoints de memoria
    std::mutex                               m_wp_mutex;
    std::unordered_map<uint16_t, Watchpoint> m_watchpoints;
    std::vector<WatchpointHit>               m_watchpoint_hits;
    std::atomic<bool>                        m_has_watchpoints = false;

    // Ratón y pantalla táctil sobre la vista LCD
    std::mutex         m_mouse_mutex;
    MouseViewportState m_mouse_state;

    // Efectos de pantalla (Screen Shake & Flash)
    std::atomic<float>    m_screen_shake_amp = 0.0f;
    std::atomic<int>      m_screen_shake_frames = 0;
    std::atomic<uint32_t> m_screen_flash_col = 0;
    std::atomic<int>      m_screen_flash_frames = 0;
    std::atomic<int>      m_screen_flash_max_frames = 0;

    // Profiler de instrucciones SM83
    std::mutex                             m_profiler_mutex;
    std::atomic<bool>                      m_profiler_active = false;
    std::unordered_map<uint16_t, uint64_t> m_profiler_counts;

    // Estado real de pausa de la emulación
    std::atomic<bool>                      m_is_paused = false;

    // Tabla de símbolos
    std::mutex                                m_symbol_mutex;
    std::unordered_map<uint16_t, std::string> m_symbols;
    std::unordered_map<std::string, uint16_t> m_symbol_names;

    // Grabación continua de audio WAV
    std::atomic<bool>                         m_is_recording_audio = false;
    std::string                               m_audio_record_path;
    std::mutex                                m_audio_rec_mutex;
    std::vector<float>                        m_recorded_audio_samples;

    std::condition_variable                   m_frame_cv;
    std::mutex                                m_cheat_mutex;
    std::unordered_map<std::string, CheatEntry> m_named_cheats;

    std::mutex                                m_scanline_mutex;
    std::unordered_map<uint8_t, std::vector<ScanlineCallbackEntry>> m_scanline_callbacks;
    std::atomic<bool>                         m_has_scanline_callbacks = false;

    std::mutex                                m_serial_mutex;
    std::vector<SerialCallbackEntry>          m_serial_callbacks;
    std::atomic<bool>                         m_has_serial_callbacks = false;
};

} // namespace visemu::plugins
