#include "core/plugins/plugin_manager.hpp"
#include "core/settings/settings.hpp"
#include "core/state_io.hpp"
#include <cstdlib>
#include <iomanip>

#include <iostream>
#include <fstream>
#include <sstream>
#include <chrono>
#include <algorithm>

#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include <nanobind/nanobind.h>

extern "C" PyObject* PyInit_visemu();

namespace visemu::plugins {

namespace {

// Los callbacks de cuadro deben observar el mando de la imagen que están procesando.
thread_local int frame_buttons = -1;

void log_callback_exception(const char* callback_name, const char* exception_message = nullptr) {
    std::string message = std::string("Error en callback ") + callback_name;
    if (exception_message) {
        message += std::string(": ") + exception_message;
    } else {
        message += ": excepción C++ no identificada";
    }

    if (PyErr_Occurred()) {
        PyObject* error_type = nullptr;
        PyObject* error_value = nullptr;
        PyObject* error_traceback = nullptr;
        PyErr_Fetch(&error_type, &error_value, &error_traceback);
        PyErr_NormalizeException(&error_type, &error_value, &error_traceback);

        PyObject* error_text = error_value ? PyObject_Str(error_value) : nullptr;
        if (error_text) {
            const char* utf8_error = PyUnicode_AsUTF8(error_text);
            if (utf8_error) {
                message += std::string(" (Python: ") + utf8_error + ")";
            }
            Py_DECREF(error_text);
        }
        Py_XDECREF(error_type);
        Py_XDECREF(error_value);
        Py_XDECREF(error_traceback);
        if (PyErr_Occurred()) {
            PyErr_Clear();
        }
    }

    PluginManager::instance().log(message);
}

} // namespace

static PyThreadState* s_main_thread_state = nullptr;

CoreAccessGuard::CoreAccessGuard(std::recursive_mutex& mutex, tremu::core::IEmulatorCore* core)
    : m_lock(mutex, std::defer_lock), m_core(core) {
    if (m_lock.try_lock()) return;

    if (Py_IsInitialized() && PyGILState_Check()) {
        PyThreadState* thread_state = PyEval_SaveThread();
        m_lock.lock();
        PyEval_RestoreThread(thread_state);
        return;
    }

    m_lock.lock();
}

PluginManager& PluginManager::instance() {
    static PluginManager s_instance;
    return s_instance;
}

PluginManager::PluginManager() {
    m_framebuffer_back.resize(160 * 144 * 4, 0);
    m_framebuffer_work.resize(160 * 144 * 4, 0);
}

PluginManager::~PluginManager() {
    shutdown();
}

bool PluginManager::initialize(tremu::core::IEmulatorCore* core, tremu::accessibility::AccessibilityPipeline* pipeline) {
    if (m_initialized) return true;

    m_core = core;
    m_pipeline = pipeline;

    // 1. Agregar el módulo incorporado 'visemu' a la tabla inittab de Python
    if (PyImport_AppendInittab("visemu", PyInit_visemu) == -1) {
        log("Error crítico al registrar módulo Python 'visemu'.");
        return false;
    }
    PyConfig config;
    PyConfig_InitPythonConfig(&config);
    config.parse_argv = 0;
    config.install_signal_handlers = 0;
    PyStatus status = PyStatus_Ok();
#ifdef VISEMU_PYTHON_HOME
    if (!getenv("PYTHONHOME")) {
        status = PyConfig_SetString(&config, &config.home, VISEMU_PYTHON_HOME);
    }
#endif
    if (!PyStatus_Exception(status)) status = Py_InitializeFromConfig(&config);
    PyConfig_Clear(&config);
    if (PyStatus_Exception(status)) {
        log(std::string("Error al iniciar Python: ") + (status.err_msg ? status.err_msg : "inicio cancelado"));
        return false;
    }

    // 3. Redirigir stdout y stderr de Python a visemu.system.log para que print() sea visible en GUI
    const char* redirect_script = R"(
import sys, visemu
sys.modules["tremu"] = visemu

class _VisEmuStdOut:
    encoding = "utf-8"
    def isatty(self):
        return False
    def write(self, s):
        if s and s != '\n':
            visemu.system.log(s.rstrip())
        return len(s)
    def flush(self):
        pass

sys.stdout = _VisEmuStdOut()
sys.stderr = _VisEmuStdOut()
)";
    if (PyRun_SimpleString(redirect_script) != 0) {
        log("Error al cargar la API nativa de VisEmu.");
        Py_FinalizeEx();
        return false;
    }

    if (m_core) {
        m_core->set_instruction_hook([this](uint16_t pc) {
            record_pc_hit(pc);
        });
        m_core->set_memory_access_hook([this](uint16_t addr, uint8_t val, bool is_write) {
            on_memory_access(addr, val, is_write);
        });
        m_core->set_scanline_hook([this](uint8_t line) {
            on_scanline(line);
        });
        m_core->set_serial_hook([this](uint8_t byte) {
            on_serial_output(byte);
        });
        sync_rom_patches_to_core();
    }

    // 4. Liberar el GIL para permitir que otros hilos y el emulador corran a 60 FPS
    s_main_thread_state = PyEval_SaveThread();

    m_initialized = true;
    m_worker_running = true;

    // 5. Iniciar el hilo de trabajo asíncrono para los scripts de Python
    m_worker_thread = std::thread(&PluginManager::worker_loop, this);

    log("Intérprete de Python 3.14 embebido y motor 'visemu' listos.");
    return true;
}

void PluginManager::shutdown() {
    if (!m_initialized) return;

    stop_script();
    join_script_thread();

    m_worker_running = false;
    m_frame_cv.notify_all();
    if (m_worker_thread.joinable()) {
        m_worker_thread.join();
    }
    if (m_core) {
        m_core->set_instruction_hook({});
        m_core->set_memory_access_hook({});
        m_core->set_scanline_hook({});
        m_core->set_serial_hook({});
        m_core->set_rom_read_hook({});
    }

    // Recuperar el GIL antes de finalizar Python
    if (s_main_thread_state) {
        PyEval_RestoreThread(s_main_thread_state);
        s_main_thread_state = nullptr;
    }

    clear_frame_callbacks();
    clear_start_callbacks();
    clear_scanline_callbacks();
    clear_serial_callbacks();
    clear_watchpoints();
    Py_FinalizeEx();
    m_initialized = false;
    m_core = nullptr;
    m_pipeline = nullptr;
    m_is_paused = false;
    log("Intérprete de Python finalizado.");
}

void PluginManager::publish_frame(std::span<const uint32_t> fb_rgba, uint64_t frame_index) {
    auto core = lock_core();
    if (!m_initialized || fb_rgba.size() < 160 * 144) return;

    {
        std::lock_guard<std::mutex> lock(m_fb_mutex);
        const uint8_t* byte_ptr = reinterpret_cast<const uint8_t*>(fb_rgba.data());
        std::memcpy(m_framebuffer_back.data(), byte_ptr, 160 * 144 * 4);
        m_published_frame_index = frame_index;
        m_published_buttons = 0;
        if (m_pipeline) {
            for (uint8_t i = 0; i < 8; ++i) {
                if (m_pipeline->is_button_pressed(static_cast<tremu::core::Button>(i))) {
                    m_published_buttons |= static_cast<uint8_t>(1u << i);
                }
            }
        }
        m_new_frame_available = true;
    }
    m_frame_cv.notify_one();

    if (core && (frame_index % 2 == 0)) {
        push_rewind_snapshot(core->save_state());
    }
}

uint8_t* PluginManager::get_latest_framebuffer_ptr() noexcept {
    return m_framebuffer_work.data();
}

void PluginManager::get_framebuffer_snapshot(uint8_t* out_rgba_dest) {
    if (!out_rgba_dest) return;
    std::lock_guard<std::mutex> lock(m_fb_mutex);
    if (m_framebuffer_work.size() >= 160 * 144 * 4) {
        std::memcpy(out_rgba_dest, m_framebuffer_work.data(), 160 * 144 * 4);
    } else {
        std::memset(out_rgba_dest, 0, 160 * 144 * 4);
    }
}

void PluginManager::get_pixel_rgba(int x, int y, uint8_t out_rgba[4]) {
    if (!out_rgba) return;
    std::lock_guard<std::mutex> lock(m_fb_mutex);
    if (x >= 0 && x < 160 && y >= 0 && y < 144 && m_framebuffer_work.size() >= 160 * 144 * 4) {
        size_t idx = static_cast<size_t>(y * 160 + x) * 4;
        out_rgba[0] = m_framebuffer_work[idx];
        out_rgba[1] = m_framebuffer_work[idx + 1];
        out_rgba[2] = m_framebuffer_work[idx + 2];
        out_rgba[3] = m_framebuffer_work[idx + 3];
    } else {
        out_rgba[0] = out_rgba[1] = out_rgba[2] = out_rgba[3] = 0;
    }
}

void PluginManager::set_pixel_rgba(int x, int y, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    std::lock_guard<std::mutex> lock(m_fb_mutex);
    if (x >= 0 && x < 160 && y >= 0 && y < 144 && m_framebuffer_work.size() >= 160 * 144 * 4) {
        size_t idx = static_cast<size_t>(y * 160 + x) * 4;
        m_framebuffer_work[idx]     = r;
        m_framebuffer_work[idx + 1] = g;
        m_framebuffer_work[idx + 2] = b;
        m_framebuffer_work[idx + 3] = a;
    }
}

