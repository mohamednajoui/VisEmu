#include "node_debugger.hpp"
#include <algorithm>

namespace visemu::nodes {

void NodeDebugger::hit_node(uint32_t node_id) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_node_pulse[node_id] = 0.5f; // Glow for 0.5s
}

void NodeDebugger::hit_link(uint32_t link_id) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_link_pulse[link_id] = 0.6f; // Pulse for 0.6s
}

void NodeDebugger::set_pin_value(uint32_t pin_id, const std::string& val) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_pin_values[pin_id] = val;
}

bool NodeDebugger::is_node_active(uint32_t node_id) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_node_pulse.find(node_id);
    return (it != m_node_pulse.end() && it->second > 0.0f);
}

float NodeDebugger::get_node_pulse(uint32_t node_id) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_node_pulse.find(node_id);
    return (it != m_node_pulse.end()) ? it->second : 0.0f;
}

bool NodeDebugger::is_link_active(uint32_t link_id) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_link_pulse.find(link_id);
    return (it != m_link_pulse.end() && it->second > 0.0f);
}

float NodeDebugger::get_link_pulse(uint32_t link_id) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_link_pulse.find(link_id);
    return (it != m_link_pulse.end()) ? it->second : 0.0f;
}

std::string NodeDebugger::get_pin_value(uint32_t pin_id) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_pin_values.find(pin_id);
    return (it != m_pin_values.end()) ? it->second : "";
}

void NodeDebugger::set_breakpoint(uint32_t node_id, bool enabled) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (enabled) {
        m_breakpoints.insert(node_id);
    } else {
        m_breakpoints.erase(node_id);
    }
}

void NodeDebugger::toggle_breakpoint(uint32_t node_id) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_breakpoints.count(node_id) > 0) {
        m_breakpoints.erase(node_id);
    } else {
        m_breakpoints.insert(node_id);
    }
}

bool NodeDebugger::has_breakpoint(uint32_t node_id) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return (m_breakpoints.count(node_id) > 0);
}

void NodeDebugger::trigger_breakpoint(uint32_t node_id, const std::string& name) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_is_paused = true;
    m_paused_node_id = node_id;
    m_paused_node_name = name;
}

void NodeDebugger::resume_execution() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_is_paused = false;
    m_paused_node_id = 0;
    m_paused_node_name.clear();
    m_step_pending = false;
}

void NodeDebugger::request_step() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_step_pending = true;
}

void NodeDebugger::set_pin_watched(uint32_t pin_id, bool watched) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (watched) {
        m_watched_pins.insert(pin_id);
    } else {
        m_watched_pins.erase(pin_id);
    }
}

void NodeDebugger::toggle_pin_watched(uint32_t pin_id) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_watched_pins.count(pin_id) > 0) {
        m_watched_pins.erase(pin_id);
    } else {
        m_watched_pins.insert(pin_id);
    }
}

bool NodeDebugger::is_pin_watched(uint32_t pin_id) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return (m_watched_pins.count(pin_id) > 0);
}

void NodeDebugger::update_timers(float delta_time) {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (auto it = m_node_pulse.begin(); it != m_node_pulse.end();) {
        it->second -= delta_time;
        if (it->second <= 0.0f) it = m_node_pulse.erase(it);
        else ++it;
    }

    for (auto it = m_link_pulse.begin(); it != m_link_pulse.end();) {
        it->second -= delta_time;
        if (it->second <= 0.0f) it = m_link_pulse.erase(it);
        else ++it;
    }
}

void NodeDebugger::clear() {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_node_pulse.clear();
    m_link_pulse.clear();
    m_pin_values.clear();
    m_breakpoints.clear();
    m_watched_pins.clear();
    m_is_paused = false;
    m_paused_node_id = 0;
    m_paused_node_name.clear();
}

} // namespace visemu::nodes
