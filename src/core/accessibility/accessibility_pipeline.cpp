#include "tremu/accessibility.hpp"
#include <algorithm>
#include <cmath>

namespace tremu::accessibility {

AccessibilityPipeline::AccessibilityPipeline() {
    reset();
}

void AccessibilityPipeline::reset() noexcept {
    m_configs.fill(ButtonConfig{});
    release_inputs();
}

void AccessibilityPipeline::release_inputs() noexcept {
    m_states.fill(ButtonRuntimeState{});
}

ButtonConfig& AccessibilityPipeline::get_config(core::Button button) noexcept {
    return m_configs[btn_idx(button)];
}

const ButtonConfig& AccessibilityPipeline::get_config(core::Button button) const noexcept {
    return m_configs[btn_idx(button)];
}

void AccessibilityPipeline::set_raw_input(core::Button button, bool pressed, InputSource source) noexcept {
    auto idx = btn_idx(button);
    auto& state = m_states[idx];
    const auto mask = static_cast<uint8_t>(source);
    const bool previous = state.sources != 0;
    if (pressed) {
        state.sources |= mask;
    } else {
        state.sources &= static_cast<uint8_t>(~mask);
    }

    // el mode toggle salta només al primer moment que es prem el botó
    if (pressed && !previous && m_configs[idx].latch_mode) {
        state.latched = !state.latched;
    }
}

void AccessibilityPipeline::set_hover_state(core::Button button, bool hovering) noexcept {
    auto idx = btn_idx(button);
    m_states[idx].hovering = hovering;
}

void AccessibilityPipeline::release_all_latches() noexcept {
    for (auto& st : m_states) {
        st.latched = false;
        st.dwell_activated = false;
        st.dwell_timer = 0.0f;
    }
}

void AccessibilityPipeline::update(float dt_seconds) noexcept {
    for (size_t i = 0; i < 8; ++i) {
        auto& cfg = m_configs[i];
        auto& st = m_states[i];

        // dwell timer per activar botons mantenint la mirada o el cursor a sobre
        if (!st.hovering) st.dwell_blocked = false;
        if (st.hovering && st.sources != 0) st.dwell_blocked = true;
        if (st.hovering && !st.dwell_blocked && cfg.dwell_time_sec > 0.0f) {
            st.dwell_timer += dt_seconds;
            if (st.dwell_timer >= cfg.dwell_time_sec) {
                if (!st.dwell_activated) {
                    st.dwell_activated = true;
                    if (cfg.latch_mode) {
                        st.latched = !st.latched;
                    }
                }
            }
        } else {
            st.dwell_timer = 0.0f;
            st.dwell_activated = false;
        }

        // mirem si el boto s'hauria de mantenir premut
        bool demanded = false;
        if (cfg.latch_mode) {
            demanded = st.latched;
        } else {
            st.latched = false;
            demanded = st.sources != 0 || (st.hovering && st.dwell_activated);
        }

        // auto-fire per no haver de clicar seguit, actiu la meitat de cada cicle
        if (demanded) {
            if (cfg.auto_fire) {
                float freq = std::clamp(cfg.auto_fire_rate_hz, 0.5f, 30.0f);
                float period = 1.0f / freq;
                st.auto_fire_timer += dt_seconds;
                if (st.auto_fire_timer >= period) {
                    st.auto_fire_timer = std::fmod(st.auto_fire_timer, period);
                }
                // actiu la primera meitat de cada cicle
                st.final_state = (st.auto_fire_timer < (period * 0.5f));
            } else {
                st.final_state = true;
            }
        } else {
            st.auto_fire_timer = 0.0f;
            st.final_state = false;
        }
    }

    // els botons acompanyants no poden encadenar altres ajudes per evitar bucles
    std::array<bool, 8> added{};
    for (size_t i = 0; i < m_configs.size(); ++i) {
        const auto companion = m_configs[i].companion;
        if (m_states[i].final_state && companion && btn_idx(*companion) < added.size()) {
            added[btn_idx(*companion)] = true;
        }
    }
    for (size_t i = 0; i < added.size(); ++i) {
        if (added[i]) m_states[i].final_state = true;
    }

    // evitem prémer amunt+avall o esquerra+dreta alhora, que a alguns jocs els torna bojos
    size_t up_idx = btn_idx(core::Button::Up);
    size_t down_idx = btn_idx(core::Button::Down);
    size_t left_idx = btn_idx(core::Button::Left);
    size_t right_idx = btn_idx(core::Button::Right);

    if (m_states[up_idx].final_state && m_states[down_idx].final_state) {
        m_states[down_idx].final_state = false;
    }
    if (m_states[left_idx].final_state && m_states[right_idx].final_state) {
        m_states[right_idx].final_state = false;
    }
}

bool AccessibilityPipeline::is_button_pressed(core::Button button) const noexcept {
    return m_states[btn_idx(button)].final_state;
}

float AccessibilityPipeline::get_dwell_progress(core::Button button) const noexcept {
    auto idx = btn_idx(button);
    const auto& cfg = m_configs[idx];
    const auto& st = m_states[idx];

    if (!st.hovering || cfg.dwell_time_sec <= 0.0f) {
        return 0.0f;
    }
    return std::clamp(st.dwell_timer / cfg.dwell_time_sec, 0.0f, 1.0f);
}

bool AccessibilityPipeline::is_latched(core::Button button) const noexcept {
    return m_states[btn_idx(button)].latched;
}

void AccessibilityPipeline::apply_to_core(core::IEmulatorCore& core) const noexcept {
    for (uint8_t i = 0; i < 8; ++i) {
        auto btn = static_cast<core::Button>(i);
        core.set_button_state(btn, is_button_pressed(btn));
    }
}

} // namespace tremu::accessibility