void PluginManager::drain_commands(tremu::core::IEmulatorCore& core, tremu::accessibility::AccessibilityPipeline& pipeline) {
    // Rebobinado en vivo si fue solicitado desde Python
    if (req_rewind_steps > 0) {
        int steps = req_rewind_steps.exchange(0);
        std::vector<uint8_t> state;
        for (int s = 0; s < steps; ++s) {
            if (!pop_rewind_snapshot(state)) break;
        }
        if (!state.empty()) {
            core.load_state(state);
        }
    }

    std::vector<ButtonCmd> btn_cmds;
    std::vector<MemoryWriteCmd> mem_cmds;
    std::vector<LatchCmd> latch_cmds;
    std::vector<AutoFireCmd> autofire_cmds;
    std::vector<DwellCmd> dwell_cmds;
    std::vector<CustomPaletteCmd> pal_cmds;
    bool release_all = false;

    {
        std::lock_guard<std::mutex> lock(m_cmd_mutex);
        btn_cmds.swap(m_button_queue);
        mem_cmds.swap(m_mem_queue);
        latch_cmds.swap(m_latch_queue);
        autofire_cmds.swap(m_autofire_queue);
        dwell_cmds.swap(m_dwell_queue);
        pal_cmds.swap(m_palette_queue);
        release_all = m_release_all_latches_queued;
        m_release_all_latches_queued = false;
    }

    for (const auto& cmd : btn_cmds) {
        pipeline.set_raw_input(cmd.button, cmd.pressed);
    }

    for (const auto& cmd : mem_cmds) {
        core.write_byte(cmd.address, cmd.value);
    }

    for (const auto& cmd : latch_cmds) {
        pipeline.get_config(cmd.button).latch_mode = cmd.enabled;
    }

    for (const auto& cmd : autofire_cmds) {
        auto& cfg = pipeline.get_config(cmd.button);
        cfg.auto_fire = cmd.enabled;
        cfg.auto_fire_rate_hz = cmd.rate_hz;
    }

    for (const auto& cmd : dwell_cmds) {
        pipeline.get_config(cmd.button).dwell_time_sec = cmd.duration;
    }

    if (release_all) {
        pipeline.release_all_latches();
    }

    for (const auto& pal : pal_cmds) {
        core.set_custom_palette(pal.c0, pal.c1, pal.c2, pal.c3);
    }

    {
        std::lock_guard<std::mutex> freeze_lock(m_freeze_mutex);
        for (const auto& [addr, val] : m_frozen_memory) {
            if (addr >= 0x8000) {
                core.write_byte(addr, val);
            }
        }
    }

    {
        std::lock_guard<std::mutex> cheat_lock(m_cheat_mutex);
        for (const auto& [name, cheat] : m_named_cheats) {
            if (cheat.enabled && !cheat.is_game_genie && cheat.address >= 0x8000) {
                if (cheat.compare >= 0) {
                    if (core.read_byte(cheat.address) == static_cast<uint8_t>(cheat.compare)) {
                        core.write_byte(cheat.address, cheat.value);
                    }
                } else {
                    core.write_byte(cheat.address, cheat.value);
                }
            }
        }
    }

    // TAS Playback y Grabación de Joypad
    {
        std::lock_guard<std::mutex> tas_lock(m_tas_mutex);
        if (!m_macro_playback_queue.empty()) {
            uint8_t mask = m_macro_playback_queue.front();
            m_macro_playback_queue.pop_front();
            pipeline.set_raw_input(tremu::core::Button::Right,  (mask & 0x01) != 0);
            pipeline.set_raw_input(tremu::core::Button::Left,   (mask & 0x02) != 0);
            pipeline.set_raw_input(tremu::core::Button::Up,     (mask & 0x04) != 0);
            pipeline.set_raw_input(tremu::core::Button::Down,   (mask & 0x08) != 0);
            pipeline.set_raw_input(tremu::core::Button::A,      (mask & 0x10) != 0);
            pipeline.set_raw_input(tremu::core::Button::B,      (mask & 0x20) != 0);
            pipeline.set_raw_input(tremu::core::Button::Select, (mask & 0x40) != 0);
            pipeline.set_raw_input(tremu::core::Button::Start,  (mask & 0x80) != 0);
        } else if (m_is_recording_inputs) {
            uint8_t mask = 0;
            if (pipeline.is_button_pressed(tremu::core::Button::Right))  mask |= 0x01;
            if (pipeline.is_button_pressed(tremu::core::Button::Left))   mask |= 0x02;
            if (pipeline.is_button_pressed(tremu::core::Button::Up))     mask |= 0x04;
            if (pipeline.is_button_pressed(tremu::core::Button::Down))   mask |= 0x08;
            if (pipeline.is_button_pressed(tremu::core::Button::A))      mask |= 0x10;
            if (pipeline.is_button_pressed(tremu::core::Button::B))      mask |= 0x20;
            if (pipeline.is_button_pressed(tremu::core::Button::Select)) mask |= 0x40;
            if (pipeline.is_button_pressed(tremu::core::Button::Start))  mask |= 0x80;
            m_recorded_inputs.push_back({ m_published_frame_index, mask });
        }
    }
}

void PluginManager::enqueue_button(tremu::core::Button btn, bool pressed) {
    std::lock_guard<std::mutex> lock(m_cmd_mutex);
    m_button_queue.push_back({ btn, pressed });
}

void PluginManager::enqueue_memory_write(uint16_t address, uint8_t value) {
    std::lock_guard<std::mutex> lock(m_cmd_mutex);
    m_mem_queue.push_back({ address, value });
}

void PluginManager::enqueue_latch(tremu::core::Button btn, bool enabled) {
    std::lock_guard<std::mutex> lock(m_cmd_mutex);
    m_latch_queue.push_back({ btn, enabled });
}

void PluginManager::enqueue_autofire(tremu::core::Button btn, bool enabled, float rate_hz) {
    std::lock_guard<std::mutex> lock(m_cmd_mutex);
    m_autofire_queue.push_back({ btn, enabled, rate_hz });
}

void PluginManager::enqueue_dwell(tremu::core::Button btn, float duration) {
    std::lock_guard<std::mutex> lock(m_cmd_mutex);
    m_dwell_queue.push_back({ btn, duration });
}

void PluginManager::enqueue_release_all_latches() {
    std::lock_guard<std::mutex> lock(m_cmd_mutex);
    m_release_all_latches_queued = true;
}

void PluginManager::enqueue_custom_palette(uint32_t c0, uint32_t c1, uint32_t c2, uint32_t c3) {
    std::lock_guard<std::mutex> lock(m_cmd_mutex);
    m_palette_queue.push_back({ c0, c1, c2, c3 });
}

uint32_t PluginManager::register_frame_callback(std::function<void()> callback, bool workshop) {
    if (!callback) return 0;
    std::lock_guard<std::mutex> lock(m_callback_mutex);
    uint32_t id = m_next_callback_id++;
    m_frame_callbacks.push_back(FrameCallbackEntry{ id, std::move(callback), 0, workshop });
    return id;
}

bool PluginManager::unregister_frame_callback(uint32_t token) {
    FrameCallbackEntry removed;
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(m_callback_mutex);
        auto it = std::find_if(m_frame_callbacks.begin(), m_frame_callbacks.end(),
                               [token](const FrameCallbackEntry& e) { return e.id == token; });
        if (it != m_frame_callbacks.end()) {
            removed = std::move(*it);
            m_frame_callbacks.erase(it);
            found = true;
        }
    }
    if (found && Py_IsInitialized()) {
        PyGILState_STATE gstate = PyGILState_Ensure();
        removed.fn = nullptr;
        PyGILState_Release(gstate);
    }
    return found;
}

void PluginManager::clear_frame_callbacks() {
    std::vector<FrameCallbackEntry> to_destroy;
    {
        std::lock_guard<std::mutex> lock(m_callback_mutex);
        // El taller retira sus suscripciones por token, al margen del script de la consola.
        for (auto& entry : m_frame_callbacks) {
            if (!entry.workshop || !m_worker_running) to_destroy.push_back(std::move(entry));
        }
        std::erase_if(m_frame_callbacks, [this](const auto& entry) { return !entry.workshop || !m_worker_running; });
    }
    if (!to_destroy.empty() && Py_IsInitialized()) {
        PyGILState_STATE gstate = PyGILState_Ensure();
        to_destroy.clear();
        PyGILState_Release(gstate);
    }
}

void PluginManager::set_on_frame_callback(std::function<void()> cb) {
    clear_frame_callbacks();
    if (cb) {
        register_frame_callback(std::move(cb));
    }
}

uint32_t PluginManager::register_start_callback(std::function<void()> callback) {
    if (!callback) return 0;
    std::lock_guard<std::mutex> lock(m_start_mutex);
    uint32_t id = m_next_callback_id++;
    m_start_callbacks.push_back(StartCallbackEntry{ id, std::move(callback) });
    return id;
}

bool PluginManager::unregister_start_callback(uint32_t token) {
    StartCallbackEntry removed;
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(m_start_mutex);
        auto it = std::find_if(m_start_callbacks.begin(), m_start_callbacks.end(),
                               [token](const StartCallbackEntry& e) { return e.id == token; });
        if (it != m_start_callbacks.end()) {
            removed = std::move(*it);
            m_start_callbacks.erase(it);
            found = true;
        }
    }
    if (found && Py_IsInitialized()) {
        PyGILState_STATE gstate = PyGILState_Ensure();
        removed.fn = nullptr;
        PyGILState_Release(gstate);
    }
    return found;
}

