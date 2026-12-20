#include "node_plugin_exporter.hpp"
#include "node_compiler.hpp"
#include <fstream>
#include <sstream>
#include <filesystem>

namespace visemu::nodes {

PluginExportResult NodePluginExporter::export_standalone_plugin(const NodeGraph& graph, const PluginExportConfig& config) {
    PluginExportResult result;

    if (config.plugin_id.empty() || config.plugin_id.find_first_of("/\\:") != std::string::npos) {
        result.error_message = "Usa un nombre de archivo sin carpetas.";
        return result;
    }

    namespace fs = std::filesystem;
    std::string out_dir = config.output_directory.empty() ? "plugins" : config.output_directory;
    std::error_code ec;
    fs::create_directories(out_dir, ec);

    std::string filename = config.plugin_id;
    if (!filename.ends_with(".py")) {
        filename += ".py";
    }

    fs::path full_path = fs::path(out_dir) / filename;

    NodeCompiler compiler;
    // Standalone export should not enforce debugger overhead
    std::string compiled_body = compiler.compile(graph);

    if (!compiler.error().empty()) {
        result.error_message = compiler.error();
        return result;
    }

    std::ostringstream ss;
    ss << "# VisEmu Node Studio\n";
    ss << "__plugin_name__ = " << NodeCompiler::quote(config.title) << "\n";
    ss << "__plugin_version__ = " << NodeCompiler::quote(config.version) << "\n";
    ss << "__plugin_author__ = " << NodeCompiler::quote(config.author) << "\n";
    ss << "__plugin_description__ = " << NodeCompiler::quote(config.description) << "\n\n";

    if (config.embed_graph_source) {
        ss << "_VISEMU_NODE_GRAPH_JSON = r\"\"\"" << graph.to_json() << "\"\"\"\n\n";
    }

    ss << compiled_body;

    std::ofstream out(full_path.string(), std::ios::out | std::ios::trunc);
    if (!out.is_open()) {
        result.error_message = "No se pudo abrir el archivo para escritura: " + full_path.string();
        return result;
    }

    out << ss.str();
    out.close();
    if (!out) {
        result.error_message = "No se pudo guardar el plugin completo.";
        return result;
    }

    result.success = true;
    result.filepath = full_path.string();
    return result;
}

bool NodePluginExporter::extract_graph_json_from_plugin(const std::string& py_filepath, std::string& out_json) {
    std::ifstream in(py_filepath);
    if (!in.is_open()) return false;

    std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::string marker = "_VISEMU_NODE_GRAPH_JSON = r\"\"\"";
    size_t start = content.find(marker);
    if (start == std::string::npos) {
        marker = "_VISEMU_NODE_GRAPH_JSON = \"\"\"";
        start = content.find(marker);
    }
    if (start == std::string::npos) return false;

    start += marker.length();
    size_t end = content.find("\"\"\"", start);
    if (end == std::string::npos) return false;

    out_json = content.substr(start, end - start);
    return true;
}

} // namespace visemu::nodes
