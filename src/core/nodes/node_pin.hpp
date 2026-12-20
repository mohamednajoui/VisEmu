#pragma once
#include "node_types.hpp"
#include <string>
#include <cstdint>

namespace visemu::nodes {

struct NodePin {
    uint32_t id = 0;
    uint32_t node_id = 0;
    std::string name;
    PinType type = PinType::Flow;
    PinKind kind = PinKind::Input;
    std::string default_value; // Inline value used when pin has no incoming link
    std::string runtime_value; // Live debug value inspected during execution
    bool is_watched = false;   // Pin marked for live watching in Studio

    NodePin() = default;
    NodePin(uint32_t p_id, uint32_t n_id, const std::string& p_name, PinType p_type, PinKind p_kind, const std::string& p_def = "")
        : id(p_id), node_id(n_id), name(p_name), type(p_type), kind(p_kind), default_value(p_def) {}
};

} // namespace visemu::nodes
