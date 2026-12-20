#pragma once
#include "node_registry.hpp"
#include <string>
#include <vector>

namespace visemu::nodes {

class NodeExternalBridge {
public:
    static NodeExternalBridge& instance();

    // Dynamically imports a Python module by name and registers its functions as nodes
    bool import_python_module(const std::string& module_name);

    // Creates a custom snippet node with dynamic input/output pins and code
    NodeItem* create_custom_snippet_node(
        NodeGraph& graph,
        const std::string& node_name,
        const std::string& python_code,
        const std::vector<std::pair<std::string, PinType>>& custom_inputs,
        const std::vector<std::pair<std::string, PinType>>& custom_outputs,
        float x, float y
    );

private:
    NodeExternalBridge() = default;
};

} // namespace visemu::nodes
