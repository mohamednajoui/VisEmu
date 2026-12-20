#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <mutex>
#include <vector>

namespace visemu::nodes {

class NodeDebugger {
public:
    static NodeDebugger& instance() {
        static NodeDebugger s_instance;
        return s_instance;
    }

    // telemetria i polsos de flux
    void hit_node(uint32_t node_id);
    void hit_link(uint32_t link_id);
    void set_pin_value(uint32_t pin_id, const std::string& val);

    bool is_node_active(uint32_t node_id) const;
    float get_node_pulse(uint32_t node_id) const;

    bool is_link_active(uint32_t link_id) const;
    float get_link_pulse(uint32_t link_id) const;

    std::string get_pin_value(uint32_t pin_id) const;

    // breakpoints
    void set_breakpoint(uint32_t node_id, bool enabled);
    void toggle_breakpoint(uint32_t node_id);
    bool has_breakpoint(uint32_t node_id) const;
    const std::unordered_set<uint32_t>& get_breakpoints() const { return m_breakpoints; }

    void trigger_breakpoint(uint32_t node_id, const std::string& name);
    void resume_execution();
    void request_step();

    bool is_paused_at_breakpoint() const { return m_is_paused; }
    uint32_t get_paused_node_id() const { return m_paused_node_id; }
    std::string get_paused_node_name() const { return m_paused_node_name; }

    // pins observats
    void set_pin_watched(uint32_t pin_id, bool watched);
    void toggle_pin_watched(uint32_t pin_id);
    bool is_pin_watched(uint32_t pin_id) const;
    const std::unordered_set<uint32_t>& get_watched_pins() const { return m_watched_pins; }

    // actualització per anar apagant els polsos
    void update_timers(float delta_time);
    void clear();

private:
    NodeDebugger() = default;
    ~NodeDebugger() = default;

    mutable std::mutex m_mutex;
    std::unordered_map<uint32_t, float> m_node_pulse;
    std::unordered_map<uint32_t, float> m_link_pulse;
    std::unordered_map<uint32_t, std::string> m_pin_values;
    std::unordered_set<uint32_t> m_breakpoints;
    std::unordered_set<uint32_t> m_watched_pins;

    bool m_is_paused = false;
    uint32_t m_paused_node_id = 0;
    std::string m_paused_node_name;
    bool m_step_pending = false;
};

} // namespace visemu::nodes