void PluginManager::clear_start_callbacks() {
    std::vector<StartCallbackEntry> to_destroy;
    {
        std::lock_guard<std::mutex> lock(m_start_mutex);
        to_destroy = std::move(m_start_callbacks);
        m_start_callbacks.clear();
    }
    if (!to_destroy.empty() && Py_IsInitialized()) {
        PyGILState_STATE gstate = PyGILState_Ensure();
        to_destroy.clear();
        PyGILState_Release(gstate);
    }
}

void PluginManager::trigger_start_callbacks() {
    nanobind::gil_scoped_acquire gil;
    std::vector<StartCallbackEntry> cbs;
    {
        std::lock_guard<std::mutex> lock(m_start_mutex);
        cbs = m_start_callbacks;
    }
    if (cbs.empty()) return;

    for (const auto& entry : cbs) {
        if (!entry.fn) continue;
        try {
            entry.fn();
        } catch (const std::exception& e) {
            log(std::string("Error en on_start callback (id=") + std::to_string(entry.id) + "): " + e.what());
            if (PyErr_Occurred()) PyErr_Clear();
        } catch (...) {
            log("Error no identificado en on_start callback (id=" + std::to_string(entry.id) + ")");
            if (PyErr_Occurred()) PyErr_Clear();
        }
    }
    cbs.clear();
}

void PluginManager::worker_loop() {
    auto last_frame_time = std::chrono::steady_clock::now();
    while (m_worker_running) {
        bool has_frame = false;
        {
            std::unique_lock<std::mutex> lock(m_fb_mutex);
            m_frame_cv.wait_for(lock, std::chrono::milliseconds(50), [this] {
                return !m_worker_running || m_new_frame_available;
            });
            if (!m_worker_running) break;

            if (m_new_frame_available) {
                std::memcpy(m_framebuffer_work.data(), m_framebuffer_back.data(), 160 * 144 * 4);
                frame_buttons = m_published_buttons;
                m_new_frame_available = false;
                has_frame = true;
            }
        }

        if (has_frame) {
            int target_fps = tremu::settings::SettingsManager::instance().plugins.worker_target_fps;
            if (target_fps > 0 && target_fps < 60) {
                auto now = std::chrono::steady_clock::now();
                auto diff_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now - last_frame_time).count();
                int min_interval_ms = 1000 / target_fps;
                if (diff_ms < min_interval_ms) {
                    continue;
                }
                last_frame_time = now;
            } else {
                last_frame_time = std::chrono::steady_clock::now();
            }

            {
                std::lock_guard<std::mutex> lock(m_callback_mutex);
                if (m_frame_callbacks.empty()) continue;
            }
            // Copiar una función que captura nb::callable también toca referencias de Python.
            PyGILState_STATE gstate = PyGILState_Ensure();
            std::vector<FrameCallbackEntry> callbacks_copy;
            {
                std::lock_guard<std::mutex> lock(m_callback_mutex);
                callbacks_copy = m_frame_callbacks;
            }

            if (!callbacks_copy.empty()) {
                for (auto& entry : callbacks_copy) {
                    if (!entry.fn) continue;
                    {
                        std::lock_guard lock(m_callback_mutex);
                        if (std::ranges::none_of(m_frame_callbacks, [&entry](const auto& live) {
                            return live.id == entry.id;
                        })) continue;
                    }
                    long long elapsed_ms = 0;
                    bool disable = false;
                    try {
                        auto t_start = std::chrono::steady_clock::now();
                        entry.fn();
                        elapsed_ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t_start).count();
                        if (elapsed_ms > 20) {
                            entry.overshoot_count++;
                            if (entry.overshoot_count % 10 == 1) {
                                log("Aviso: el callback on_frame (id=" + std::to_string(entry.id) + ") tardo " + std::to_string(elapsed_ms) + " ms (>20 ms de presupuesto).");
                            }
                            if (elapsed_ms >= 100 || entry.overshoot_count > 20) {
                                disable = true;
                            }
                        } else if (entry.overshoot_count > 0) {
                            entry.overshoot_count--;
                        }
                    } catch (const std::exception& e) {
                        log(std::string("Excepcion en on_frame callback (id=") + std::to_string(entry.id) + "): " + e.what());
                        if (PyErr_Occurred()) PyErr_Clear();
                        disable = true;
                    } catch (...) {
                        log("Excepcion no identificada en on_frame callback (id=" + std::to_string(entry.id) + ").");
                        if (PyErr_Occurred()) PyErr_Clear();
                        disable = true;
                    }

                    if (disable) {
                        log("Error: el callback on_frame (id=" + std::to_string(entry.id) + ") supero el presupuesto (" + std::to_string(elapsed_ms) + " ms) o fallo; desactivando para proteger la fluidez.");
                    }
                    std::lock_guard lock(m_callback_mutex);
                    const auto live = std::ranges::find(m_frame_callbacks, entry.id, &FrameCallbackEntry::id);
                    if (live == m_frame_callbacks.end()) continue;
                    if (disable) m_frame_callbacks.erase(live);
                    else live->overshoot_count = entry.overshoot_count;
                }

                callbacks_copy.clear();
            }
            PyGILState_Release(gstate);
        }
    }
}

