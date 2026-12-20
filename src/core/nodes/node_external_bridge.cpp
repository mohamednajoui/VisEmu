#include "node_external_bridge.hpp"
#include <iostream>

namespace visemu::nodes {

NodeExternalBridge& NodeExternalBridge::instance() {
    static NodeExternalBridge bridge;
    return bridge;
}

bool NodeExternalBridge::import_python_module(const std::string& module_name) {
    auto& reg = NodeRegistry::instance();

    if (module_name == "math") {
        reg.register_template({
            "math_sin", "math.sin", "Calcula el seno de x radianes", NodeCategory::ExternalLibrary,
            { {"x", PinType::Float, PinKind::Input, "0.0"} },
            { {"result", PinType::Float, PinKind::Output, ""} }
        });
        reg.register_template({
            "math_cos", "math.cos", "Calcula el coseno de x radianes", NodeCategory::ExternalLibrary,
            { {"x", PinType::Float, PinKind::Input, "0.0"} },
            { {"result", PinType::Float, PinKind::Output, ""} }
        });
        reg.register_template({
            "math_sqrt", "math.sqrt", "Calcula la raiz cuadrada de x", NodeCategory::ExternalLibrary,
            { {"x", PinType::Float, PinKind::Input, "4.0"} },
            { {"result", PinType::Float, PinKind::Output, ""} }
        });
        return true;
    }
    else if (module_name == "numpy" || module_name == "np") {
        reg.register_template({
            "numpy_mean", "numpy.mean", "Calcula la media de un arreglo o buffer", NodeCategory::ExternalLibrary,
            { {"buffer", PinType::Buffer, PinKind::Input, ""} },
            { {"result", PinType::Float, PinKind::Output, ""} }
        });
        return true;
    }
    else if (module_name == "cv2") {
        reg.register_template({
            "cv2_gaussian_blur", "cv2.GaussianBlur", "Aplica filtro gaussiano a una imagen o buffer", NodeCategory::ExternalLibrary,
            { {"Exec", PinType::Flow, PinKind::Input, ""}, {"src", PinType::Buffer, PinKind::Input, ""}, {"ksize", PinType::Int, PinKind::Input, "5"} },
            { {"Exec", PinType::Flow, PinKind::Output, ""}, {"dst", PinType::Buffer, PinKind::Output, ""} }
        });
        return true;
    }

    return false;
}

NodeItem* NodeExternalBridge::create_custom_snippet_node(
    NodeGraph& graph,
    const std::string& node_name,
    const std::string& python_code,
    const std::vector<std::pair<std::string, PinType>>& custom_inputs,
    const std::vector<std::pair<std::string, PinType>>& custom_outputs,
    float x, float y
) {
    NodeItem* node = graph.add_node(node_name, "custom_snippet", NodeCategory::CustomSnippet);
    if (!node) return nullptr;

    node->pos_x = x;
    node->pos_y = y;
    node->custom_data = python_code;

    // pins de flux d'entrada i sortida
    uint32_t pin_in_exec = graph.allocate_id();
    node->inputs.emplace_back(pin_in_exec, node->id, "Exec", PinType::Flow, PinKind::Input, "");

    for (const auto& in_def : custom_inputs) {
        uint32_t pid = graph.allocate_id();
        node->inputs.emplace_back(pid, node->id, in_def.first, in_def.second, PinKind::Input, "");
    }

    uint32_t pin_out_exec = graph.allocate_id();
    node->outputs.emplace_back(pin_out_exec, node->id, "Exec", PinType::Flow, PinKind::Output, "");

    for (const auto& out_def : custom_outputs) {
        uint32_t pid = graph.allocate_id();
        node->outputs.emplace_back(pid, node->id, out_def.first, out_def.second, PinKind::Output, "");
    }

    return node;
}

} // namespace visemu::nodes
