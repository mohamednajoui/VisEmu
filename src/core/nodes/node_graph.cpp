#include "node_graph.hpp"
#include "node_registry.hpp"
#include <fstream>
#include <sstream>
#include <nlohmann/json.hpp>
#include <cmath>
#include <unordered_set>
#include <algorithm>

namespace visemu::nodes {

NodeGraph::NodeGraph() {
}

uint32_t NodeGraph::allocate_id() {
    return m_next_id++;
}

NodeItem* NodeGraph::add_node(const std::string& name, const std::string& type_id, NodeCategory cat) {
    uint32_t nid = allocate_id();
    auto node = std::make_unique<NodeItem>(nid, name, type_id, cat);
    m_nodes.push_back(std::move(node));
    return m_nodes.back().get();
}

bool NodeGraph::remove_node(uint32_t node_id) {
    auto it = std::find_if(m_nodes.begin(), m_nodes.end(), [node_id](const std::unique_ptr<NodeItem>& n) {
        return n && n->id == node_id;
    });

    if (it == m_nodes.end()) return false;

    // Collect all pin IDs in this node
    std::vector<uint32_t> pins_to_remove;
    for (const auto& pin : (*it)->inputs) pins_to_remove.push_back(pin.id);
    for (const auto& pin : (*it)->outputs) pins_to_remove.push_back(pin.id);

    // Remove any links connected to those pins
    m_links.erase(std::remove_if(m_links.begin(), m_links.end(), [&pins_to_remove](const NodeLink& l) {
        return std::find(pins_to_remove.begin(), pins_to_remove.end(), l.from_pin) != pins_to_remove.end() ||
               std::find(pins_to_remove.begin(), pins_to_remove.end(), l.to_pin) != pins_to_remove.end();
    }), m_links.end());

    m_nodes.erase(it);
    return true;
}

NodeLink* NodeGraph::add_link(uint32_t from_pin, uint32_t to_pin) {
    if (!can_connect(from_pin, to_pin)) return nullptr;

    if (find_pin(from_pin)->kind == PinKind::Input) std::swap(from_pin, to_pin);
    const bool flow = find_pin(from_pin)->type == PinType::Flow;
    // Un flujo tiene una salida. Para varias ramas se usa Sequence.
    m_links.erase(std::remove_if(m_links.begin(), m_links.end(), [=](const NodeLink& l) {
        return l.to_pin == to_pin || (flow && l.from_pin == from_pin);
    }), m_links.end());

    uint32_t lid = allocate_id();
    m_links.emplace_back(lid, from_pin, to_pin);
    return &m_links.back();
}

bool NodeGraph::remove_link(uint32_t link_id) {
    auto it = std::find_if(m_links.begin(), m_links.end(), [link_id](const NodeLink& l) {
        return l.id == link_id;
    });
    if (it != m_links.end()) {
        m_links.erase(it);
        return true;
    }
    return false;
}

NodeItem* NodeGraph::find_node(uint32_t node_id) {
    for (auto& n : m_nodes) if (n && n->id == node_id) return n.get();
    return nullptr;
}

const NodeItem* NodeGraph::find_node(uint32_t node_id) const {
    for (const auto& n : m_nodes) if (n && n->id == node_id) return n.get();
    return nullptr;
}

NodePin* NodeGraph::find_pin(uint32_t pin_id) {
    for (auto& n : m_nodes) {
        if (!n) continue;
        NodePin* p = n->find_pin(pin_id);
        if (p) return p;
    }
    return nullptr;
}

const NodePin* NodeGraph::find_pin(uint32_t pin_id) const {
    for (const auto& n : m_nodes) {
        if (!n) continue;
        const NodePin* p = n->find_pin(pin_id);
        if (p) return p;
    }
    return nullptr;
}

NodeLink* NodeGraph::find_link(uint32_t link_id) {
    for (auto& l : m_links) if (l.id == link_id) return &l;
    return nullptr;
}

const NodeLink* NodeGraph::find_link(uint32_t link_id) const {
    for (const auto& l : m_links) if (l.id == link_id) return &l;
    return nullptr;
}

bool NodeGraph::can_connect(uint32_t pin_a, uint32_t pin_b) const {
    if (pin_a == pin_b || pin_a == 0 || pin_b == 0) return false;
    const NodePin* p1 = find_pin(pin_a);
    const NodePin* p2 = find_pin(pin_b);
    if (!p1 || !p2) return false;

    // Must not be on the same node
    if (p1->node_id == p2->node_id) return false;

    // One must be Output and the other Input
    if (p1->kind == p2->kind) return false;

    const NodePin* out_pin = (p1->kind == PinKind::Output) ? p1 : p2;
    const NodePin* in_pin  = (p1->kind == PinKind::Input)  ? p1 : p2;

    // Flow pins can only connect to Flow pins
    if (out_pin->type == PinType::Flow || in_pin->type == PinType::Flow) {
        return out_pin->type == in_pin->type;
    }

    // In Python, data types are dynamically convertible:
    if (out_pin->type == PinType::Any || in_pin->type == PinType::Any) return true;
    if (in_pin->type == PinType::String) return true; // Anything can be stringified
    if (out_pin->type == in_pin->type) return true;

    // Scalar interchangeability (Int, Float, Bool)
    bool out_is_scalar = (out_pin->type == PinType::Int || out_pin->type == PinType::Float || out_pin->type == PinType::Bool);
    bool in_is_scalar  = (in_pin->type  == PinType::Int || in_pin->type  == PinType::Float || in_pin->type  == PinType::Bool);
    if (out_is_scalar && in_is_scalar) return true;

    return false;
}

std::vector<const NodeLink*> NodeGraph::get_connected_links(uint32_t pin_id) const {
    std::vector<const NodeLink*> res;
    for (const auto& l : m_links) {
        if (l.from_pin == pin_id || l.to_pin == pin_id) {
            res.push_back(&l);
        }
    }
    return res;
}

const NodePin* NodeGraph::get_source_pin(uint32_t input_pin_id) const {
    for (const auto& l : m_links) {
        if (l.to_pin == input_pin_id) {
            return find_pin(l.from_pin);
        }
    }
    return nullptr;
}

void NodeGraph::add_variable(const std::string& name, PinType type, const std::string& init_val) {
    if (find_variable(name)) return;
    m_variables.emplace_back(name, type, init_val);
}

void NodeGraph::remove_variable(const std::string& name) {
    m_variables.erase(std::remove_if(m_variables.begin(), m_variables.end(), [&name](const NodeVariable& v) {
        return v.name == name;
    }), m_variables.end());
}

NodeVariable* NodeGraph::find_variable(const std::string& name) {
    for (auto& v : m_variables) if (v.name == name) return &v;
    return nullptr;
}

void NodeGraph::clear() {
    m_nodes.clear();
    m_links.clear();
    m_variables.clear();
    m_next_id = 1;
}

void NodeGraph::load_preset(int preset_id) {
    clear();
    auto& reg = NodeRegistry::instance();

    switch (preset_id) {
        case 1: { // Preset 1: "HUD OSD & Low HP Auto-Heal"
            auto* ev = reg.instantiate(*this, "event_on_frame", 100, 200);
            auto* rd = reg.instantiate(*this, "mem_read_byte", 320, 320);
            if (rd) {
                auto* p = rd->find_input("Address");
                if (p) p->default_value = "0xC050";
            }
            auto* hb = reg.instantiate(*this, "draw_health_bar", 550, 180);
            if (hb) {
                auto* px = hb->find_input("X"); if (px) px->default_value = "10.0";
                auto* py = hb->find_input("Y"); if (py) py->default_value = "10.0";
                auto* pw = hb->find_input("Width"); if (pw) pw->default_value = "140.0";
                auto* ph = hb->find_input("Height"); if (ph) ph->default_value = "14.0";
                auto* pm = hb->find_input("Max"); if (pm) pm->default_value = "10.0";
            }
            auto* cmp = reg.instantiate(*this, "math_compare", 550, 420);
            if (cmp) {
                auto* pb = cmp->find_input("B"); if (pb) pb->default_value = "5";
            }
            auto* br = reg.instantiate(*this, "flow_branch", 780, 250);
            auto* wr = reg.instantiate(*this, "mem_write_byte", 1020, 200);
            if (wr) {
                auto* pa = wr->find_input("Address"); if (pa) pa->default_value = "0xC050";
                auto* pv = wr->find_input("Value"); if (pv) pv->default_value = "10";
            }
            auto* nt = reg.instantiate(*this, "audio_play_note", 1260, 200);
            if (nt) {
                auto* pf = nt->find_input("Frequency"); if (pf) pf->default_value = "880.0";
                auto* pd = nt->find_input("Duration"); if (pd) pd->default_value = "0.2";
            }
            auto* toast = reg.instantiate(*this, "ui_show_notification", 1500, 200);
            if (toast) {
                auto* pt = toast->find_input("Title"); if (pt) pt->default_value = "VisEmu Shield";
                auto* pm = toast->find_input("Message"); if (pm) pm->default_value = "Auto-Heal activado: HP restaurado a 10.";
            }

            // Connect links
            if (ev && hb) add_link(ev->find_output("Exec")->id, hb->find_input("Exec")->id);
            if (rd && hb) add_link(rd->find_output("Value")->id, hb->find_input("Current")->id);
            if (rd && cmp) add_link(rd->find_output("Value")->id, cmp->find_input("A")->id);
            if (hb && br) add_link(hb->find_output("Exec")->id, br->find_input("Exec")->id);
            if (cmp && br) add_link(cmp->find_output("Result")->id, br->find_input("Condition")->id);
            if (br && wr) add_link(br->find_output("True")->id, wr->find_input("Exec")->id);
            if (wr && nt) add_link(wr->find_output("Exec")->id, nt->find_input("Exec")->id);
            if (nt && toast) add_link(nt->find_output("Exec")->id, toast->find_input("Exec")->id);
            break;
        }
        case 2: { // Preset 2: "Copper Water Distortion & Scanlines"
            auto* scan = reg.instantiate(*this, "event_on_scanline", 100, 200);
            if (scan) {
                auto* pl = scan->find_input("Scanline"); if (pl) pl->default_value = "64";
            }
            auto* txt = reg.instantiate(*this, "draw_text", 400, 200);
            if (txt) {
                auto* px = txt->find_input("X"); if (px) px->default_value = "20.0";
                auto* py = txt->find_input("Y"); if (py) py->default_value = "20.0";
                auto* pt = txt->find_input("Text"); if (pt) pt->default_value = "Scanline Copper Active";
            }
            if (scan && txt) add_link(scan->find_output("Exec")->id, txt->find_input("Exec")->id);
            break;
        }
        case 3: { // Preset 3: "Infinite Lives Action Replay Freeze"
            auto* start = reg.instantiate(*this, "event_on_start", 100, 200);
            auto* ch = reg.instantiate(*this, "cheat_add_freeze", 350, 200);
            if (ch) {
                auto* pn = ch->find_input("Name"); if (pn) pn->default_value = "Infinite Lives";
                auto* pa = ch->find_input("Address"); if (pa) pa->default_value = "0xC020";
                auto* pv = ch->find_input("Value"); if (pv) pv->default_value = "99";
            }
            auto* toast = reg.instantiate(*this, "ui_show_notification", 620, 200);
            if (toast) {
                auto* pt = toast->find_input("Title"); if (pt) pt->default_value = "Cheat Engine";
                auto* pm = toast->find_input("Message"); if (pm) pm->default_value = "Truco de vidas infinitas activado!";
            }
            if (start && ch) add_link(start->find_output("Exec")->id, ch->find_input("Exec")->id);
            if (ch && toast) add_link(ch->find_output("Exec")->id, toast->find_input("Exec")->id);
            break;
        }
        case 4: { // Preset 4: "Screen Shake & Flash FX on Damage"
            auto* ev = reg.instantiate(*this, "event_on_write", 100, 200);
            if (ev) {
                auto* pa = ev->find_input("Address"); if (pa) pa->default_value = "0xC050";
            }
            auto* shake = reg.instantiate(*this, "video_shake", 400, 160);
            if (shake) {
                auto* pd = shake->find_input("Duration"); if (pd) pd->default_value = "0.25";
                auto* pi = shake->find_input("Intensity"); if (pi) pi->default_value = "5.0";
            }
            auto* flash = reg.instantiate(*this, "video_flash", 650, 160);
            if (flash) {
                auto* pc = flash->find_input("Color"); if (pc) pc->default_value = "0x80FF0000";
                auto* pd = flash->find_input("Duration"); if (pd) pd->default_value = "0.15";
            }
            auto* snd = reg.instantiate(*this, "audio_play_note", 900, 160);
            if (snd) {
                auto* pf = snd->find_input("Frequency"); if (pf) pf->default_value = "220.0";
                auto* pd = snd->find_input("Duration"); if (pd) pd->default_value = "0.1";
            }
            if (ev && shake) add_link(ev->find_output("Exec")->id, shake->find_input("Exec")->id);
            if (shake && flash) add_link(shake->find_output("Exec")->id, flash->find_input("Exec")->id);
            if (flash && snd) add_link(flash->find_output("Exec")->id, snd->find_input("Exec")->id);
            break;
        }
        case 5: { // Preset 5: "Custom Snippet Dynamic Computation"
            auto* frame = reg.instantiate(*this, "event_on_frame", 100, 200);
            auto* snip = add_node("Snippet: Reloj y Modulador", "custom_snippet", NodeCategory::CustomSnippet);
            if (snip) {
                snip->pos_x = 350;
                snip->pos_y = 200;
                snip->custom_data = "import time\nt = time.time()\nfreq = 440.0 + 100.0 * math.sin(t * 4.0)\nosd_text = f'Tone: {freq:.1f} Hz'";
                snip->inputs.emplace_back(allocate_id(), snip->id, "Exec", PinType::Flow, PinKind::Input, "");
                snip->outputs.emplace_back(allocate_id(), snip->id, "Exec", PinType::Flow, PinKind::Output, "");
                snip->outputs.emplace_back(allocate_id(), snip->id, "osd_text", PinType::String, PinKind::Output, "");
            }
            auto* txt = reg.instantiate(*this, "draw_text", 650, 200);
            if (txt) {
                auto* px = txt->find_input("X"); if (px) px->default_value = "10.0";
                auto* py = txt->find_input("Y"); if (py) py->default_value = "25.0";
                auto* col = txt->find_input("Color"); if (col) col->default_value = "0xFF00FFFF";
            }
            if (frame && snip) add_link(frame->find_output("Exec")->id, snip->find_input("Exec")->id);
            if (snip && txt) {
                add_link(snip->find_output("Exec")->id, txt->find_input("Exec")->id);
                add_link(snip->find_output("osd_text")->id, txt->find_input("Text")->id);
            }
            break;
        }
        case 6: { // Preset 6: "Macro Subgrafo Modular & Cajas de Comentario (HUD Radar y Audio)"
            // 1. Comment Box wrapping the pipeline
            auto* cbox = reg.instantiate(*this, "comment_box", 80, 80);
            if (cbox) {
                cbox->name = "Caja de Comentario: Sistema Modular de Radar y Alerta";
                cbox->size_x = 960.0f;
                cbox->size_y = 380.0f;
            }

            // 2. Event On Frame
            auto* frame = reg.instantiate(*this, "event_on_frame", 120, 160);

            // 3. Macro Subgraph
            auto* macro = reg.instantiate(*this, "macro_subgraph", 380, 160);
            if (macro) {
                macro->name = "Macro: Modulador de Radar";
                auto* in_a = macro->find_input("In A"); if (in_a) in_a->default_value = "20";
                auto* in_b = macro->find_input("In B"); if (in_b) in_b->default_value = "30";

                // Build internal subgraph
                NodeGraph sub;
                auto* sub_in = reg.instantiate(sub, "macro_input", 80, 120);
                auto* sub_add = reg.instantiate(sub, "math_add", 300, 120);
                auto* sub_out = reg.instantiate(sub, "macro_output", 540, 120);

                if (sub_in && sub_add && sub_out) {
                    sub.add_link(sub_in->find_output("Exec")->id, sub_out->find_input("Exec")->id);
                    sub.add_link(sub_in->find_output("In A")->id, sub_add->find_input("A")->id);
                    sub.add_link(sub_in->find_output("In B")->id, sub_add->find_input("B")->id);
                    sub.add_link(sub_add->find_output("Result")->id, sub_out->find_input("Out")->id);
                }
                macro->subgraph_json = sub.to_json();
            }

            // 4. Draw HUD Vision / Radar Box
            auto* rect = reg.instantiate(*this, "draw_rect_filled", 660, 160);
            if (rect) {
                auto* px = rect->find_input("X"); if (px) px->default_value = "10.0";
                auto* py = rect->find_input("Y"); if (py) py->default_value = "10.0";
                auto* pw = rect->find_input("Width"); if (pw) pw->default_value = "60.0";
                auto* ph = rect->find_input("Height"); if (ph) ph->default_value = "20.0";
                auto* col = rect->find_input("Color"); if (col) col->default_value = "0x8000FF00";
            }

            // 5. Draw Text
            auto* txt = reg.instantiate(*this, "draw_text", 660, 320);
            if (txt) {
                auto* px = txt->find_input("X"); if (px) px->default_value = "12.0";
                auto* py = txt->find_input("Y"); if (py) py->default_value = "14.0";
                auto* pt = txt->find_input("Text"); if (pt) pt->default_value = "RADAR OK";
                auto* col = txt->find_input("Color"); if (col) col->default_value = "0xFFFFFFFF";
            }

            // Outer Connections
            if (frame && macro) add_link(frame->find_output("Exec")->id, macro->find_input("Exec")->id);
            if (macro && rect) add_link(macro->find_output("Exec")->id, rect->find_input("Exec")->id);
            if (rect && txt) add_link(rect->find_output("Exec")->id, txt->find_input("Exec")->id);
            break;
        }
        default:
            break;
    }
}

namespace {
using Json = nlohmann::json;

Json save_pins(const std::vector<NodePin>& pins) {
    auto result = Json::array();
    for (const auto& pin : pins) {
        result.push_back({{"id", pin.id}, {"name", pin.name}, {"type", pin_type_to_string(pin.type)},
                          {"default", pin.default_value}});
    }
    return result;
}
} // namespace

std::string NodeGraph::to_json() const {
    Json root = {{"next_id", m_next_id}, {"variables", Json::array()},
                 {"nodes", Json::array()}, {"links", Json::array()}};
    for (const auto& var : m_variables) {
        root["variables"].push_back({{"name", var.name}, {"type", pin_type_to_string(var.type)},
                                      {"initial", var.initial_value}});
    }
    for (const auto& node : m_nodes) {
        root["nodes"].push_back({
            {"id", node->id}, {"name", node->name}, {"type_id", node->type_id},
            {"category", node_category_to_string(node->category)}, {"custom_data", node->custom_data},
            {"pos_x", node->pos_x}, {"pos_y", node->pos_y}, {"is_group", node->is_group},
            {"size_x", node->size_x}, {"size_y", node->size_y}, {"subgraph_json", node->subgraph_json},
            {"inputs", save_pins(node->inputs)}, {"outputs", save_pins(node->outputs)}
        });
    }
    for (const auto& link : m_links) {
        root["links"].push_back({{"id", link.id}, {"from", link.from_pin}, {"to", link.to_pin}});
    }
    return root.dump(2) + "\n";
}

namespace {
std::string text_field(const Json& item, const char* key) {
    if (!item.contains(key) || !item[key].is_string()) return {};
    return item[key].get<std::string>();
}

double number_field(const Json& item, const char* key, double fallback = 0) {
    return item.contains(key) && item[key].is_number() ? item[key].get<double>() : fallback;
}

uint32_t id_field(const Json& item, const char* key) {
    const double n = number_field(item, key);
    return n >= 1 && n < UINT32_MAX && std::floor(n) == n ? static_cast<uint32_t>(n) : 0;
}

bool load_pins(const Json& item, NodeItem& node, PinKind kind, std::unordered_set<uint32_t>& ids) {
    const bool input = kind == PinKind::Input;
    const auto key = input ? "inputs" : "outputs";
    if (!item.contains(key) || !item[key].is_array()) return false;
    auto& pins = input ? node.inputs : node.outputs;
    for (const auto& pin : item[key]) {
        if (!pin.is_object()) return false;
        const auto id = id_field(pin, "id");
        const auto name = text_field(pin, "name");
        const auto type = text_field(pin, "type");
        if (!id || !ids.insert(id).second || name.empty() || type != pin_type_to_string(string_to_pin_type(type))) return false;
        pins.emplace_back(id, node.id, name, string_to_pin_type(type), kind, text_field(pin, "default"));
    }
    return true;
}
} // namespace

bool NodeGraph::from_json(const std::string& json_str) {
    const auto root = Json::parse(json_str, nullptr, false);
    if (!root.is_object() || !root.contains("nodes") || !root["nodes"].is_array() ||
        !root.contains("links") || !root["links"].is_array()) return false;
    NodeGraph parsed;
    std::unordered_set<uint32_t> ids;
    if (root.contains("variables")) {
        if (!root["variables"].is_array()) return false;
        for (const auto& var : root["variables"]) {
            if (!var.is_object()) return false;
            const auto name = text_field(var, "name");
            if (name.empty() || parsed.find_variable(name)) return false;
            parsed.add_variable(name, string_to_pin_type(text_field(var, "type")), text_field(var, "initial"));
        }
    }
    for (const auto& item : root["nodes"]) {
        if (!item.is_object()) return false;
        const auto id = id_field(item, "id");
        const auto type = text_field(item, "type_id");
        if (!id || !ids.insert(id).second || type.empty()) return false;
        const auto* tmpl = NodeRegistry::instance().find_template(type);
        auto category = tmpl ? tmpl->category : NodeCategory::ExternalLibrary;
        if (type == "custom_snippet") category = NodeCategory::CustomSnippet;
        if (type == "var_get" || type == "var_set") category = NodeCategory::Variables;
        auto node = std::make_unique<NodeItem>(id, text_field(item, "name"), type, category);
        node->pos_x = static_cast<float>(number_field(item, "pos_x"));
        node->pos_y = static_cast<float>(number_field(item, "pos_y"));
        node->custom_data = text_field(item, "custom_data");
        node->is_group = item.contains("is_group") && item["is_group"].is_boolean() && item["is_group"].get<bool>();
        node->size_x = static_cast<float>(number_field(item, "size_x", node->size_x));
        node->size_y = static_cast<float>(number_field(item, "size_y", node->size_y));
        node->subgraph_json = text_field(item, "subgraph_json");
        if (!load_pins(item, *node, PinKind::Input, ids) || !load_pins(item, *node, PinKind::Output, ids)) return false;
        parsed.m_nodes.push_back(std::move(node));
    }
    std::unordered_set<uint32_t> flows;
    for (const auto& item : root["links"]) {
        if (!item.is_object()) return false;
        const auto id = id_field(item, "id");
        auto from = id_field(item, "from");
        auto to = id_field(item, "to");
        if (!id || !ids.insert(id).second || !parsed.can_connect(from, to)) return false;
        if (parsed.find_pin(from)->kind == PinKind::Input) std::swap(from, to);
        if (parsed.get_source_pin(to)) return false;
        if (parsed.find_pin(from)->type == PinType::Flow && !flows.insert(from).second) return false;
        parsed.m_links.emplace_back(id, from, to);
    }
    m_next_id = std::max(1u, id_field(root, "next_id"));
    for (const auto id : ids) m_next_id = std::max(m_next_id, id + 1);
    m_variables.swap(parsed.m_variables);
    m_nodes.swap(parsed.m_nodes);
    m_links.swap(parsed.m_links);
    return true;
}

bool NodeGraph::save_to_file(const std::string& path) const {
    std::ofstream out(path);
    if (!out.is_open()) return false;
    out << to_json();
    out.close();
    return out.good();
}

bool NodeGraph::load_from_file(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) return false;
    std::stringstream buffer;
    buffer << in.rdbuf();
    return from_json(buffer.str());
}

} // namespace visemu::nodes
