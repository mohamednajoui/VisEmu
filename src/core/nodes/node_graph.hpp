#pragma once
#include "node_item.hpp"
#include <vector>
#include <string>
#include <memory>

namespace visemu::nodes {

struct NodeLink {
    uint32_t id = 0;
    uint32_t from_pin = 0; // pin de sortida
    uint32_t to_pin = 0;   // pin d'entrada

    NodeLink() = default;
    NodeLink(uint32_t l_id, uint32_t f_pin, uint32_t t_pin)
        : id(l_id), from_pin(f_pin), to_pin(t_pin) {}
};

struct NodeVariable {
    std::string name;
    PinType type = PinType::Int;
    std::string initial_value = "0";

    NodeVariable() = default;
    NodeVariable(const std::string& n, PinType t, const std::string& val = "0")
        : name(n), type(t), initial_value(val) {}
};

class NodeGraph {
public:
    NodeGraph();
    ~NodeGraph() = default;

    // nodes i enllaços
    uint32_t allocate_id();
    NodeItem* add_node(const std::string& name, const std::string& type_id, NodeCategory cat);
    bool remove_node(uint32_t node_id);

    NodeLink* add_link(uint32_t from_pin, uint32_t to_pin);
    bool remove_link(uint32_t link_id);

    // consultes
    NodeItem* find_node(uint32_t node_id);
    const NodeItem* find_node(uint32_t node_id) const;

    NodePin* find_pin(uint32_t pin_id);
    const NodePin* find_pin(uint32_t pin_id) const;

    NodeLink* find_link(uint32_t link_id);
    const NodeLink* find_link(uint32_t link_id) const;

    bool can_connect(uint32_t pin_a, uint32_t pin_b) const;
    std::vector<const NodeLink*> get_connected_links(uint32_t pin_id) const;
    const NodePin* get_source_pin(uint32_t input_pin_id) const;

    // variables
    void add_variable(const std::string& name, PinType type, const std::string& init_val);
    void remove_variable(const std::string& name);
    NodeVariable* find_variable(const std::string& name);
    const std::vector<NodeVariable>& get_variables() const { return m_variables; }

    // accés al graf
    std::vector<std::unique_ptr<NodeItem>>& get_nodes() { return m_nodes; }
    const std::vector<std::unique_ptr<NodeItem>>& get_nodes() const { return m_nodes; }

    std::vector<NodeLink>& get_links() { return m_links; }
    const std::vector<NodeLink>& get_links() const { return m_links; }

    void clear();

    // grafs predefinits
    void load_preset(int preset_id);

    // guardar i carregar en JSON (.ngraph / .vgraph)
    std::string to_json() const;
    bool from_json(const std::string& json_str);

    bool save_to_file(const std::string& path) const;
    bool load_from_file(const std::string& path);

private:
    uint32_t m_next_id = 1;
    std::vector<std::unique_ptr<NodeItem>> m_nodes;
    std::vector<NodeLink> m_links;
    std::vector<NodeVariable> m_variables;
};

} // namespace visemu::nodes