bool PluginManager::run_script_file(const std::string& filepath) {
    if (!m_initialized) {
        log("Error: El intérprete de Python no está inicializado.");
        return false;
    }

    std::ifstream file(filepath);
    if (!file.is_open()) {
        log("Error al abrir script de Python: " + filepath);
        return false;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string code = buffer.str();

    log("Ejecutando script: " + filepath);

    bool started = run_code_string(code);
    if (started) {
        std::lock_guard<std::mutex> lock(m_script_mutex);
        m_active_script_name = filepath;
    }
    return started;
}

bool PluginManager::run_code_string(const std::string& python_code) {
    if (!m_initialized) return false;

    std::lock_guard<std::mutex> lock(m_script_mutex);
    if (m_script_thread.joinable()) {
        if (m_script_running) {
            log("El script anterior todavía se está deteniendo.");
            return false;
        }
        m_script_thread.join();
    }

    m_script_stop_requested = false;
    m_script_running = true;
    m_script_thread = std::thread([this, python_code]() {
        PyGILState_STATE gstate = PyGILState_Ensure();
        m_script_thread_id = PyThread_get_thread_ident();

        PyObject* execution_result = nullptr;
        if (!m_script_stop_requested) {
            PyObject* main_module = PyImport_AddModule("__main__");
            if (main_module != nullptr) {
                PyObject* globals = PyModule_GetDict(main_module);
                execution_result = PyRun_StringFlags(python_code.c_str(), Py_file_input, globals, globals, nullptr);
            }
        }

        if (execution_result != nullptr) {
            Py_DECREF(execution_result);
        }

        if (m_script_stop_requested) {
            PyErr_Clear();
            log("Script de Python cancelado.");
        } else if (execution_result == nullptr) {
            PyErr_Print();
            log("Error durante la ejecución del script de Python.");
        } else {
            log("Script ejecutado con éxito.");
        }

        m_script_thread_id = 0;
        PyGILState_Release(gstate);
        m_script_running = false;
    });

    return true;
}

bool PluginManager::run_code_string_sync(const std::string& python_code) {
    if (!m_initialized) return false;
    PyGILState_STATE gstate = PyGILState_Ensure();
    int result = PyRun_SimpleString(python_code.c_str());
    if (result != 0) {
        PyErr_Print();
        log("Error durante la ejecución síncrona del script de Python.");
    } else {
        log("Script síncrono ejecutado con éxito.");
    }
    PyGILState_Release(gstate);
    return result == 0;
}

bool PluginManager::run_script_file_sync(const std::string& filepath) {
    if (!m_initialized) return false;
    std::ifstream file(filepath);
    if (!file.is_open()) {
        log("Error al abrir script de Python: " + filepath);
        return false;
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    {
        std::lock_guard<std::mutex> lock(m_script_mutex);
        m_active_script_name = filepath;
    }
    log("Ejecutando script síncrono: " + filepath);
    return run_code_string_sync(buffer.str());
}

void PluginManager::stop_script() {
    if (!m_initialized) return;
    m_script_stop_requested = true;

    PyGILState_STATE gstate = PyGILState_Ensure();
    clear_frame_callbacks();
    clear_start_callbacks();
    clear_watchpoints();
    unsigned long script_thread_id = m_script_thread_id.load();
    if (script_thread_id != 0) {
        int affected = PyThreadState_SetAsyncExc(script_thread_id, PyExc_KeyboardInterrupt);
        if (affected > 1) {
            PyThreadState_SetAsyncExc(script_thread_id, nullptr);
            log("No se pudo cancelar el script de Python de forma segura.");
        }
    }
    PyGILState_Release(gstate);

    clear_framebuffer_override();
    tremu::settings::SettingsManager::instance().clear_vision_overlays();
    clear_scanline_callbacks();
    clear_serial_callbacks();
    m_overshoot_count = 0;
    {
        std::lock_guard<std::mutex> lock(m_script_mutex);
        m_active_script_name.clear();
    }
    log("Scripts de Python detenidos.");
}

void PluginManager::join_script_thread() {
    std::lock_guard<std::mutex> lock(m_script_mutex);
    if (m_script_thread.joinable() && m_script_thread.get_id() != std::this_thread::get_id()) {
        m_script_thread.join();
    }
}

std::string PluginManager::get_current_script() const {
    std::lock_guard<std::mutex> lock(m_script_mutex);
    return m_active_script_name;
}

void PluginManager::log(const std::string& message) {
    std::lock_guard<std::mutex> lock(m_log_mutex);
    m_logs.push_back(message);
    if (m_logs.size() > 300) {
        m_logs.erase(m_logs.begin());
    }
}

std::vector<std::string> PluginManager::get_logs() {
    std::lock_guard<std::mutex> lock(m_log_mutex);
    return m_logs;
}

void PluginManager::clear_logs() {
    std::lock_guard<std::mutex> lock(m_log_mutex);
    m_logs.clear();
}

void PluginManager::set_status_message(const std::string& msg) {
    std::lock_guard<std::mutex> lock(m_log_mutex);
    m_status_message = msg;
}

std::string PluginManager::get_status_message() {
    std::lock_guard<std::mutex> lock(m_log_mutex);
    std::string msg = m_status_message;
    m_status_message.clear();
    return msg;
}

namespace {
std::filesystem::path slot_path(const tremu::core::IEmulatorCore& core, int slot) {
    std::ostringstream identity;
    identity << std::hex << std::setw(16) << std::setfill('0') << tremu::core::fingerprint(core.get_rom_data());
#ifdef _WIN32
    const wchar_t* app_data = _wgetenv(L"LOCALAPPDATA");
    const auto base = app_data ? std::filesystem::path(app_data) : std::filesystem::current_path();
#else
    const char* app_data = std::getenv("XDG_DATA_HOME");
    const char* user_home = std::getenv("HOME");
    const auto base = app_data ? std::filesystem::path(app_data) :
        user_home ? std::filesystem::path(user_home) / ".local" / "share" : std::filesystem::current_path();
#endif
    const char* override_path = std::getenv("VISEMU_STATE_DIR");
    const auto directory = override_path ? tremu::core::utf8_path(override_path) : base / "VisEmu" / "states";
    return directory / identity.str() / (std::to_string(slot) + ".state");
}
}

bool PluginManager::save_state_slot(int slot) {
    auto core = lock_core();
    if (!core || !core->has_cartridge() || slot < 0 || slot >= 10) return false;
    const auto path = slot_path(*core.operator->(), slot);
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec) return false;
    const auto state = core->save_state();
    return !state.empty() && tremu::core::write_file_atomic(path, state);
}

bool PluginManager::load_state_slot(int slot) {
    auto core = lock_core();
    if (!core || !core->has_cartridge() || slot < 0 || slot >= 10) return false;
    std::vector<uint8_t> bytes;
    return tremu::core::read_file(slot_path(*core.operator->(), slot), bytes, 1024 * 1024) && core->load_state(bytes);
}

bool PluginManager::save_state_to_file(const std::string& path) {
    auto core = lock_core();
    if (!core) return false;
    const auto state = core->save_state();
    return !state.empty() && tremu::core::write_file_atomic(tremu::core::utf8_path(path), state);
}

bool PluginManager::load_state_from_file(const std::string& path) {
    auto core = lock_core();
    if (!core) return false;
    std::vector<uint8_t> bytes;
    return tremu::core::read_file(tremu::core::utf8_path(path), bytes, 1024 * 1024) && core->load_state(bytes);
}

void PluginManager::freeze_memory(uint16_t address, uint8_t value) {
    if (address < 0x8000) {
        log("Aviso: freeze_memory ignorado para direccion ROM ($" + std::to_string(address) + "). Game Genie debe usarse para parchear ROM.");
        return;
    }
    std::lock_guard<std::mutex> lock(m_freeze_mutex);
    m_frozen_memory.erase(
        std::remove_if(m_frozen_memory.begin(), m_frozen_memory.end(),
            [address](const auto& pair) { return pair.first == address; }),
        m_frozen_memory.end());
    m_frozen_memory.push_back({ address, value });
}

void PluginManager::unfreeze_memory(uint16_t address) {
    std::lock_guard<std::mutex> lock(m_freeze_mutex);
    m_frozen_memory.erase(
        std::remove_if(m_frozen_memory.begin(), m_frozen_memory.end(),
            [address](const auto& pair) { return pair.first == address; }),
        m_frozen_memory.end());
}

void PluginManager::clear_frozen_memory() {
    std::lock_guard<std::mutex> lock(m_freeze_mutex);
    m_frozen_memory.clear();
}

std::vector<std::pair<uint16_t, uint8_t>> PluginManager::get_frozen_memory() {
    std::lock_guard<std::mutex> lock(m_freeze_mutex);
    return m_frozen_memory;
}

void PluginManager::add_freeze_cheat(const std::string& name, uint16_t address, uint8_t value) {
    if (address < 0x8000) {
        log("Aviso: add_freeze_cheat ignorado para direccion ROM ($" + std::to_string(address) + "). Game Genie debe usarse para parchear ROM.");
        return;
    }
    std::lock_guard<std::mutex> lock(m_cheat_mutex);
    m_named_cheats[name] = CheatEntry{
        .name = name,
        .address = address,
        .value = value,
        .compare = -1,
        .is_game_genie = false,
        .enabled = true
    };
    freeze_memory(address, value);
}

bool PluginManager::add_game_genie_cheat(const std::string& name, const std::string& code, uint16_t& out_addr, uint8_t& out_val, int& out_cmp) {
    std::string clean;
    clean.reserve(code.size());
    for (char c : code) {
        if (c == '-' || c == ' ' || c == '\t' || c == ':') continue;
        clean.push_back(static_cast<char>(::toupper(static_cast<unsigned char>(c))));
    }

    if (clean.size() != 6 && clean.size() != 9) return false;

    auto hex_val = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };

    for (char c : clean) {
        if (hex_val(c) < 0) return false;
    }

    uint8_t value = static_cast<uint8_t>((hex_val(clean[0]) << 4) | hex_val(clean[1]));
    uint16_t addr = static_cast<uint16_t>(
        (hex_val(clean[5]) << 12) |
        (hex_val(clean[2]) << 8) |
        (hex_val(clean[3]) << 4) |
        hex_val(clean[4])
    );
    addr ^= 0xF000;

    // Game Genie solo intercepta lecturas en el espacio de ROM ($0000-$7FFF)
    if (addr >= 0x8000) return false;

    int cmp = -1;
    if (clean.size() == 9) {
        int raw_cmp = (hex_val(clean[6]) << 4) | hex_val(clean[8]);
        cmp = ((raw_cmp >> 2) | ((raw_cmp & 0x03) << 6)) ^ 0xBA;
    }

    out_addr = addr;
    out_val = value;
    out_cmp = cmp;

    {
        std::lock_guard<std::mutex> lock(m_cheat_mutex);
        m_named_cheats[name] = CheatEntry{
            .name = name,
            .address = addr,
            .value = value,
            .compare = cmp,
            .is_game_genie = true,
            .enabled = true
        };
    }
    sync_rom_patches_to_core();
    return true;
}

bool PluginManager::disable_cheat(const std::string& name) {
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(m_cheat_mutex);
        auto it = m_named_cheats.find(name);
        if (it != m_named_cheats.end()) {
            it->second.enabled = false;
            unfreeze_memory(it->second.address);
            m_named_cheats.erase(it);
            found = true;
        }
    }
    if (found) {
        sync_rom_patches_to_core();
    }
    return found;
}

bool PluginManager::enable_cheat(const std::string& name) {
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(m_cheat_mutex);
        auto it = m_named_cheats.find(name);
        if (it != m_named_cheats.end()) {
            it->second.enabled = true;
            found = true;
        }
    }
    if (found) {
        sync_rom_patches_to_core();
    }
    return found;
}

void PluginManager::clear_named_cheats() {
    {
        std::lock_guard<std::mutex> lock(m_cheat_mutex);
        m_named_cheats.clear();
        clear_frozen_memory();
    }
    sync_rom_patches_to_core();
}

void PluginManager::sync_rom_patches_to_core() {
    auto core = lock_core();
    if (!core) return;
    std::vector<tremu::core::IEmulatorCore::RomPatch> patches;
    {
        std::lock_guard<std::mutex> lock(m_cheat_mutex);
        patches.reserve(m_named_cheats.size());
        for (const auto& [name, cheat] : m_named_cheats) {
            if (cheat.enabled && cheat.is_game_genie) {
                patches.push_back({
                    .address = cheat.address,
                    .value = cheat.value,
                    .compare = static_cast<int16_t>(cheat.compare)
                });
            }
        }
    }
    core->set_rom_patches(patches);
}

std::vector<CheatEntry> PluginManager::get_all_cheats() {
    std::lock_guard<std::mutex> lock(m_cheat_mutex);
    std::vector<CheatEntry> res;
    res.reserve(m_named_cheats.size());
    for (const auto& [_, cheat] : m_named_cheats) {
        res.push_back(cheat);
    }
    return res;
}

