#pragma once
#include "node_graph.hpp"
#include <string>
#include <unordered_set>
#include <sstream>

namespace visemu::nodes {

class NodeCompiler {
public:
    NodeCompiler() = default;
    ~NodeCompiler() = default;

    void set_debug_mode(bool debug) { m_enable_debugging = debug; }
    bool is_debug_mode() const { return m_enable_debugging; }

    // Compiles a visual node graph into complete, executable Python code
    std::string compile(const NodeGraph& graph);

    const std::string& error() const { return m_error; }
    static std::string quote(const std::string& text);

private:
    std::string m_error;
    std::unordered_set<uint32_t> m_data_path;
    std::string generate(const NodeGraph& graph);
    std::string expression(const NodeGraph& graph, const NodePin* in_pin);
    std::string generate_node_code(const NodeGraph& graph, const NodeItem* node, int indent_level, std::unordered_set<uint32_t>& visited_nodes);
    std::string evaluate_data_pin(const NodeGraph& graph, const NodePin* in_pin);
    std::string indent(int level) const;
    const NodeItem* get_next_exec_node(const NodeGraph& graph, const NodePin* out_flow_pin, uint32_t* out_link_id = nullptr);

    bool m_uses_numpy = false;
    bool m_uses_cv2 = false;
    bool m_enable_debugging = false;
};

} // namespace visemu::nodes
