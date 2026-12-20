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
    bool  latch_mode = false;        // mode toggle, un clic fixa i el següent deixa anar
    bool  auto_fire = false;          // ràfaga automàtica
    float auto_fire_rate_hz = 8.0f;   // pulsacions per segon
    float dwell_time_sec = 0.6f;      // temps mantenint el cursor o mirada per activar
    std::optional<core::Button> companion{};
};

struct ButtonRuntimeState {
    uint8_t sources = 0;
    bool  hovering = false;           // punter a sobre del botó
    float dwell_timer = 0.0f;         // temps acumulat a sobre
    bool  dwell_activated = false;    // s'ha activat per dwell
    bool  dwell_blocked = false;      // evita que es torni a activar sol després d'un clic
    bool  latched = false;            // si està fixat en toggle
    float auto_fire_timer = 0.0f;     // comptador de la ràfaga
    bool  auto_fire_phase = false;    // si ara toca on o off
    bool  final_state = false;        // valor final que arriba al joypad (0xFF00)
};

class AccessibilityPipeline {
public:
    AccessibilityPipeline();

    void reset() noexcept;
    void release_inputs() noexcept;

    // configuració de cada botó
    [[nodiscard]] ButtonConfig& get_config(core::Button button) noexcept;
    [[nodiscard]] const ButtonConfig& get_config(core::Button button) const noexcept;

    // entrades assistives
    void set_raw_input(core::Button button, bool pressed, InputSource source = InputSource::Direct) noexcept;
    void set_hover_state(core::Button button, bool hovering) noexcept;

    // deixa anar tots els botons fixats de cop
    void release_all_latches() noexcept;

    // actualitza el pipeline a cada frame amb el delta de temps (en segons)
    void update(float dt_seconds) noexcept;

    // consulta d'estats
    [[nodiscard]] bool is_button_pressed(core::Button button) const noexcept;
    [[nodiscard]] float get_dwell_progress(core::Button button) const noexcept; // de 0 a 1
    [[nodiscard]] bool is_latched(core::Button button) const noexcept;

    // passa l'estat final al nucli de l'emulador
    void apply_to_core(core::IEmulatorCore& core) const noexcept;

private:
    [[nodiscard]] size_t btn_idx(core::Button button) const noexcept {
        return static_cast<size_t>(button);
    }

    std::array<ButtonConfig, 8> m_configs{};
    std::array<ButtonRuntimeState, 8> m_states{};
};

} // namespace tremu::accessibility
