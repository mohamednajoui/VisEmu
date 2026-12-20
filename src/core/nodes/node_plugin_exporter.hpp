#pragma once

#include "node_graph.hpp"
#include <string>

namespace visemu::nodes {

struct PluginExportConfig {
    std::string plugin_id = "my_visual_plugin";
    std::string title = "My Visual Plugin";
    std::string author = "VisEmu Creator";
    std::string version = "1.0.0";
    std::string description = "Custom plugin generated visually with VisEmu Node Studio.";
    std::string output_directory = "plugins";
    bool embed_graph_source = true;
};

struct PluginExportResult {
    bool success = false;
    std::string filepath;
    std::string error_message;
};

class NodePluginExporter {
public:
    static PluginExportResult export_standalone_plugin(const NodeGraph& graph, const PluginExportConfig& config);
    static bool extract_graph_json_from_plugin(const std::string& py_filepath, std::string& out_json);
};

} // namespace visemu::nodes