std::vector<uint16_t> PluginManager::search_memory(uint8_t value) {
    auto core = lock_core();
    std::vector<uint16_t> matches;
    if (!core) return matches;
    for (uint32_t addr = 0xC000; addr <= 0xDFFF; ++addr) {
        if (core->read_byte(static_cast<uint16_t>(addr)) == value) {
            matches.push_back(static_cast<uint16_t>(addr));
        }
    }
    for (uint32_t addr = 0xFF80; addr <= 0xFFFE; ++addr) {
        if (core->read_byte(static_cast<uint16_t>(addr)) == value) {
            matches.push_back(static_cast<uint16_t>(addr));
        }
    }
    return matches;
}

bool PluginManager::save_screenshot_bmp(const std::string& filepath) {
    std::vector<uint8_t> fb_copy;
    {
        std::lock_guard<std::mutex> lock(m_fb_mutex);
        if (m_framebuffer_work.empty()) return false;
        fb_copy = m_framebuffer_work;
    }

    constexpr int width = 160;
    constexpr int height = 144;
    uint8_t header[54] = {
        'B', 'M',
        0, 0, 0, 0,
        0, 0, 0, 0,
        54, 0, 0, 0,
        40, 0, 0, 0,
        static_cast<uint8_t>(width & 0xFF), static_cast<uint8_t>((width >> 8) & 0xFF), 0, 0,
        static_cast<uint8_t>(height & 0xFF), static_cast<uint8_t>((height >> 8) & 0xFF), 0, 0,
        1, 0,
        24, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0
    };

    int row_stride = (width * 3 + 3) & (~3);
    uint32_t file_size = 54 + row_stride * height;
    header[2] = static_cast<uint8_t>(file_size & 0xFF);
    header[3] = static_cast<uint8_t>((file_size >> 8) & 0xFF);
    header[4] = static_cast<uint8_t>((file_size >> 16) & 0xFF);
    header[5] = static_cast<uint8_t>((file_size >> 24) & 0xFF);

    std::ofstream out(filepath, std::ios::binary);
    if (!out) return false;

    out.write(reinterpret_cast<const char*>(header), 54);

    std::vector<uint8_t> row_buf(row_stride, 0);
    for (int y = height - 1; y >= 0; --y) {
        for (int x = 0; x < width; ++x) {
            int src_idx = (y * width + x) * 4;
            uint8_t r = fb_copy[src_idx];
            uint8_t g = fb_copy[src_idx + 1];
            uint8_t b = fb_copy[src_idx + 2];
            row_buf[x * 3 + 0] = b;
            row_buf[x * 3 + 1] = g;
            row_buf[x * 3 + 2] = r;
        }
        out.write(reinterpret_cast<const char*>(row_buf.data()), row_stride);
    }
    return true;
}

std::vector<uint8_t> PluginManager::get_tile_pixels(int tile_id) {
    auto core = lock_core();
    std::vector<uint8_t> pixels(64, 0);
    if (!core || tile_id < 0 || tile_id >= 384) return pixels;
    auto vram = core->get_vram();
    if (vram.size() < 0x1800) return pixels;

    size_t base = static_cast<size_t>(tile_id) * 16;
    if (base + 16 > vram.size()) return pixels;

    for (int y = 0; y < 8; ++y) {
        uint8_t b1 = vram[base + y * 2];
        uint8_t b2 = vram[base + y * 2 + 1];
        for (int x = 0; x < 8; ++x) {
            uint8_t c = ((b1 >> (7 - x)) & 1) | (((b2 >> (7 - x)) & 1) << 1);
            pixels[y * 8 + x] = c;
        }
    }
    return pixels;
}

std::vector<uint8_t> PluginManager::get_tile_data(int tile_id) {
    auto core = lock_core();
    std::vector<uint8_t> data(16, 0);
    if (!core || tile_id < 0 || tile_id >= 384) return data;
    auto vram = core->get_vram();
    if (vram.size() < 0x1800) return data;

    size_t base = static_cast<size_t>(tile_id) * 16;
    if (base + 16 > vram.size()) return data;

    std::copy_n(vram.data() + base, 16, data.begin());
    return data;
}

std::vector<uint8_t> PluginManager::get_bg_map(int map_index) {
    auto core = lock_core();
    std::vector<uint8_t> map(32 * 32, 0);
    if (!core) return map;
    auto vram = core->get_vram();
    size_t offset = (map_index == 0) ? 0x1800 : 0x1C00;
    if (offset + 1024 <= vram.size()) {
        std::copy_n(vram.data() + offset, 1024, map.begin());
    }
    return map;
}

void PluginManager::set_oam_sprite(size_t index, uint8_t y, uint8_t x, uint8_t tile, uint8_t flags) {
    auto core = lock_core();
    if (!core || index >= 40) return;
    uint16_t base = 0xFE00 + static_cast<uint16_t>(index * 4);
    core->write_byte(base + 0, y);
    core->write_byte(base + 1, x);
    core->write_byte(base + 2, tile);
    core->write_byte(base + 3, flags);
    enqueue_memory_write(base + 0, y);
    enqueue_memory_write(base + 1, x);
    enqueue_memory_write(base + 2, tile);
    enqueue_memory_write(base + 3, flags);
}

void PluginManager::set_bg_tile(int map_index, int x, int y, uint8_t tile_id) {
    auto core = lock_core();
    if (!core || x < 0 || x >= 32 || y < 0 || y >= 32) return;
    uint16_t base = (map_index == 1) ? 0x9C00 : 0x9800;
    uint16_t addr = base + static_cast<uint16_t>(y * 32 + x);
    core->write_byte(addr, tile_id);
    enqueue_memory_write(addr, tile_id);
}

void PluginManager::set_vram_tile(int tile_id, const std::vector<uint8_t>& tile_bytes) {
    auto core = lock_core();
    if (!core || tile_id < 0 || tile_id >= 384 || tile_bytes.size() != 16) return;
    uint16_t base = static_cast<uint16_t>(0x8000 + tile_id * 16);
    for (size_t i = 0; i < 16; ++i) {
        uint16_t addr = static_cast<uint16_t>(base + i);
        core->write_byte(addr, tile_bytes[i]);
        enqueue_memory_write(addr, tile_bytes[i]);
    }
}

void PluginManager::enqueue_beep(float frequency, float duration, float volume, const std::string& waveform) {
    if (!std::isfinite(frequency) || !std::isfinite(duration) || frequency <= 0.0f || duration <= 0.0f) return;
    const size_t num_samples = static_cast<size_t>(48000.0f * std::min(duration, 5.0f));
    if (!num_samples) return;
    volume = std::clamp(volume, 0.0f, 1.0f);

    std::vector<float> samples(num_samples * 2);
    float phase = 0.0f;
    float phase_inc = frequency / 48000.0f;

    for (size_t i = 0; i < num_samples; ++i) {
        float sample = 0.0f;
        if (waveform == "square") {
            sample = (phase < 0.5f) ? 1.0f : -1.0f;
        } else if (waveform == "triangle") {
            sample = (phase < 0.5f) ? (4.0f * phase - 1.0f) : (3.0f - 4.0f * phase);
        } else if (waveform == "sawtooth") {
            sample = 2.0f * phase - 1.0f;
        } else if (waveform == "noise") {
            sample = ((static_cast<float>(rand()) / static_cast<float>(RAND_MAX)) * 2.0f) - 1.0f;
        } else {
            sample = std::sin(phase * 2.0f * 3.1415926535f);
        }
        float env = 1.0f;
        float progress = static_cast<float>(i) / static_cast<float>(num_samples);
        if (progress > 0.85f) {
            env = (1.0f - progress) / 0.15f;
        }
        sample *= volume * env;

        samples[i * 2 + 0] = sample;
        samples[i * 2 + 1] = sample;

        phase += phase_inc;
        if (phase >= 1.0f) phase -= 1.0f;
    }

    std::lock_guard<std::mutex> lock(m_audio_mutex);
    // An assistive cue should not wait behind repeated sounds from old frames.
    if (m_injected_audio_queue.size() > 48000) m_injected_audio_queue.clear();
    m_injected_audio_queue.insert(m_injected_audio_queue.end(), samples.begin(), samples.end());
}

void PluginManager::enqueue_audio_samples(const std::vector<float>& samples) {
    std::lock_guard<std::mutex> lock(m_audio_mutex);
    if (m_injected_audio_queue.size() > 48000 * 4) {
        m_injected_audio_queue.clear();
    }
    m_injected_audio_queue.insert(m_injected_audio_queue.end(), samples.begin(), samples.end());
}

void PluginManager::mix_injected_audio(std::span<float> buffer) {
    std::lock_guard<std::mutex> lock(m_audio_mutex);
    if (m_injected_audio_queue.empty() || buffer.empty()) return;

    size_t to_mix = std::min(buffer.size(), m_injected_audio_queue.size());
    for (size_t i = 0; i < to_mix; ++i) {
        float mixed = buffer[i] + m_injected_audio_queue[i];
        buffer[i] = std::clamp(mixed, -1.0f, 1.0f);
    }
    m_injected_audio_queue.erase(m_injected_audio_queue.begin(), m_injected_audio_queue.begin() + to_mix);
}

bool PluginManager::is_button_down(tremu::core::Button btn) {
    if (m_pipeline) {
        return m_pipeline->is_button_pressed(btn);
    }
    return false;
}

bool PluginManager::button_pressed(tremu::core::Button button) const noexcept {
    if (frame_buttons >= 0) return (frame_buttons & (1 << static_cast<int>(button))) != 0;
    return m_pipeline && m_pipeline->is_button_pressed(button);
}

