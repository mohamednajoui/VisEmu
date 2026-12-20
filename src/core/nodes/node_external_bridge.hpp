#pragma once
#include "node_registry.hpp"
#include <string>
#include <vector>

namespace visemu::nodes {

class NodeExternalBridge {
public:
    static NodeExternalBridge& instance();

    // importa un mòdul de Python i registra les seves funcions com a nodes
    bool import_python_module(const std::string& module_name);

    // crea un node de codi lliure amb els seus pins i codi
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
