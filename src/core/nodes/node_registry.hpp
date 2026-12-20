#pragma once
#include "node_graph.hpp"
#include <string>
#include <vector>
#include <functional>
#include <map>

namespace visemu::nodes {

struct NodeTemplatePin {
    std::string name;
    PinType type;
    PinKind kind;
    std::string default_val;
};

struct NodeTemplate {
    std::string type_id;
    std::string name;
    std::string description;
    NodeCategory category;
    std::vector<NodeTemplatePin> inputs;
    std::vector<NodeTemplatePin> outputs;
    std::string query;
};

class NodeRegistry {
public:
    static NodeRegistry& instance();

    void register_template(const NodeTemplate& tmpl);
    const NodeTemplate* find_template(const std::string& type_id) const;
    const std::vector<NodeTemplate>& get_all_templates() const { return m_templates; }

    // Instantiates a template inside a graph at given canvas coordinates
    NodeItem* instantiate(NodeGraph& graph, const std::string& type_id, float x, float y);

    // Helpers to populate default nodes
    void initialize_default_catalog();

private:
    NodeRegistry();
    std::vector<NodeTemplate> m_templates;
    std::map<std::string, size_t> m_index_by_type;
};

} // namespace visemu::nodes