std::vector<bool> PluginManager::get_all_button_states() {
    std::vector<bool> states(8, false);
    if (m_pipeline) {
        for (int i = 0; i < 8; ++i) {
            states[i] = button_pressed(static_cast<tremu::core::Button>(i));
        }
    }
    return states;
}

void PluginManager::set_framebuffer_override(const uint8_t* rgba_data, size_t size) {
    if (!rgba_data || size < 160 * 144 * 4) return;
    std::lock_guard<std::mutex> lock(m_custom_fb_mutex);
    if (m_custom_fb.size() != 160 * 144) {
        m_custom_fb.resize(160 * 144);
    }
    std::memcpy(m_custom_fb.data(), rgba_data, m_custom_fb.size() * sizeof(uint32_t));
    m_has_custom_fb = true;
}

void PluginManager::clear_framebuffer_override() {
    std::lock_guard<std::mutex> lock(m_custom_fb_mutex);
    m_has_custom_fb = false;
}

bool PluginManager::copy_custom_framebuffer(std::vector<uint32_t>& out_fb) {
    if (!m_has_custom_fb) return false;
    std::lock_guard<std::mutex> lock(m_custom_fb_mutex);
    if (!m_has_custom_fb) return false;
    if (out_fb.size() != 160 * 144) out_fb.resize(160 * 144);
    std::copy(m_custom_fb.begin(), m_custom_fb.end(), out_fb.begin());
    return true;
}

void PluginManager::enqueue_toast(const std::string& message, const std::string& title, const std::string& icon, float duration, uint32_t color) {
    std::lock_guard<std::mutex> lock(m_toast_mutex);
    m_toasts.push_back({ message, title, icon, duration, color });
}

std::vector<PluginManager::ToastMsg> PluginManager::drain_toasts() {
    std::lock_guard<std::mutex> lock(m_toast_mutex);
    std::vector<ToastMsg> res = std::move(m_toasts);
    m_toasts.clear();
    return res;
}

void PluginManager::set_window_title(const std::string& title) {
    std::lock_guard<std::mutex> lock(m_title_mutex);
    m_req_window_title = title;
}

std::string PluginManager::drain_window_title() {
    std::lock_guard<std::mutex> lock(m_title_mutex);
    std::string res = std::move(m_req_window_title);
    m_req_window_title.clear();
    return res;
}

std::vector<uint8_t> PluginManager::get_memory_dump() {
    auto core = lock_core();
    std::vector<uint8_t> dump(65536, 0xFF);
    if (!core) return dump;
    for (uint32_t addr = 0; addr < 65536; ++addr) {
        dump[addr] = core->read_byte(static_cast<uint16_t>(addr));
    }
    return dump;
}

std::vector<uint8_t> PluginManager::save_state_bytes() {
    auto core = lock_core();
    if (!core) return {};
    return core->save_state();
}

bool PluginManager::load_state_bytes(std::span<const uint8_t> bytes) {
    auto core = lock_core();
    if (!core || bytes.empty()) return false;
    return core->load_state(bytes);
}


// Overlay primitives

// Memory Diffing / Cheat Search Engine
void PluginManager::take_memory_snapshot() {
    std::lock_guard<std::mutex> lock(m_mem_diff_mutex);
    m_memory_baseline = get_memory_dump();
}

std::vector<uint16_t> PluginManager::memory_diff(const std::string& op, int value, int delta) {
    std::string lower_op = op;
    std::transform(lower_op.begin(), lower_op.end(), lower_op.begin(), [](unsigned char c) { return (char)::tolower(c); });
    bool valid_op = (lower_op == "==" || lower_op == "equal" || lower_op == "eq" ||
                     lower_op == "!=" || lower_op == "notequal" || lower_op == "ne" ||
                     lower_op == ">" || lower_op == "greater" || lower_op == "gt" ||
                     lower_op == "<" || lower_op == "less" || lower_op == "lt" ||
                     lower_op == "+=" || lower_op == "inc" ||
                     lower_op == "-=" || lower_op == "dec" ||
                     lower_op == "val" || lower_op == "exact");
    if (!valid_op) {
        throw std::invalid_argument("Operador de busqueda diferencial desconocido: '" + op + "'. Opciones validas: '==', '!=', '>', '<', '+=', '-=', 'val'");
    }

    std::lock_guard<std::mutex> lock(m_mem_diff_mutex);
    std::vector<uint16_t> matches;
    if (!m_core) return matches;
    auto current = get_memory_dump();
    if (m_memory_baseline.size() != 65536) {
        m_memory_baseline = current;
    }

    auto check_addr = [&](uint16_t addr) {
        uint8_t curr = current[addr];
        uint8_t base = m_memory_baseline[addr];
        bool match = false;
        if (lower_op == "==" || lower_op == "equal" || lower_op == "eq") {
            match = (curr == base);
        } else if (lower_op == "!=" || lower_op == "notequal" || lower_op == "ne") {
            match = (curr != base);
        } else if (lower_op == ">" || lower_op == "greater" || lower_op == "gt") {
            match = (curr > base);
        } else if (lower_op == "<" || lower_op == "less" || lower_op == "lt") {
            match = (curr < base);
        } else if (lower_op == "+=" || lower_op == "inc") {
            match = (curr == static_cast<uint8_t>(base + delta));
        } else if (lower_op == "-=" || lower_op == "dec") {
            match = (curr == static_cast<uint8_t>(base - delta));
        } else if (lower_op == "val" || lower_op == "exact") {
            match = (curr == static_cast<uint8_t>(value));
        }
        if (match) matches.push_back(addr);
    };

    for (uint32_t a = 0xC000; a <= 0xDFFF; ++a) check_addr(static_cast<uint16_t>(a));
    for (uint32_t a = 0xFF80; a <= 0xFFFE; ++a) check_addr(static_cast<uint16_t>(a));
    return matches;
}

// Input TAS Recording and Macro Playback
void PluginManager::start_input_recording() {
    std::lock_guard<std::mutex> lock(m_tas_mutex);
    m_is_recording_inputs = true;
    m_recorded_inputs.clear();
}

std::vector<RecordedFrameInput> PluginManager::stop_input_recording() {
    std::lock_guard<std::mutex> lock(m_tas_mutex);
    m_is_recording_inputs = false;
    return m_recorded_inputs;
}

bool PluginManager::is_recording_inputs() const noexcept {
    return m_is_recording_inputs;
}

void PluginManager::queue_input_macro(const std::vector<uint8_t>& macro_masks) {
    std::lock_guard<std::mutex> lock(m_tas_mutex);
    m_macro_playback_queue.insert(m_macro_playback_queue.end(), macro_masks.begin(), macro_masks.end());
}

// Watchpoints
void PluginManager::add_watchpoint(uint16_t addr, bool on_read, bool on_write, std::function<void(uint16_t, bool, uint8_t, uint16_t)> callback) {
    std::lock_guard<std::mutex> lock(m_wp_mutex);
    m_watchpoints[addr] = Watchpoint{ addr, on_read, on_write, std::move(callback), 0 };
    m_has_watchpoints.store(true, std::memory_order_release);
}

void PluginManager::remove_watchpoint(uint16_t addr) {
    std::lock_guard<std::mutex> lock(m_wp_mutex);
    m_watchpoints.erase(addr);
    m_has_watchpoints.store(!m_watchpoints.empty(), std::memory_order_release);
}

void PluginManager::clear_watchpoints() {
    std::lock_guard<std::mutex> lock(m_wp_mutex);
    m_watchpoints.clear();
    m_watchpoint_hits.clear();
    m_has_watchpoints.store(false, std::memory_order_release);
}

std::vector<WatchpointHit> PluginManager::get_watchpoint_hits() {
    std::lock_guard<std::mutex> lock(m_wp_mutex);
    auto hits = m_watchpoint_hits;
    m_watchpoint_hits.clear();
    return hits;
}

void PluginManager::record_watchpoint_hit(uint16_t addr, bool is_write, uint8_t val, uint16_t pc) {
    std::lock_guard<std::mutex> lock(m_wp_mutex);
    if (m_watchpoint_hits.size() >= 1000) m_watchpoint_hits.erase(m_watchpoint_hits.begin());
    m_watchpoint_hits.push_back(WatchpointHit{ addr, is_write, val, pc });
}

