#pragma once
#include "node_pin.hpp"
#include <vector>
#include <string>

namespace visemu::nodes {

struct NodeItem {
    uint32_t id = 0;
    std::string name;
    std::string type_id;
    NodeCategory category = NodeCategory::FlowControl;
    std::vector<NodePin> inputs;
    std::vector<NodePin> outputs;
    float pos_x = 0.0f;
    float pos_y = 0.0f;
    std::string custom_data; // Freeform data: python snippet code, variable name, etc.
    
    // Live execution visualization
    float execution_flash_timer = 0.0f; // For visual execution pulsing in Studio
    bool has_breakpoint = false;
    bool breakpoint_enabled = true;

    // Comment Box / Group Frame support
    bool is_group = false;
    float size_x = 350.0f;
    float size_y = 220.0f;
    uint32_t group_color = 0x40FFFFFF;

    // Macro Function / Subgraph support
    std::string subgraph_json; // Serialized JSON of internal nested graph

    NodeItem() = default;
    NodeItem(uint32_t n_id, const std::string& n_name, const std::string& n_type_id, NodeCategory n_cat)
        : id(n_id), name(n_name), type_id(n_type_id), category(n_cat) {}

    NodePin* find_pin(uint32_t pin_id) {
        for (auto& p : inputs) if (p.id == pin_id) return &p;
        for (auto& p : outputs) if (p.id == pin_id) return &p;
        return nullptr;
    }

    const NodePin* find_pin(uint32_t pin_id) const {
        for (const auto& p : inputs) if (p.id == pin_id) return &p;
        for (const auto& p : outputs) if (p.id == pin_id) return &p;
        return nullptr;
    }

    NodePin* find_input(const std::string& pin_name) {
        for (auto& p : inputs) if (p.name == pin_name) return &p;
        return nullptr;
    }

    const NodePin* find_input(const std::string& pin_name) const {
        for (const auto& p : inputs) if (p.name == pin_name) return &p;
        return nullptr;
    }

    NodePin* find_output(const std::string& pin_name) {
        for (auto& p : outputs) if (p.name == pin_name) return &p;
        return nullptr;
    }

    const NodePin* find_output(const std::string& pin_name) const {
        for (const auto& p : outputs) if (p.name == pin_name) return &p;
        return nullptr;
    }
};

} // namespace visemu::nodes
