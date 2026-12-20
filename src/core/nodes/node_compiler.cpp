#include "node_compiler.hpp"
#include "node_registry.hpp"
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <algorithm>

namespace visemu::nodes {

namespace {
// guarda els nodes que estem recorrent ara per tallar cicles infinits o cadenes massa llargues
struct ActiveNode {
    std::unordered_set<uint32_t>& path;
    uint32_t id;
    ActiveNode(std::unordered_set<uint32_t>& nodes, const NodeItem& node) : path(nodes), id(node.id) {
        if (path.size() >= 128 || !path.insert(id).second) {
            throw std::invalid_argument("Ciclo o cadena demasiado larga en " + node.name + " (" + std::to_string(id) + ")");
        }
    }
    ~ActiveNode() { path.erase(id); }
};
}

std::string NodeCompiler::quote(const std::string& text) {
    return nlohmann::json(text).dump();
}

std::string NodeCompiler::indent(int level) const {
    return std::string(level * 4, ' ');
}

const NodeItem* NodeCompiler::get_next_exec_node(const NodeGraph& graph, const NodePin* out_flow_pin, uint32_t* out_link_id) {
    if (out_link_id) *out_link_id = 0;
    if (!out_flow_pin) return nullptr;
    auto links = graph.get_connected_links(out_flow_pin->id);
    for (const auto* link : links) {
        if (link->from_pin == out_flow_pin->id) {
            const NodePin* in_pin = graph.find_pin(link->to_pin);
            if (in_pin && in_pin->kind == PinKind::Input && in_pin->type == PinType::Flow) {
                if (out_link_id) *out_link_id = link->id;
                return graph.find_node(in_pin->node_id);
            }
        }
    }
    return nullptr;
}

std::string NodeCompiler::evaluate_data_pin(const NodeGraph& graph, const NodePin* in_pin) {
    if (!in_pin) throw std::invalid_argument("Falta un pin de entrada en el grafo");
    auto value = expression(graph, in_pin);
    const auto* source = graph.get_source_pin(in_pin->id);
    if (!source || source->type == in_pin->type) return value;
    switch (in_pin->type) {
        case PinType::String: return "str(" + value + ")";
        case PinType::Int: return "int(" + value + ")";
        case PinType::Float: return "float(" + value + ")";
        case PinType::Bool: return "bool(" + value + ")";
        default: return value;
    }
}

std::string NodeCompiler::expression(const NodeGraph& graph, const NodePin* in_pin) {

    const NodePin* src = graph.get_source_pin(in_pin->id);
    if (src) {
        const NodeItem* parent = graph.find_node(src->node_id);
        if (parent) {
            ActiveNode guard(m_data_path, *parent);
            const auto* tmpl = NodeRegistry::instance().find_template(parent->type_id);
            if (tmpl && !tmpl->query.empty()) {
                std::string call = "visemu." + tmpl->query + "(";
                for (size_t i = 0; i < tmpl->inputs.size(); ++i) {
                    if (i) call += ", ";
                    call += evaluate_data_pin(graph, parent->find_input(tmpl->inputs[i].name));
                }
                return call + ")";
            }
            if (parent->type_id == "math_sin" || parent->type_id == "math_cos" || parent->type_id == "math_sqrt") {
                return "math." + parent->type_id.substr(5) + "(" + evaluate_data_pin(graph, parent->find_input("x")) + ")";
            }
            if (parent->type_id == "numpy_mean") {
                m_uses_numpy = true;
                return "float(numpy.mean(" + evaluate_data_pin(graph, parent->find_input("buffer")) + "))";
            }
            if (parent->type_id == "event_on_write") {
                if (src->name == "Value") return "val";
                if (src->name == "PC") return "pc";
                if (src->name == "Address") return "addr";
            }
            if (parent->type_id == "macro_input") return src->name == "In A" ? "in_a" : "in_b";
            if (parent->type_id == "math_add") {
                std::string a = evaluate_data_pin(graph, parent->find_input("A"));
                std::string b = evaluate_data_pin(graph, parent->find_input("B"));
                return "(" + a + " + " + b + ")";
            } else if (parent->type_id == "math_sub") {
                std::string a = evaluate_data_pin(graph, parent->find_input("A"));
                std::string b = evaluate_data_pin(graph, parent->find_input("B"));
                return "(" + a + " - " + b + ")";
            } else if (parent->type_id == "math_mul") {
                std::string a = evaluate_data_pin(graph, parent->find_input("A"));
                std::string b = evaluate_data_pin(graph, parent->find_input("B"));
                return "(" + a + " * " + b + ")";
            } else if (parent->type_id == "math_div") {
                std::string a = evaluate_data_pin(graph, parent->find_input("A"));
                std::string b = evaluate_data_pin(graph, parent->find_input("B"));
                return "(" + a + " / (" + b + " if " + b + " != 0 else 1.0))";
            } else if (parent->type_id == "math_compare") {
                std::string a = evaluate_data_pin(graph, parent->find_input("A"));
                std::string b = evaluate_data_pin(graph, parent->find_input("B"));
                return "(" + a + " < " + b + ")";
            } else if (parent->type_id == "logic_and") {
                std::string a = evaluate_data_pin(graph, parent->find_input("A"));
                std::string b = evaluate_data_pin(graph, parent->find_input("B"));
                return "(" + a + " and " + b + ")";
            } else if (parent->type_id == "logic_or") {
                std::string a = evaluate_data_pin(graph, parent->find_input("A"));
                std::string b = evaluate_data_pin(graph, parent->find_input("B"));
                return "(" + a + " or " + b + ")";
            } else if (parent->type_id == "logic_not") {
                std::string val = evaluate_data_pin(graph, parent->find_input("In"));
                return "(not " + val + ")";
            } else if (parent->type_id == "var_get") {
                return "_node_vars[" + quote(parent->custom_data) + "]";
            } else if (parent->type_id == "data_field" || parent->type_id == "data_item" || parent->type_id == "data_length") {
                const auto* input = parent->find_input("Datos");
                if (!input || !graph.get_source_pin(input->id)) {
                    throw std::invalid_argument("Conecta la entrada Datos de " + parent->name);
                }
                const auto data = evaluate_data_pin(graph, input);
                if (parent->type_id == "data_length") return "len(" + data + ")";
                const auto* key = parent->find_input(parent->type_id == "data_field" ? "Campo" : "Índice");
                return data + "[" + evaluate_data_pin(graph, key) + "]";
            }

            if (parent->type_id != "custom_snippet" && parent->type_id != "macro_subgraph" &&
                parent->type_id != "cv2_gaussian_blur") {
                throw std::invalid_argument("Salida sin implementar: " + parent->type_id + "." + src->name);
            }
            return "_node_out_" + std::to_string(parent->id) + "_" + src->name;
        }
    }

    // valor per defecte escrit al node
    if (!in_pin->default_value.empty()) {
        if (in_pin->type == PinType::String) {
            return quote(in_pin->default_value);
        }
        return in_pin->default_value;
    }

    switch (in_pin->type) {
        case PinType::Bool:   return "False";
        case PinType::Int:    return "0";
        case PinType::Float:  return "0.0";
        case PinType::String: return "\"\"";
        case PinType::Color:  return "0xFFFFFFFF";
        default:              return "None";
    }
}

std::string NodeCompiler::generate_node_code(const NodeGraph& graph, const NodeItem* node, int indent_level, std::unordered_set<uint32_t>& visited_nodes) {
    if (!node) return "";
    ActiveNode guard(visited_nodes, *node);

    std::ostringstream ss;
    std::string ind = indent(indent_level);

    if (m_enable_debugging) {
        ss << ind << "visemu.debug.hit_node(" << node->id << ")\n";
        if (node->has_breakpoint) {
            ss << ind << "if visemu.debug.has_breakpoint(" << node->id << "):\n";
            ss << ind << "    visemu.debug.break_at(" << node->id << ", " << quote(node->name) << ")\n";
        }
        for (const auto& pin : node->inputs) {
            if (pin.is_watched && pin.type != PinType::Flow) {
                std::string val_expr = evaluate_data_pin(graph, &pin);
                ss << ind << "visemu.debug.set_pin_value(" << pin.id << ", str(" << val_expr << "))\n";
            }
        }
    }

    if (node->type_id == "flow_branch") {
        std::string cond = evaluate_data_pin(graph, node->find_input("Condition"));
        ss << ind << "if " << cond << ":\n";
        const NodeItem* true_node = get_next_exec_node(graph, node->find_output("True"));
        if (true_node) {
            ss << generate_node_code(graph, true_node, indent_level + 1, visited_nodes);
        } else {
            ss << ind << "    pass\n";
        }

        const NodeItem* false_node = get_next_exec_node(graph, node->find_output("False"));
        if (false_node) {
            ss << ind << "else:\n";
            ss << generate_node_code(graph, false_node, indent_level + 1, visited_nodes);
        }
    }
    else if (node->type_id == "flow_for_loop") {
        std::string start_val = evaluate_data_pin(graph, node->find_input("Start Index"));
        std::string end_val = evaluate_data_pin(graph, node->find_input("End Index"));
        std::string loop_var = "_node_idx_" + std::to_string(node->id);

        ss << ind << "for " << loop_var << " in range(" << start_val << ", " << end_val << "):\n";
        const NodeItem* body_node = get_next_exec_node(graph, node->find_output("Loop Body"));
        if (body_node) {
            ss << generate_node_code(graph, body_node, indent_level + 1, visited_nodes);
        } else {
            ss << ind << "    pass\n";
        }

        const NodeItem* next_node = get_next_exec_node(graph, node->find_output("Completed"));
        if (next_node) {
            ss << generate_node_code(graph, next_node, indent_level, visited_nodes);
        }
    }
    else if (node->type_id == "flow_sequence") {
        const NodeItem* then0 = get_next_exec_node(graph, node->find_output("Then 0"));
        if (then0) ss << generate_node_code(graph, then0, indent_level, visited_nodes);
        const NodeItem* then1 = get_next_exec_node(graph, node->find_output("Then 1"));
        if (then1) ss << generate_node_code(graph, then1, indent_level, visited_nodes);
        const NodeItem* then2 = get_next_exec_node(graph, node->find_output("Then 2"));
        if (then2) ss << generate_node_code(graph, then2, indent_level, visited_nodes);
    }
    else if (node->type_id == "var_set") {
        std::string val = evaluate_data_pin(graph, node->find_input("Value"));
        ss << ind << "_node_vars[" << quote(node->custom_data) << "] = " << val << "\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "mem_write_byte") {
        std::string addr = evaluate_data_pin(graph, node->find_input("Address"));
        std::string val = evaluate_data_pin(graph, node->find_input("Value"));
        ss << ind << "visemu.memory.write_byte(" << addr << ", " << val << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "mem_write_word") {
        std::string addr = evaluate_data_pin(graph, node->find_input("Address"));
        std::string val = evaluate_data_pin(graph, node->find_input("Value"));
        ss << ind << "visemu.memory.write_word(" << addr << ", " << val << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "mem_write_bit") {
        std::string addr = evaluate_data_pin(graph, node->find_input("Address"));
        std::string bit = evaluate_data_pin(graph, node->find_input("Bit"));
        std::string val = evaluate_data_pin(graph, node->find_input("Value"));
        ss << ind << "visemu.memory.write_bit(" << addr << ", " << bit << ", " << val << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "cpu_set_reg") {
        std::string reg = evaluate_data_pin(graph, node->find_input("Register"));
        std::string val = evaluate_data_pin(graph, node->find_input("Value"));
        ss << ind << "visemu.cpu.set_cpu_register(" << reg << ", " << val << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "cheat_add_freeze") {
        std::string name = evaluate_data_pin(graph, node->find_input("Name"));
        std::string addr = evaluate_data_pin(graph, node->find_input("Address"));
        std::string val = evaluate_data_pin(graph, node->find_input("Value"));
        ss << ind << "visemu.cheats.add_freeze_cheat(" << name << ", " << addr << ", " << val << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "cheat_add_game_genie") {
        std::string code = evaluate_data_pin(graph, node->find_input("Code"));
        ss << ind << "visemu.cheats.add_game_genie(" << code << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "cheat_disable") {
        std::string name = evaluate_data_pin(graph, node->find_input("Name"));
        ss << ind << "visemu.cheats.disable_cheat(" << name << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "video_set_speed") {
        std::string speed = evaluate_data_pin(graph, node->find_input("Speed"));
        ss << ind << "visemu.system.set_speed(" << speed << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "video_toggle_pause") {
        ss << ind << "visemu.system.toggle_pause()\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "video_reset") {
        ss << ind << "visemu.system.reset()\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "video_shake") {
        std::string dur = evaluate_data_pin(graph, node->find_input("Duration"));
        std::string intensity = evaluate_data_pin(graph, node->find_input("Intensity"));
        ss << ind << "visemu.video.set_screen_shake(" << intensity << ", " << dur << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "video_flash") {
        std::string col = evaluate_data_pin(graph, node->find_input("Color"));
        std::string dur = evaluate_data_pin(graph, node->find_input("Duration"));
        ss << ind << "visemu.video.screen_flash(((" << col << ") >> 16) & 0xFF, ((" << col << ") >> 8) & 0xFF, (" << col << ") & 0xFF, ((" << col << ") >> 24) & 0xFF, max(1, int((" << dur << ") * 60)))\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "video_set_filter") {
        std::string filter = evaluate_data_pin(graph, node->find_input("Filter Name"));
        ss << ind << "visemu.video.apply_fx(" << filter << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "cartridge_save_state") {
        std::string slot = evaluate_data_pin(graph, node->find_input("Slot"));
        ss << ind << "visemu.system.save_state(" << slot << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "cartridge_load_state") {
        std::string slot = evaluate_data_pin(graph, node->find_input("Slot"));
        ss << ind << "visemu.system.load_state(" << slot << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "audio_play_note") {
        std::string ch = evaluate_data_pin(graph, node->find_input("Channel"));
        std::string freq = evaluate_data_pin(graph, node->find_input("Frequency"));
        std::string dur = evaluate_data_pin(graph, node->find_input("Duration"));
        ss << ind << "visemu.audio.play_note(" << ch << ", " << freq << ", " << dur << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "audio_set_master_volume") {
        std::string vol = evaluate_data_pin(graph, node->find_input("Volume"));
        ss << ind << "visemu.audio.set_master_volume(" << vol << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "draw_rect") {
        std::string x = evaluate_data_pin(graph, node->find_input("X"));
        std::string y = evaluate_data_pin(graph, node->find_input("Y"));
        std::string w = evaluate_data_pin(graph, node->find_input("Width"));
        std::string h = evaluate_data_pin(graph, node->find_input("Height"));
        std::string col = evaluate_data_pin(graph, node->find_input("Color"));
        std::string rad = evaluate_data_pin(graph, node->find_input("Radius"));
        ss << ind << "visemu.drawing.draw_rect(" << x << ", " << y << ", " << w << ", " << h << ", ((" << col << ") >> 16) & 0xFF, ((" << col << ") >> 8) & 0xFF, (" << col << ") & 0xFF, ((" << col << ") >> 24) & 0xFF, False, 1.5, " << rad << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "draw_rect_filled") {
        std::string x = evaluate_data_pin(graph, node->find_input("X"));
        std::string y = evaluate_data_pin(graph, node->find_input("Y"));
        std::string w = evaluate_data_pin(graph, node->find_input("Width"));
        std::string h = evaluate_data_pin(graph, node->find_input("Height"));
        std::string col = evaluate_data_pin(graph, node->find_input("Color"));
        std::string rad = evaluate_data_pin(graph, node->find_input("Radius"));
        ss << ind << "visemu.drawing.draw_rect_filled(" << x << ", " << y << ", " << w << ", " << h << ", " << col << ", " << rad << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "draw_circle") {
        std::string cx = evaluate_data_pin(graph, node->find_input("Center X"));
        std::string cy = evaluate_data_pin(graph, node->find_input("Center Y"));
        std::string r = evaluate_data_pin(graph, node->find_input("Radius"));
        std::string col = evaluate_data_pin(graph, node->find_input("Color"));
        ss << ind << "visemu.drawing.draw_circle(" << cx << ", " << cy << ", " << r << ", ((" << col << ") >> 16) & 0xFF, ((" << col << ") >> 8) & 0xFF, (" << col << ") & 0xFF, ((" << col << ") >> 24) & 0xFF)\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "draw_circle_filled") {
        std::string cx = evaluate_data_pin(graph, node->find_input("Center X"));
        std::string cy = evaluate_data_pin(graph, node->find_input("Center Y"));
        std::string r = evaluate_data_pin(graph, node->find_input("Radius"));
        std::string col = evaluate_data_pin(graph, node->find_input("Color"));
        ss << ind << "visemu.drawing.draw_circle_filled(" << cx << ", " << cy << ", " << r << ", " << col << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "draw_text") {
        std::string x = evaluate_data_pin(graph, node->find_input("X"));
        std::string y = evaluate_data_pin(graph, node->find_input("Y"));
        std::string text = evaluate_data_pin(graph, node->find_input("Text"));
        std::string col = evaluate_data_pin(graph, node->find_input("Color"));
        std::string size = evaluate_data_pin(graph, node->find_input("Size"));
        ss << ind << "visemu.drawing.draw_text(" << x << ", " << y << ", " << text << ", ((" << col << ") >> 16) & 0xFF, ((" << col << ") >> 8) & 0xFF, (" << col << ") & 0xFF, ((" << col << ") >> 24) & 0xFF, " << size << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "draw_line") {
        std::string x1 = evaluate_data_pin(graph, node->find_input("X1"));
        std::string y1 = evaluate_data_pin(graph, node->find_input("Y1"));
        std::string x2 = evaluate_data_pin(graph, node->find_input("X2"));
        std::string y2 = evaluate_data_pin(graph, node->find_input("Y2"));
        std::string col = evaluate_data_pin(graph, node->find_input("Color"));
        std::string thick = evaluate_data_pin(graph, node->find_input("Thickness"));
        ss << ind << "visemu.drawing.draw_line(" << x1 << ", " << y1 << ", " << x2 << ", " << y2 << ", ((" << col << ") >> 16) & 0xFF, ((" << col << ") >> 8) & 0xFF, (" << col << ") & 0xFF, ((" << col << ") >> 24) & 0xFF, " << thick << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "draw_health_bar") {
        std::string x = evaluate_data_pin(graph, node->find_input("X"));
        std::string y = evaluate_data_pin(graph, node->find_input("Y"));
        std::string w = evaluate_data_pin(graph, node->find_input("Width"));
        std::string h = evaluate_data_pin(graph, node->find_input("Height"));
        std::string cur = evaluate_data_pin(graph, node->find_input("Current"));
        std::string max_v = evaluate_data_pin(graph, node->find_input("Max"));
        std::string fill_col = evaluate_data_pin(graph, node->find_input("Fill Color"));
        std::string bg_col = evaluate_data_pin(graph, node->find_input("Bg Color"));
        ss << ind << "visemu.drawing.draw_health_bar(" << x << ", " << y << ", " << w << ", " << h << ", " << cur << ", " << max_v << ", " << fill_col << ", " << bg_col << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "ui_log") {
        std::string msg = evaluate_data_pin(graph, node->find_input("Message"));
        std::string lvl = evaluate_data_pin(graph, node->find_input("Level"));
        ss << ind << "visemu.system.log(" << msg << ", " << lvl << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "ui_show_notification") {
        std::string title = evaluate_data_pin(graph, node->find_input("Title"));
        std::string msg = evaluate_data_pin(graph, node->find_input("Message"));
        std::string dur = evaluate_data_pin(graph, node->find_input("Duration"));
        ss << ind << "visemu.ui.toast(" << msg << ", " << title << ", \"[Node]\", " << dur << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "cv2_gaussian_blur") {
        m_uses_cv2 = true;
        const auto src = evaluate_data_pin(graph, node->find_input("src"));
        const auto size = evaluate_data_pin(graph, node->find_input("ksize"));
        ss << ind << "_node_out_" << node->id << "_dst = cv2.GaussianBlur(" << src << ", (" << size << ",) * 2, 0)\n";
        const auto* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "custom_snippet") {
        // node de codi Python lliure
        ss << ind << "# --- Custom Snippet: " << quote(node->name) << " ---\n";
        for (const auto& pin : node->inputs) {
            if (pin.type != PinType::Flow) {
                ss << ind << pin.name << " = " << evaluate_data_pin(graph, &pin) << "\n";
            }
        }
        std::istringstream code_stream(node->custom_data);
        std::string line;
        while (std::getline(code_stream, line)) {
            ss << ind << line << "\n";
        }
        for (const auto& pin : node->outputs) {
            if (pin.type != PinType::Flow) {
                ss << ind << "_node_out_" << node->id << "_" << pin.name << " = " << pin.name << "\n";
            }
        }
        ss << ind << "# ------------------------------------\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "video_draw_vision_box") {
        std::string x = evaluate_data_pin(graph, node->find_input("X"));
        std::string y = evaluate_data_pin(graph, node->find_input("Y"));
        std::string w = evaluate_data_pin(graph, node->find_input("Width"));
        std::string h = evaluate_data_pin(graph, node->find_input("Height"));
        std::string lbl = evaluate_data_pin(graph, node->find_input("Label"));
        std::string conf = evaluate_data_pin(graph, node->find_input("Confidence"));
        std::string col = evaluate_data_pin(graph, node->find_input("Color"));
        ss << ind << "visemu.drawing.draw_vision_box(" << x << ", " << y << ", " << w << ", " << h << ", " << lbl << ", " << conf << ", " << col << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id == "macro_subgraph") {
        std::string in_a = evaluate_data_pin(graph, node->find_input("In A"));
        std::string in_b = evaluate_data_pin(graph, node->find_input("In B"));
        ss << ind << "_node_out_" << node->id << "_Out = _macro_func_" << node->id << "(" << in_a << ", " << in_b << ")\n";
        const NodeItem* next = get_next_exec_node(graph, node->find_output("Exec"));
        if (next) ss << generate_node_code(graph, next, indent_level, visited_nodes);
    }
    else if (node->type_id != "comment_box" && node->type_id != "macro_output") {
        throw std::invalid_argument("Nodo sin implementación: " + node->type_id);
    }

    return ss.str();
}

std::string NodeCompiler::compile(const NodeGraph& graph) {
    m_error.clear();
    m_uses_numpy = false;
    m_uses_cv2 = false;
    try {
        return generate(graph);
    } catch (const std::invalid_argument& error) {
        m_error = error.what();
        return {};
    }
}

std::string NodeCompiler::generate(const NodeGraph& graph) {
    std::ostringstream ss;
    ss << "# =========================================================\n";
    ss << "# Autogenerated by VisEmu Node Studio Engine\n";
    ss << "# Target: Python 3.14 Embedded Runtime\n";
    ss << "# =========================================================\n\n";
    ss << "import visemu\n";
    ss << "import math\n\n";

    ss << "_node_vars = {}\n";
    for (const auto& var : graph.get_variables()) {
        const NodePin initial(0, 0, var.name, var.type, PinKind::Input, var.initial_value);
        ss << "_node_vars[" << quote(var.name) << "] = " << evaluate_data_pin(graph, &initial) << "\n";
    }
    ss << "\n";

    std::unordered_set<uint32_t> visited_nodes;

    // busquem subgrafs macro per generar funcions separades
    for (const auto& node_ptr : graph.get_nodes()) {
        const NodeItem* node = node_ptr.get();
        if (!node || node->type_id != "macro_subgraph") continue;

        ss << "# --- Macro Function: " << quote(node->name) << " ---\n";
        ss << "def _macro_func_" << node->id << "(in_a, in_b):\n";
        if (!node->subgraph_json.empty()) {
            NodeGraph sub;
            if (sub.from_json(node->subgraph_json)) {
                std::unordered_set<uint32_t> sub_visited;
                for (const auto& sn : sub.get_nodes()) {
                    if (sn->type_id == "macro_input") {
                        const NodeItem* sub_next = get_next_exec_node(sub, sn->find_output("Exec"));
                        if (sub_next) {
                            ss << generate_node_code(sub, sub_next, 1, sub_visited);
                        }
                    }
                }
                bool has_ret = false;
                for (const auto& sn : sub.get_nodes()) {
                    if (sn->type_id == "macro_output") {
                        std::string ret_v = evaluate_data_pin(sub, sn->find_input("Out"));
                        ss << "    return " << ret_v << "\n";
                        has_ret = true;
                        break;
                    }
                }
                if (!has_ret) ss << "    return in_a\n";
            } else {
                throw std::invalid_argument("Subgrafo dañado: " + node->name);
            }
        } else {
            ss << "    return in_a\n";
        }
        ss << "\n";
    }

    // busquem els nodes d'esdeveniment
    for (const auto& node_ptr : graph.get_nodes()) {
        const NodeItem* node = node_ptr.get();
        if (!node) continue;

        std::string function;
        std::string args;
        std::string registration;
        if (node->type_id == "event_on_start") {
            function = "_node_on_start";
            registration = "visemu.system.on_start(";
        } else if (node->type_id == "event_on_frame") {
            function = "_node_on_frame";
            registration = "visemu.system.on_frame(";
        } else if (node->type_id == "event_on_scanline") {
            function = "_node_on_scanline";
            args = "scanline";
            registration = "visemu.system.on_scanline(" + evaluate_data_pin(graph, node->find_input("Scanline")) + ", ";
        } else if (node->type_id == "event_on_write") {
            function = "_node_on_write";
            args = "addr, is_write, val, pc";
            registration = "visemu.memory.add_write_watchpoint(" + evaluate_data_pin(graph, node->find_input("Address")) + ", ";
        } else continue;

        ss << "def " << function << "(" << args << "):\n";
        uint32_t link_id = 0;
        const auto* next = get_next_exec_node(graph, node->find_output("Exec"), &link_id);
        if (m_enable_debugging) {
            ss << "    visemu.debug.hit_node(" << node->id << ")\n";
            if (link_id) ss << "    visemu.debug.hit_link(" << link_id << ")\n";
        }
        const auto body = generate_node_code(graph, next, 1, visited_nodes);
        ss << (body.empty() ? "    pass\n" : body);
        ss << "\n" << registration << function << ")\n\n";
    }
    auto code = ss.str();
    if (m_uses_numpy) code.insert(0, "import numpy\n");
    if (m_uses_cv2) code.insert(0, "import cv2\n");
    return code;
}

} // namespace visemu::nodes