void PluginManager::on_memory_access(uint16_t addr, uint8_t val, bool is_write) {
    // Fast-path: sin watchpoints activos, retornar de inmediato sin bloquear ningún mutex
    if (!m_has_watchpoints.load(std::memory_order_relaxed)) {
        return;
    }

    // Una lectura desde el propio observador no debe volver a invocar Python.
    static thread_local bool dispatching = false;
    if (dispatching) return;
    {
        std::lock_guard lock(m_wp_mutex);
        if (!m_watchpoints.contains(addr)) return;
    }
    nanobind::gil_scoped_acquire gil;
    std::function<void(uint16_t, bool, uint8_t, uint16_t)> cb = nullptr;
    bool triggered = false;
    uint16_t pc = 0;
    int cur_overshoots = 0;

    {
        std::lock_guard<std::mutex> lock(m_wp_mutex);
        auto it = m_watchpoints.find(addr);
        if (it != m_watchpoints.end()) {
            if ((is_write && it->second.on_write) || (!is_write && it->second.on_read)) {
                triggered = true;
                cb = it->second.callback;
                cur_overshoots = it->second.overshoot_count;
            }
        }
    }

    if (triggered) {
        auto core = lock_core();
        if (core) {
            pc = core->get_cpu_registers().pc;
        }
        record_watchpoint_hit(addr, is_write, val, pc);

        if (cb) {
            dispatching = true;
            bool disable_callback = false;
            long long elapsed_us = 0;
            try {
                auto t_start = std::chrono::steady_clock::now();
                cb(addr, is_write, val, pc);
                elapsed_us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t_start).count();

                // Presupuesto: 500 us. Superar 5000 us (5 ms) o 10 excesos consecutivos dispara el watchdog
                if (elapsed_us > 500) {
                    cur_overshoots++;
                    if (elapsed_us >= 5000 || cur_overshoots >= 10) {
                        disable_callback = true;
                    }
                } else if (cur_overshoots > 0) {
                    cur_overshoots--;
                }
            } catch (const std::exception& e) {
                log_callback_exception("watchpoint", e.what());
                disable_callback = true;
            } catch (...) {
                log_callback_exception("watchpoint");
                disable_callback = true;
            }

            dispatching = false;
            {
                std::lock_guard<std::mutex> lock(m_wp_mutex);
                auto it = m_watchpoints.find(addr);
                if (it != m_watchpoints.end()) {
                    if (disable_callback) {
                        char addr_buf[16];
                        std::snprintf(addr_buf, sizeof(addr_buf), "0x%04X", addr);
                        log(std::string("Error: callback de watchpoint en ") + addr_buf +
                            " superó el presupuesto (" + std::to_string(elapsed_us) +
                            " us) o lanzó excepción; desactivando para proteger el emulador.");
                        it->second.callback = nullptr;
                    } else {
                        it->second.overshoot_count = cur_overshoots;
                    }
                }
            }
        }
    }
}

uint32_t PluginManager::register_scanline_callback(uint8_t line, std::function<void(uint8_t)> callback) {
    if (!callback) return 0;
    std::lock_guard<std::mutex> lock(m_scanline_mutex);
    uint32_t id = m_next_callback_id++;
    m_scanline_callbacks[line].push_back(ScanlineCallbackEntry{ id, std::move(callback), 0 });
    m_has_scanline_callbacks.store(true, std::memory_order_release);
    return id;
}

bool PluginManager::unregister_scanline_callback(uint32_t token) {
    std::vector<ScanlineCallbackEntry> removed;
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(m_scanline_mutex);
        for (auto it = m_scanline_callbacks.begin(); it != m_scanline_callbacks.end(); ) {
            for (auto cb_it = it->second.begin(); cb_it != it->second.end(); ) {
                if (cb_it->id == token) {
                    removed.push_back(std::move(*cb_it));
                    cb_it = it->second.erase(cb_it);
                    found = true;
                } else {
                    ++cb_it;
                }
            }
            if (it->second.empty()) {
                it = m_scanline_callbacks.erase(it);
            } else {
                ++it;
            }
        }
        bool still_has = !m_scanline_callbacks.empty();
        m_has_scanline_callbacks.store(still_has, std::memory_order_release);
    }
    if (found && Py_IsInitialized()) {
        PyGILState_STATE gstate = PyGILState_Ensure();
        removed.clear();
        PyGILState_Release(gstate);
    }
    return found;
}

void PluginManager::clear_scanline_callbacks() {
    std::unordered_map<uint8_t, std::vector<ScanlineCallbackEntry>> to_destroy;
    {
        std::lock_guard<std::mutex> lock(m_scanline_mutex);
        to_destroy = std::move(m_scanline_callbacks);
        m_scanline_callbacks.clear();
        m_has_scanline_callbacks.store(false, std::memory_order_release);
    }
    if (!to_destroy.empty() && Py_IsInitialized()) {
        PyGILState_STATE gstate = PyGILState_Ensure();
        to_destroy.clear();
        PyGILState_Release(gstate);
    }
}

void PluginManager::on_scanline(uint8_t line) {
    if (!m_has_scanline_callbacks.load(std::memory_order_relaxed)) {
        return;
    }

    {
        std::lock_guard lock(m_scanline_mutex);
        if (!m_scanline_callbacks.contains(line)) return;
    }
    nanobind::gil_scoped_acquire gil;
    std::vector<ScanlineCallbackEntry> cbs;
    {
        std::lock_guard<std::mutex> lock(m_scanline_mutex);
        auto it = m_scanline_callbacks.find(line);
        if (it != m_scanline_callbacks.end()) {
            cbs = it->second;
        }
    }

    if (!cbs.empty()) {
        std::vector<uint32_t> disabled_ids;
        std::vector<int> overshoots;
        overshoots.reserve(cbs.size());
        for (auto& entry : cbs) {
            if (!entry.fn) {
                overshoots.push_back(entry.overshoot_count);
                continue;
            }
            long long elapsed_us = 0;
            bool disable = false;
            try {
                auto t_start = std::chrono::steady_clock::now();
                entry.fn(line);
                elapsed_us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t_start).count();

                // Presupuesto de scanline: 500 us (duración real de un scanline GB: ~108.7 us)
                if (elapsed_us > 500) {
                    entry.overshoot_count++;
                    if (elapsed_us >= 5000 || entry.overshoot_count >= 10) {
                        disable = true;
                    }
                } else if (entry.overshoot_count > 0) {
                    entry.overshoot_count--;
                }
            } catch (const std::exception& e) {
                log_callback_exception("scanline", e.what());
                disable = true;
            } catch (...) {
                log_callback_exception("scanline");
                disable = true;
            }

            if (disable) {
                log("Error: callback de scanline " + std::to_string(line) +
                    " superó el presupuesto (" + std::to_string(elapsed_us) +
                    " us) o lanzó excepción; desactivando para proteger el emulador.");
                disabled_ids.push_back(entry.id);
            }
            overshoots.push_back(entry.overshoot_count);
        }
        cbs.clear();

        {
            std::lock_guard<std::mutex> lock(m_scanline_mutex);
            auto it = m_scanline_callbacks.find(line);
            if (it != m_scanline_callbacks.end()) {
                if (!disabled_ids.empty()) {
                    for (uint32_t dead_id : disabled_ids) {
                        std::erase_if(it->second, [dead_id](const ScanlineCallbackEntry& e) { return e.id == dead_id; });
                    }
                    if (it->second.empty()) {
                        m_scanline_callbacks.erase(it);
                    }
                    bool still_has = false;
                    for (const auto& [k, v] : m_scanline_callbacks) {
                        if (!v.empty()) { still_has = true; break; }
                    }
                    m_has_scanline_callbacks.store(still_has, std::memory_order_release);
                } else {
                    for (size_t i = 0; i < overshoots.size() && i < it->second.size(); ++i) {
                        it->second[i].overshoot_count = overshoots[i];
                    }
                }
            }
        }
    }
}

void PluginManager::send_serial_byte(uint8_t byte) {
    auto core = lock_core();
    if (core) {
        core->send_serial_byte(byte);
    }
}

uint32_t PluginManager::register_serial_callback(std::function<void(uint8_t)> callback) {
    if (!callback) return 0;
    std::lock_guard<std::mutex> lock(m_serial_mutex);
    uint32_t id = m_next_callback_id++;
    m_serial_callbacks.push_back(SerialCallbackEntry{ id, std::move(callback), 0 });
    m_has_serial_callbacks.store(true, std::memory_order_release);
    return id;
}

bool PluginManager::unregister_serial_callback(uint32_t token) {
    SerialCallbackEntry removed;
    bool found = false;
    {
        std::lock_guard<std::mutex> lock(m_serial_mutex);
        auto it = std::find_if(m_serial_callbacks.begin(), m_serial_callbacks.end(),
                               [token](const SerialCallbackEntry& e) { return e.id == token; });
        if (it != m_serial_callbacks.end()) {
            removed = std::move(*it);
            m_serial_callbacks.erase(it);
            found = true;
        }
        m_has_serial_callbacks.store(!m_serial_callbacks.empty(), std::memory_order_release);
    }
    if (found && Py_IsInitialized()) {
        PyGILState_STATE gstate = PyGILState_Ensure();
        removed.fn = nullptr;
        PyGILState_Release(gstate);
    }
    return found;
}

void PluginManager::clear_serial_callbacks() {
    std::vector<SerialCallbackEntry> to_destroy;
    {
        std::lock_guard<std::mutex> lock(m_serial_mutex);
        to_destroy = std::move(m_serial_callbacks);
        m_serial_callbacks.clear();
        m_has_serial_callbacks.store(false, std::memory_order_release);
    }
    if (!to_destroy.empty() && Py_IsInitialized()) {
        PyGILState_STATE gstate = PyGILState_Ensure();
        to_destroy.clear();
        PyGILState_Release(gstate);
    }
}

