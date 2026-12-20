#pragma once

#include "tremu/core.hpp"
#include <array>
#include <cstdint>
#include <optional>

namespace tremu::accessibility {

enum class InputSource : uint8_t { Direct = 1, Keyboard = 2, Pointer = 4, Switch = 8, AlternateKey = 16 };

struct ButtonLabel {
    core::Button button;
    const char* name;
};

inline constexpr std::array<ButtonLabel, 8> buttons{{
    {core::Button::A, "A"}, {core::Button::B, "B"},
    {core::Button::Up, "Arriba"}, {core::Button::Down, "Abajo"},
    {core::Button::Left, "Izquierda"}, {core::Button::Right, "Derecha"},
    {core::Button::Select, "Select"}, {core::Button::Start, "Start"}
}};

struct ButtonConfig {
    bool  latch_mode = false;        // Modo Toggle/Fijación (pulsar fija, pulsar de nuevo libera)
    bool  auto_fire = false;          // Ráfaga automática continua
    float auto_fire_rate_hz = 8.0f;   // Frecuencia de ráfaga (pulsaciones por segundo)
    float dwell_time_sec = 0.6f;      // Tiempo de fijación de mirada/cursor para activar
    std::optional<core::Button> companion{};
};

struct ButtonRuntimeState {
    uint8_t sources = 0;
    bool  hovering = false;           // Puntero/mirada sobre el botón
    float dwell_timer = 0.0f;         // Tiempo acumulado sobre el botón
    bool  dwell_activated = false;    // Activación disparada por fijación
    bool  dwell_blocked = false;      // Evita otra activación al dejar el cursor tras un clic
    bool  latched = false;            // Estado de fijación (Toggle)
    float auto_fire_timer = 0.0f;     // Temporizador de ráfaga
    bool  auto_fire_phase = false;    // Fase ON/OFF de la ráfaga
    bool  final_state = false;        // Estado resultante inyectado al Joypad ($FF00)
};

class AccessibilityPipeline {
public:
    AccessibilityPipeline();

    void reset() noexcept;
    void release_inputs() noexcept;

    // Configuración por botón
    [[nodiscard]] ButtonConfig& get_config(core::Button button) noexcept;
    [[nodiscard]] const ButtonConfig& get_config(core::Button button) const noexcept;

    // Actualización de entradas asistivas
    void set_raw_input(core::Button button, bool pressed, InputSource source = InputSource::Direct) noexcept;
    void set_hover_state(core::Button button, bool hovering) noexcept;

    // Liberación de emergencia de todos los toggles/latches
    void release_all_latches() noexcept;

    // Actualización del pipeline en cada cuadro con delta de tiempo (dt en segundos)
    void update(float dt_seconds) noexcept;

    // Consulta de estados calculados
    [[nodiscard]] bool is_button_pressed(core::Button button) const noexcept;
    [[nodiscard]] float get_dwell_progress(core::Button button) const noexcept; // 0.0f a 1.0f
    [[nodiscard]] bool is_latched(core::Button button) const noexcept;

    // Sincronización directa con un núcleo de emulador
    void apply_to_core(core::IEmulatorCore& core) const noexcept;

private:
    [[nodiscard]] size_t btn_idx(core::Button button) const noexcept {
        return static_cast<size_t>(button);
    }

    std::array<ButtonConfig, 8> m_configs{};
    std::array<ButtonRuntimeState, 8> m_states{};
};

} // namespace tremu::accessibility