void PluginManager::on_serial_output(uint8_t byte) {
    if (!m_has_serial_callbacks.load(std::memory_order_relaxed)) {
        return;
    }

    nanobind::gil_scoped_acquire gil;
    std::vector<SerialCallbackEntry> cbs;
    {
        std::lock_guard<std::mutex> lock(m_serial_mutex);
        cbs = m_serial_callbacks;
    }

    if (!cbs.empty()) {
        std::vector<uint32_t> disabled_ids;
        std::vector<int> overshoots;
        overshoots.reserve(cbs.size());
        for (auto& entry : cbs) {
            if (!entry.fn) {
                overshoots.push_back(entry.overshoot_count);
                continue;
            }
            long long elapsed_us = 0;
            bool disable = false;
            try {
                auto t_start = std::chrono::steady_clock::now();
                entry.fn(byte);
                elapsed_us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t_start).count();

                if (elapsed_us > 500) {
                    entry.overshoot_count++;
                    if (elapsed_us >= 5000 || entry.overshoot_count >= 10) {
                        disable = true;
                    }
                } else if (entry.overshoot_count > 0) {
                    entry.overshoot_count--;
                }
            } catch (const std::exception& e) {
                log_callback_exception("serial", e.what());
                disable = true;
            } catch (...) {
                log_callback_exception("serial");
                disable = true;
            }

            if (disable) {
                log("Error: callback serial superó el presupuesto (" + std::to_string(elapsed_us) +
                    " us) o lanzó excepción; desactivando para proteger el emulador.");
                disabled_ids.push_back(entry.id);
            }
            overshoots.push_back(entry.overshoot_count);
        }
        cbs.clear();

        {
            std::lock_guard<std::mutex> lock(m_serial_mutex);
            if (!disabled_ids.empty()) {
                for (uint32_t dead_id : disabled_ids) {
                    std::erase_if(m_serial_callbacks, [dead_id](const SerialCallbackEntry& e) { return e.id == dead_id; });
                }
                m_has_serial_callbacks.store(!m_serial_callbacks.empty(), std::memory_order_release);
            } else {
                for (size_t i = 0; i < overshoots.size() && i < m_serial_callbacks.size(); ++i) {
                    m_serial_callbacks[i].overshoot_count = overshoots[i];
                }
            }
        }
    }
}

// All VRAM Tiles (384 * 8 * 8)
std::vector<uint8_t> PluginManager::get_all_tiles_pixels() {
    std::vector<uint8_t> all_tiles(384 * 64, 0);
    for (int t = 0; t < 384; ++t) {
        auto pix = get_tile_pixels(t);
        if (pix.size() == 64) {
            std::copy(pix.begin(), pix.end(), all_tiles.begin() + t * 64);
        }
    }
    return all_tiles;
}

void PluginManager::update_mouse_viewport(int x, int y, bool left, bool right, bool hover) {
    std::lock_guard<std::mutex> lock(m_mouse_mutex);
    m_mouse_state = { x, y, left, right, hover };
}

PluginManager::MouseViewportState PluginManager::get_mouse_viewport() {
    std::lock_guard<std::mutex> lock(m_mouse_mutex);
    return m_mouse_state;
}

void PluginManager::screen_shake(float amplitude, int frames) {
    m_screen_shake_amp = amplitude;
    m_screen_shake_frames = frames;
    auto& g = tremu::settings::SettingsManager::instance().graphics;
    g.screen_shake_intensity = std::clamp(amplitude, 0.0f, 50.0f);
    g.screen_shake_timer = std::clamp(frames / 60.0f, 0.0f, 10.0f);
}

void PluginManager::screen_flash(uint32_t color, int frames) {
    m_screen_flash_col = color;
    m_screen_flash_frames = frames;
    m_screen_flash_max_frames = frames;
    auto& g = tremu::settings::SettingsManager::instance().graphics;
    g.screen_flash_color = color;
    g.screen_flash_timer = std::clamp(frames / 60.0f, 0.0f, 5.0f);
}

void PluginManager::start_profiler() {
    std::lock_guard<std::mutex> lock(m_profiler_mutex);
    m_profiler_active = true;
}

void PluginManager::stop_profiler() {
    std::lock_guard<std::mutex> lock(m_profiler_mutex);
    m_profiler_active = false;
}

void PluginManager::reset_profiler() {
    std::lock_guard<std::mutex> lock(m_profiler_mutex);
    m_profiler_counts.clear();
}

void PluginManager::record_pc_hit(uint16_t pc) {
    if (m_profiler_active) {
        std::lock_guard<std::mutex> lock(m_profiler_mutex);
        m_profiler_counts[pc]++;
    }
}

std::vector<std::pair<uint16_t, uint64_t>> PluginManager::get_profiler_hotspots(size_t top_n) {
    std::lock_guard<std::mutex> lock(m_profiler_mutex);
    std::vector<std::pair<uint16_t, uint64_t>> vec(m_profiler_counts.begin(), m_profiler_counts.end());
    std::sort(vec.begin(), vec.end(), [](const auto& a, const auto& b) {
        return a.second > b.second;
    });
    if (vec.size() > top_n) vec.resize(top_n);
    return vec;
}

void PluginManager::inject_joypad_mask(uint8_t mask) {
    std::lock_guard<std::mutex> tas_lock(m_tas_mutex);
    m_macro_playback_queue.push_back(mask);
}

void PluginManager::add_symbol(uint16_t address, const std::string& name) {
    std::lock_guard<std::mutex> lock(m_symbol_mutex);
    m_symbols[address] = name;
    m_symbol_names[name] = address;
}

bool PluginManager::load_symbols_file(const std::string& filepath) {
    std::ifstream in(filepath);
    if (!in.is_open()) return false;
    std::string line;
    std::lock_guard<std::mutex> lock(m_symbol_mutex);
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        size_t colon = line.find(':');
        size_t space = line.find(' ');
        if (space == std::string::npos) space = line.find('\t');
        if (space == std::string::npos) continue;

        std::string addr_part;
        if (colon != std::string::npos && colon < space) {
            addr_part = line.substr(colon + 1, space - (colon + 1));
        } else {
            addr_part = line.substr(0, space);
        }
        std::string name_part = line.substr(space + 1);
        while (!name_part.empty() && (name_part.front() == ' ' || name_part.front() == '\t')) name_part.erase(0, 1);
        while (!name_part.empty() && (name_part.back() == ' ' || name_part.back() == '\r' || name_part.back() == '\n')) name_part.pop_back();
        if (name_part.empty()) continue;

        if (!addr_part.empty() && (addr_part[0] == '$' || addr_part[0] == 'x' || addr_part[0] == 'X')) addr_part.erase(0, 1);
        if (addr_part.size() >= 2 && addr_part[0] == '0' && (addr_part[1] == 'x' || addr_part[1] == 'X')) addr_part.erase(0, 2);

        char* end = nullptr;
        unsigned long val = std::strtoul(addr_part.c_str(), &end, 16);
        if (end != addr_part.c_str()) {
            uint16_t addr = static_cast<uint16_t>(val);
            m_symbols[addr] = name_part;
            m_symbol_names[name_part] = addr;
        }
    }
    return true;
}

std::string PluginManager::get_symbol(uint16_t address) {
    std::lock_guard<std::mutex> lock(m_symbol_mutex);
    auto it = m_symbols.find(address);
    if (it != m_symbols.end()) return it->second;
    return "";
}

int32_t PluginManager::get_symbol_address(const std::string& name) {
    std::lock_guard<std::mutex> lock(m_symbol_mutex);
    auto it = m_symbol_names.find(name);
    if (it != m_symbol_names.end()) return it->second;
    return -1;
}

void PluginManager::clear_symbols() {
    std::lock_guard<std::mutex> lock(m_symbol_mutex);
    m_symbols.clear();
    m_symbol_names.clear();
}

std::unordered_map<uint16_t, std::string> PluginManager::get_all_symbols() {
    std::lock_guard<std::mutex> lock(m_symbol_mutex);
    return m_symbols;
}

bool PluginManager::start_audio_recording(const std::string& filepath) {
    std::lock_guard<std::mutex> lock(m_audio_rec_mutex);
    m_audio_record_path = filepath;
    m_recorded_audio_samples.clear();
    m_is_recording_audio = true;
    return true;
}

void PluginManager::feed_recorded_audio(std::span<const float> samples) {
    if (!m_is_recording_audio || samples.empty()) return;
    std::lock_guard<std::mutex> lock(m_audio_rec_mutex);
    m_recorded_audio_samples.insert(m_recorded_audio_samples.end(), samples.begin(), samples.end());
}

bool PluginManager::stop_audio_recording() {
    std::vector<float> samples;
    std::string path;
    {
        std::lock_guard<std::mutex> lock(m_audio_rec_mutex);
        if (!m_is_recording_audio) return false;
        m_is_recording_audio = false;
        samples = std::move(m_recorded_audio_samples);
        path = m_audio_record_path;
        m_recorded_audio_samples.clear();
    }
    if (path.empty()) path = "visemu_recording.wav";

    std::ofstream wav(path, std::ios::binary);
    if (!wav.is_open()) return false;

    uint32_t num_samples = static_cast<uint32_t>(samples.size());
    uint32_t sample_rate = 48000;
    uint16_t num_channels = 2;
    uint16_t bits_per_sample = 16;
    uint32_t byte_rate = sample_rate * num_channels * (bits_per_sample / 8);
    uint16_t block_align = num_channels * (bits_per_sample / 8);
    uint32_t data_size = num_samples * (bits_per_sample / 8);
    uint32_t chunk_size = 36 + data_size;

    wav.write("RIFF", 4);
    wav.write(reinterpret_cast<const char*>(&chunk_size), 4);
    wav.write("WAVE", 4);
    wav.write("fmt ", 4);
    uint32_t sub1 = 16;
    uint16_t format = 1;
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
}

} // namespace visemu::plugins
